/*
 * sim7600.c - Driver core: instance management, AT transport, URC/NMEA dispatch.
 *
 * Transport model:
 *   - The AT port is a single byte stream (UART).
 *   - sim7600_at_pump() drains the RX buffer once, feeding an internal
 *     line buffer. Complete CRLF-terminated lines are examined:
 *       * while a command is awaiting a response, lines are matched against
 *         the expected token(s);
 *       * unsolicited lines (URCs) and NMEA sentences are dispatched to
 *         registered callbacks;
 *       * CMUX frames (when enabled) are routed to the CMUX framer.
 *   - Commands are synchronous: send, then wait for the expected response.
 *     Use a dedicated task for commands, or keep timeouts short.
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sim7600.h"
#include "sim7600_cmux.h"
#include "sim7600_priv.h"

/* ---------------------------------------------------------------- */

int sim7600_init(sim7600_t **out, sim7600_port_t *port)
{
    if (out == NULL || port == NULL) {
        return SIM7600_ERR_PARAM;
    }

    sim7600_t *m = calloc(1, sizeof(sim7600_t));
    if (m == NULL) {
        return SIM7600_ERR_MEMORY;
    }

    m->port = port;
    *out = m;
    return SIM7600_OK;
}

void sim7600_free(sim7600_t *modem)
{
    if (modem != NULL) {
        free(modem);
    }
}

void sim7600_set_urc_callback(sim7600_t *modem, sim7600_urc_cb_t cb, void *user)
{
    if (modem == NULL) {
        return;
    }
    modem->urc_cb = cb;
    modem->urc_user = user;
}

void sim7600_set_nmea_callback(sim7600_t *modem, sim7600_nmea_cb_t cb, void *user)
{
    if (modem == NULL) {
        return;
    }
    modem->nmea_cb = cb;
    modem->nmea_user = user;
}

/* ----------------------------------------------------------------
 * AT send
 * ---------------------------------------------------------------- */

int sim7600_at_send(sim7600_t *modem, const char *command)
{
    if (modem == NULL || command == NULL) {
        return SIM7600_ERR_PARAM;
    }
    if (modem->port->uart_write == NULL) {
        return SIM7600_ERR_IO;
    }

    size_t len = strlen(command);
    int rc = modem->port->uart_write(modem->port, (const uint8_t *)command, len);
    if (rc < 0) {
        return SIM7600_ERR_IO;
    }
    rc = modem->port->uart_write(modem->port, (const uint8_t *)"\r\n", 2);
    if (rc < 0) {
        return SIM7600_ERR_IO;
    }
    return SIM7600_OK;
}

int sim7600_at_sendf(sim7600_t *modem, const char *fmt, ...)
{
    char buf[SIM7600_LINE_MAX];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof(buf)) {
        return SIM7600_ERR_PARAM;
    }
    return sim7600_at_send(modem, buf);
}

/* ----------------------------------------------------------------
 * Response matching
 * ---------------------------------------------------------------- */

static bool line_matches(const char *line, const char *expect)
{
    if (expect == NULL) {
        return false;
    }
    return strncmp(line, expect, strlen(expect)) == 0;
}

/* Process one complete line while a command is pending. */
static void process_pending(sim7600_t *modem, const char *line)
{
    if (modem->expect == NULL || modem->expect_done) {
        return;
    }

    if (modem->resp_buf != NULL && modem->resp_buf[0] == '\0') {
        snprintf(modem->resp_buf, modem->resp_size, "%s", line);
    }

    if (line_matches(line, modem->expect)) {
        modem->expect_done = true;
        return;
    }

    if (modem->expect_any_ok) {
        if (strncmp(line, "OK", 2) == 0 ||
            strncmp(line, "ERROR", 5) == 0 ||
            strncmp(line, "+CME ERROR", 10) == 0 ||
            strncmp(line, "+CMS ERROR", 10) == 0) {
            modem->expect_done = true;
        }
    }
}

