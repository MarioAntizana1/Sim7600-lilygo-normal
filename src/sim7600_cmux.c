/*
 * sim7600_cmux.c - GSM 07.10 multiplexer (basic option) implementation.
 *
 * The SIM7600 CMUX uses the 07.10 "basic option" frame format:
 *
 *   FLAG 0xF9
 *   ADDRESS  (EA=1, C/R, DLCI<<2, PF)
 *   CONTROL  (SABM=0x3F, UA=0x73, UIH=0xEF, DM=0x0F, DISC=0x53)
 *   LENGTH   (E=1 in last octet; values >127 use two octets)
 *   INFO     (payload, escaped)
 *   FCS      (1 octet: 0xFF - sum of all preceding octets)
 *   FLAG 0xF9
 *
 * Escape: byte 0xFD indicates the next octet is XORed with 0x20.
 *
 * Handshake sequence (after AT+CMUX=0 returns OK):
 *   host -> SABM (DLCI 0)     0xF9 03 3F 01 1C F9 ... see build_frame()
 *   modem -> UA (DLCI 0)      [address | 0x02 (response bit)]
 *   after UA, channel 0 is the AT port.
 *
 * NOTE: exact handshake details vary across SIM7600 firmware versions;
 * this driver implements the standard sequence and exposes a raw frame
 * builder for debugging. Data channels use UIH frames.
 */

#include <string.h>
#include "sim7600.h"
#include "sim7600_cmux.h"
#include "sim7600_priv.h"

#define CMUX_FLAG       0xF9
#define CMUX_ESCAPE     0xFD
#define CMUX_ESCAPE_XOR 0x20

/* Control field values */
#define CMUX_SABM  0x3F
#define CMUX_UA    0x73
#define CMUX_UIH   0xEF
#define CMUX_DM    0x0F
#define CMUX_DISC  0x53
#define CMUX_UA_RSP_BIT 0x02  /* C/R bit for response */

/* Because cmux.c accesses sim7600 internals, include the private header. */

/* ----------------------------------------------------------------
 * Frame building
 * ---------------------------------------------------------------- */

static uint8_t fcs_add(uint8_t fcs, uint8_t byte)
{
    /* FCS = 0xFF - sum mod 256; accumulate as sum. */
    return (uint8_t)(fcs + byte);
}

/* Address byte para comandos host->modem (GSM 07.10):
 *   bit0 EA=1, bit1 C/R=1 (comando), bits 2-5 DLCI
 *   El modem responde con C/R=0 en el mismo canal. */
static uint8_t cmux_addr_command(uint8_t channel)
{
    return (uint8_t)((channel << 2) | 0x03);
}

size_t sim7600_cmux_build_frame(uint8_t channel, uint8_t control,
                                const uint8_t *info, size_t info_len,
                                uint8_t *out, size_t out_size)
{
    /* Address: EA=1, C/R=1 (comando), DLCI en bits 2-5 */
    uint8_t addr = cmux_addr_command(channel);
    size_t need = 2 + (info_len > 127 ? 2 : 1) + 1 + info_len + 2;
    if (out == NULL || out_size < need) {
        return 0;
    }

    size_t pos = 0;
    uint8_t sum = 0;

    out[pos++] = CMUX_FLAG;

    /* Address (escaped if needed) */
    out[pos++] = addr;
    sum = fcs_add(sum, addr);

    /* Control */
    out[pos++] = control;
    sum = fcs_add(sum, control);

    /* Length: E=1 in last octet */
    if (info_len <= 127) {
        out[pos++] = (uint8_t)(info_len | 0x01);
        sum = fcs_add(sum, (uint8_t)(info_len | 0x01));
    } else {
        out[pos++] = (uint8_t)(info_len & 0x7F);
        sum = fcs_add(sum, (uint8_t)(info_len & 0x7F));
        out[pos++] = (uint8_t)((info_len >> 7) | 0x01);
        sum = fcs_add(sum, (uint8_t)((info_len >> 7) | 0x01));
    }

    /* Info */
    for (size_t i = 0; i < info_len; i++) {
        out[pos++] = info[i];
        sum = fcs_add(sum, info[i]);
    }

    /* FCS */
    out[pos++] = (uint8_t)(0xFF - sum);

    out[pos++] = CMUX_FLAG;
    return pos;
}

