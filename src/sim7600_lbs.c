/*
 * sim7600_lbs.c - Base-station location (LBS) fallback.
 *
 * AT+CLBS=1 returns tower-triangulated position when GPS signal is lost
 * (tunnels, garages, urban canyons). Accuracy is typically 200m-2km
 * depending on tower density. Requires an active SIM and cellular network.
 *
 * Response: +CLBS: <locationcode>[,<lat>,<lon>,<acc>[,<date>,<time>]]
 *   locationcode 0 = success, lat/lon in decimal degrees, acc in meters.
 */

#include <stdio.h>
#include <string.h>
#include "sim7600.h"
#include "sim7600_priv.h"

int sim7600_lbs_get_position(sim7600_t *modem, sim7600_lbs_result_t *result,
                             uint32_t timeout_ms)
{
    if (modem == NULL || result == NULL) {
        return SIM7600_ERR_PARAM;
    }

    char resp[160];
    int rc = sim7600_at_query(modem, "AT+CLBS=1", "+CLBS:",
                              resp, sizeof(resp), timeout_ms);
    if (rc != SIM7600_OK) {
        return rc;
    }

    const char *s = resp;
    while (*s == ' ') {
        s++;
    }

    int code = 0;
    double lat = 0.0, lon = 0.0;
    int acc = 0, date = 0;
    char time_str[16] = {0};

    int n = sscanf(s, "%d,%lf,%lf,%d,%d,%15s", &code, &lat, &lon, &acc,
                   &date, time_str);

    memset(result, 0, sizeof(*result));
    result->location_code = (uint8_t)code;

    if (code != 0) {
        return SIM7600_OK;   /* caller checks location_code */
    }
    if (n < 4) {
        return SIM7600_ERR_AT;
    }

    result->lat = lat;
    result->lon = lon;
    result->accuracy = (uint32_t)acc;
    result->date = (uint16_t)date;

    if (n >= 6 && time_str[0] != '\0') {
        int hh = 0, mm = 0;
        float ss = 0.0f;
        if (sscanf(time_str, "%2d%2d%f", &hh, &mm, &ss) == 3) {
            result->utc_time_ms = (uint32_t)(((hh * 60 + mm) * 60) * 1000 +
                                             (uint32_t)(ss * 1000.0f));
        }
    }

    return SIM7600_OK;
}