/* Process one complete line that is NOT part of a pending response. */
static void process_unsolicited(sim7600_t *modem, const char *line)
{
    /* NMEA sentences from CGPSINFOCFG start with '$' */
    if (line[0] == '$' && modem->nmea_cb != NULL) {
        modem->nmea_cb(modem, line, modem->nmea_user);
        return;
    }

    if (modem->urc_cb != NULL) {
        modem->urc_cb(modem, line, modem->urc_user);
    }
}

/* ----------------------------------------------------------------
 * RX pump
 * ---------------------------------------------------------------- */

static void pump_byte(sim7600_t *modem, uint8_t byte)
{
    /* If CMUX is enabled, raw bytes go to the framer, not the line buffer. */
    if (modem->cmux_enabled) {
        sim7600_cmux_rx_byte(modem, byte);
        return;
    }

    if (modem->line_len < sizeof(modem->line) - 1) {
        modem->line[modem->line_len++] = (char)byte;
    } else {
        modem->line_len = 0;
    }

    if (byte == '\n') {
        size_t end = modem->line_len;
        if (end > 0 && modem->line[end - 1] == '\n') {
            end--;
        }
        if (end > 0 && modem->line[end - 1] == '\r') {
            end--;
        }
        modem->line[end] = '\0';

        if (modem->expect != NULL && !modem->expect_done) {
            process_pending(modem, modem->line);
        } else {
            if (modem->line[0] != '\0') {
                process_unsolicited(modem, modem->line);
            }
        }
        modem->line_len = 0;
    }
}

void sim7600_at_pump(sim7600_t *modem)
{
    if (modem == NULL || modem->port->uart_read == NULL) {
        return;
    }

    uint8_t buf[128];
    int n = modem->port->uart_read(modem->port, buf, sizeof(buf), 0);
    if (n <= 0) {
        return;
    }

    for (int i = 0; i < n; i++) {
        pump_byte(modem, buf[i]);
    }
}

/* ----------------------------------------------------------------
 * Synchronous command helpers
 * ---------------------------------------------------------------- */

static int wait_for_done(sim7600_t *modem, uint32_t timeout_ms)
{
    uint64_t start = modem->port->millis(modem->port);

    while (modem->port->millis(modem->port) - start < timeout_ms) {
        sim7600_at_pump(modem);
        if (modem->expect_done) {
            return SIM7600_OK;
        }
        if (modem->port->delay_ms != NULL) {
            modem->port->delay_ms(modem->port, 2);
        }
    }
    return SIM7600_ERR_TIMEOUT;
}

int sim7600_at_cmd(sim7600_t *modem, const char *command,
                   const char *expect, char *resp, size_t resp_size,
                   uint32_t timeout_ms)
{
    if (modem == NULL || command == NULL) {
        return SIM7600_ERR_PARAM;
    }

    modem->expect = expect;
    modem->expect_any_ok = true;
    modem->expect_done = false;
    modem->resp_buf = resp;
    modem->resp_size = resp_size;
    if (resp != NULL && resp_size > 0) {
        resp[0] = '\0';
    }

    int rc = sim7600_at_send(modem, command);
    if (rc != SIM7600_OK) {
        modem->expect = NULL;
        return rc;
    }

    rc = wait_for_done(modem, timeout_ms);
    modem->expect = NULL;
    return rc;
}

int sim7600_at_query(sim7600_t *modem, const char *command, const char *prefix,
                     char *out, size_t out_size, uint32_t timeout_ms)
{
    char resp[SIM7600_LINE_MAX];

    int rc = sim7600_at_cmd(modem, command, prefix, resp, sizeof(resp), timeout_ms);
    if (rc != SIM7600_OK) {
        return rc;
    }

    size_t plen = strlen(prefix);
    if (strncmp(resp, prefix, plen) == 0) {
        snprintf(out, out_size, "%s", resp + plen);
        return SIM7600_OK;
    }
    return SIM7600_ERR_AT;
}

int sim7600_at_ping(sim7600_t *modem, uint32_t timeout_ms)
{
    return sim7600_at_cmd(modem, "AT", "OK", NULL, 0, timeout_ms);
}