/* ----------------------------------------------------------------
 * Framer
 * ---------------------------------------------------------------- */

static void cmux_emit_frame(sim7600_t *modem, const uint8_t *data, size_t len)
{
    /* A complete frame has: addr, control, len(1-2), info, fcs */
    if (len < 4) {
        return;
    }

    size_t pos = 0;
    uint8_t addr = data[pos++];
    uint8_t control = data[pos++];
    uint8_t len_byte = data[pos++];
    size_t info_len = len_byte & 0x7F;
    if (!(len_byte & 0x01)) {
        if (pos >= len) {
            return;
        }
        info_len |= ((size_t)data[pos++] << 7);
    }
    if (pos + info_len + 1 > len) {
        return;   /* truncated */
    }

    uint8_t channel = (uint8_t)((addr >> 2) & 0x03);
    const uint8_t *info = &data[pos];

    /* SABM -> respond UA on same channel */
    if (control == CMUX_SABM) {
        uint8_t frame[16];
        size_t flen = sim7600_cmux_build_frame(channel, CMUX_UA, NULL, 0,
                                               frame, sizeof(frame));
        if (flen > 0 && modem->port->uart_write != NULL) {
            modem->port->uart_write(modem->port, frame, flen);
        }
        if (channel == 0) {
            modem->cmux_handshake_done = true;
        }
        return;
    }

    /* Canal 0 (AT): alimentar el parser de lineas del nucleo */
    if (control == CMUX_UIH && channel == 0) {
        sim7600_core_line_feed(modem, info, info_len);
        return;
    }

    /* UIH data frame -> channel callback (NMEA en canales 1-3) */
    if (control == CMUX_UIH && channel > 0 && channel < 4) {
        char *text = (char *)info;
        /* NMEA sentences are ASCII; ensure NUL termination. */
        char tmp[512];
        size_t n = info_len < sizeof(tmp) - 1 ? info_len : sizeof(tmp) - 1;
        memcpy(tmp, text, n);
        tmp[n] = '\0';
        if (modem->cmux_cbs[channel] != NULL) {
            modem->cmux_cbs[channel](modem, tmp, modem->cmux_users[channel]);
        }
    }
}

void sim7600_cmux_rx_byte(sim7600_t *modem, uint8_t byte)
{
    cmux_frame_t *f = &modem->cmux_frame;

    if (!f->in_frame) {
        if (byte == CMUX_FLAG) {
            f->in_frame = true;
            f->len = 0;
            f->escaped = false;
        }
        return;
    }

    if (byte == CMUX_FLAG) {
        /* Closing flag: complete frame */
        if (f->len > 0) {
            cmux_emit_frame(modem, f->buf, f->len);
        }
        f->in_frame = false;
        f->len = 0;
        return;
    }

    if (f->escaped) {
        byte ^= CMUX_ESCAPE_XOR;
        f->escaped = false;
    } else if (byte == CMUX_ESCAPE) {
        f->escaped = true;
        return;
    }

    if (f->len < sizeof(f->buf)) {
        f->buf[f->len++] = byte;
    }
}

int sim7600_cmux_set_channel_cb(sim7600_t *modem, uint8_t channel,
                                void (*cb)(sim7600_t *, const char *, void *),
                                void *user)
{
    if (modem == NULL || channel == 0 || channel >= 4) {
        return SIM7600_ERR_PARAM;
    }
    modem->cmux_cbs[channel] = cb;
    modem->cmux_users[channel] = user;
    return SIM7600_OK;
}

/* ----------------------------------------------------------------
 * CMUX enable/disable (public API)
 * ---------------------------------------------------------------- */

