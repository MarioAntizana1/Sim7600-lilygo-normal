/*
 * sim7600_telemetry.c - Battery and temperature readings.
 *
 *   AT+CBC       battery voltage (mV)
 *   AT+CPMUTEMP  modem temperature (0.1C resolution)
 */

#include <stdio.h>
#include "sim7600.h"
#include "sim7600_priv.h"

int sim7600_telemetry_battery_mv(sim7600_t *modem)
{
    if (modem == NULL) {
        return 0;
    }

    char resp[64];
    int rc = sim7600_at_query(modem, "AT+CBC", "+CBC:",
                              resp, sizeof(resp), 2000);
    if (rc != SIM7600_OK) {
        return 0;
    }

    /* +CBC: <bcs>,<bcl>,<voltage> */
    int bcs = 0, bcl = 0, mv = 0;
    if (sscanf(resp, " %d,%d,%d", &bcs, &bcl, &mv) == 3) {
        return mv;
    }
    return 0;
}

int sim7600_telemetry_temperature(sim7600_t *modem, float *temp_c)
{
    if (modem == NULL || temp_c == NULL) {
        return SIM7600_ERR_PARAM;
    }

    char resp[64];
    int rc = sim7600_at_query(modem, "AT+CPMUTEMP", "+CPMUTEMP:",
                              resp, sizeof(resp), 2000);
    if (rc != SIM7600_OK) {
        return rc;
    }

    /* +CPMUTEMP: <temp> in 0.1C */
    int raw = 0;
    if (sscanf(resp, " %d", &raw) != 1) {
        return SIM7600_ERR_AT;
    }
    *temp_c = (float)raw / 10.0f;
    return SIM7600_OK;
}
