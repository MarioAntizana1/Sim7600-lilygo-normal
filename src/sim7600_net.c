/*
 * sim7600_net.c - Network status: signal, registration, operator.
 *
 *   AT+CSQ      signal quality (0-31, 99 = unknown)
 *   AT+CREG     circuit registration status
 *   AT+COPS     operator name
 *   AT+CNSMOD   network system mode (LTE/WCDMA/GSM/NO SERVICE)
 */

#include <stdio.h>
#include <string.h>
#include "sim7600.h"
#include "sim7600_priv.h"

int sim7600_net_signal_dbm(sim7600_t *modem)
{
    if (modem == NULL) {
        return SIM7600_ERR_PARAM;
    }

    char resp[64];
    int rc = sim7600_at_query(modem, "AT+CSQ", "+CSQ:",
                              resp, sizeof(resp), 1000);
    if (rc != SIM7600_OK) {
        return 0;
    }

    int csq = 99;
    if (sscanf(resp, " %d", &csq) != 1) {
        return 0;
    }
    if (csq == 99) {
        return 0;
    }

    /* CSQ 0-31 -> RSSI in dBm (-113..-51) */
    return -113 + 2 * csq;
}

sim7600_reg_t sim7600_net_reg_status(sim7600_t *modem)
{
    if (modem == NULL) {
        return SIM7600_REG_UNKNOWN;
    }

    char resp[64];
    int rc = sim7600_at_query(modem, "AT+CREG?", "+CREG:",
                              resp, sizeof(resp), 1000);
    if (rc != SIM7600_OK) {
        return SIM7600_REG_UNKNOWN;
    }

    int stat = -1;
    /* Formats: +CREG: <stat>  or  +CREG: <n>,<stat> */
    sscanf(resp, " %*d,%d", &stat);
    if (stat < 0) {
        sscanf(resp, " %d", &stat);
    }
    return (sim7600_reg_t)stat;
}

int sim7600_net_operator(sim7600_t *modem, char *out, size_t out_size)
{
    if (modem == NULL || out == NULL || out_size == 0) {
        return SIM7600_ERR_PARAM;
    }

    char resp[128];
    int rc = sim7600_at_query(modem, "AT+COPS?", "+COPS:",
                              resp, sizeof(resp), 1000);
    if (rc != SIM7600_OK) {
        return rc;
    }

    /* +COPS: 0,0,"Operator"  -> extract quoted name */
    char name[64] = {0};
    const char *q1 = strchr(resp, '"');
    if (q1 == NULL) {
        snprintf(out, out_size, "unknown");
        return SIM7600_OK;
    }
    const char *q2 = strchr(q1 + 1, '"');
    if (q2 == NULL) {
        snprintf(out, out_size, "unknown");
        return SIM7600_OK;
    }
    size_t len = (size_t)(q2 - q1 - 1);
    if (len >= sizeof(name)) {
        len = sizeof(name) - 1;
    }
    memcpy(name, q1 + 1, len);
    name[len] = '\0';
    snprintf(out, out_size, "%s", name);
    return SIM7600_OK;
}

int sim7600_net_system_mode(sim7600_t *modem, char *out, size_t out_size)
{
    if (modem == NULL || out == NULL || out_size == 0) {
        return SIM7600_ERR_PARAM;
    }

    char resp[64];
    int rc = sim7600_at_query(modem, "AT+CNSMOD?", "+CNSMOD:",
                              resp, sizeof(resp), 1000);
    if (rc != SIM7600_OK) {
        snprintf(out, out_size, "UNKNOWN");
        return SIM7600_OK;
    }

    int mode = 0;
    sscanf(resp, " %d", &mode);

    /* CNSMOD values: 0=NO SERVICE, 2=GSM, 3=GSM+EGPRS, 7=WCDMA,
     * 9=WCDMA+HSDPA, 13=LTE, 15=LTE+WCDMA, 19=LTE+GSM ... */
    switch (mode) {
    case 0:  snprintf(out, out_size, "NO SERVICE"); break;
    case 2:
    case 3:  snprintf(out, out_size, "GSM"); break;
    case 7:
    case 9:  snprintf(out, out_size, "WCDMA"); break;
    case 13:
    case 14:
    case 15: snprintf(out, out_size, "LTE"); break;
    default: snprintf(out, out_size, "MODE%d", mode); break;
    }
    return SIM7600_OK;
}