int sim7600_cmux_enable(sim7600_t *modem)
{
    if (modem == NULL) {
        return SIM7600_ERR_PARAM;
    }

    /* AT+CMUX=0 -> OK (response may take up to 2s) */
    int rc = sim7600_at_cmd(modem, "AT+CMUX=0", "OK", NULL, 0, 5000);
    if (rc != SIM7600_OK) {
        return SIM7600_ERR_CMUX;
    }

    modem->cmux_enabled = true;
    modem->cmux_handshake_done = false;
    memset(&modem->cmux_frame, 0, sizeof(modem->cmux_frame));

    /* Send SABM on DLCI 0 to establish multiplexed link */
    uint8_t frame[16];
    size_t flen = sim7600_cmux_build_frame(0, CMUX_SABM, NULL, 0,
                                           frame, sizeof(frame));
    if (flen > 0 && modem->port->uart_write != NULL) {
        modem->port->uart_write(modem->port, frame, flen);
    }

    /* Wait for UA (handshake) - pump for up to 3s */
    uint64_t start = modem->port->millis(modem->port);
    while (modem->port->millis(modem->port) - start < 3000) {
        sim7600_at_pump(modem);
        if (modem->cmux_handshake_done) {
            break;
        }
        if (modem->port->delay_ms != NULL) {
            modem->port->delay_ms(modem->port, 5);
        }
    }

    if (!modem->cmux_handshake_done) {
        /* Some firmware versions do not require the SABM handshake;
         * the AT channel works immediately. Not fatal. */
        return SIM7600_OK;
    }

    return SIM7600_OK;
}

int sim7600_cmux_disable(sim7600_t *modem)
{
    if (modem == NULL) {
        return SIM7600_ERR_PARAM;
    }
    modem->cmux_enabled = false;
    modem->cmux_handshake_done = false;
    return SIM7600_OK;
}

/* ----------------------------------------------------------------
 * Envio de frames (payload por canal)
 * ---------------------------------------------------------------- */

static size_t cmux_frame_info(uint8_t channel, uint8_t control,
                              const uint8_t *info, size_t info_len,
                              uint8_t *out, size_t out_size)
{
    uint8_t addr = cmux_addr_command(channel);
    size_t need = 1 + 1 + (info_len > 127 ? 2 : 1) + info_len + 1 + 2;
    if (out == NULL || out_size < need) {
        return 0;
    }

    size_t pos = 0;
    uint32_t sum = 0;

    out[pos++] = CMUX_FLAG;

    /* Escape del address/control/length si coinciden con flag/escape */
    static uint8_t raw[2 + 1024];
    if (info_len > sizeof(raw) - 4) {
        return 0;
    }
    raw[0] = addr;
    raw[1] = control;
    if (info_len <= 127) {
        raw[2] = (uint8_t)(info_len | 0x01);
    } else {
        raw[2] = (uint8_t)(info_len & 0x7F);
        raw[3] = (uint8_t)((info_len >> 7) | 0x01);
    }
    memcpy(&raw[info_len <= 127 ? 3 : 4], info, info_len);

    size_t raw_len = (info_len <= 127 ? 3 : 4) + info_len;
    for (size_t i = 0; i < raw_len; i++) {
        sum += raw[i];
        if (raw[i] == CMUX_FLAG || raw[i] == CMUX_ESCAPE) {
            out[pos++] = CMUX_ESCAPE;
            out[pos++] = (uint8_t)(raw[i] ^ CMUX_ESCAPE_XOR);
        } else {
            out[pos++] = raw[i];
        }
    }

    /* FCS: 0xFF - sum (sin escapar) */
    uint8_t fcs = (uint8_t)(0xFF - (sum & 0xFF));
    if (fcs == CMUX_FLAG || fcs == CMUX_ESCAPE) {
        out[pos++] = CMUX_ESCAPE;
        out[pos++] = (uint8_t)(fcs ^ CMUX_ESCAPE_XOR);
    } else {
        out[pos++] = fcs;
    }

    out[pos++] = CMUX_FLAG;
    return pos;
}

int sim7600_cmux_send(sim7600_t *modem, uint8_t channel,
                      const uint8_t *data, size_t len)
{
    if (modem == NULL || data == NULL || modem->port->uart_write == NULL) {
        return SIM7600_ERR_PARAM;
    }

    uint8_t frame[1100];
    size_t flen = cmux_frame_info(channel, CMUX_UIH, data, len,
                                  frame, sizeof(frame));
    if (flen == 0) {
        return SIM7600_ERR_OVERFLOW;
    }

    int rc = modem->port->uart_write(modem->port, frame, flen);
    return rc < 0 ? SIM7600_ERR_IO : SIM7600_OK;
}
