/*
 * sim7600_gps.c - GPS/GNSS control.
 *
 * Implements the SIM7600 GPS command set (AT Manual chapter 17):
 *   AT+CGPS           start/stop session
 *   AT+CGPSNMEA       NMEA sentence mask (bitmask)
 *   AT+CGPSNMEARATE   output rate: 0=1Hz, 1=10Hz
 *   AT+CGNSSMODE      multi-constellation (GPS+GLONASS+BEIDOU+GALILEO+QZSS)
 *   AT+CGPSINFOCFG    periodic NMEA report on AT port (push mode)
 *   AT+CGNSSINFO      consolidated fix (lat/lon/alt/speed/DOP/sats)
 *   AT+CGPSCOLD/HOT   restart modes
 *   AT+CGPSXE/XD/XDAUTO  AGPS XTRA assist
 *
 * Two extraction strategies are supported:
 *   A) Push mode:  AT+CGPSINFOCFG=1,31 -> modem pushes NMEA sentences
 *                  every second on the AT port; driver dispatches them to
 *                  the NMEA callback.  (default, simplest)
 *   B) CMUX mode:  enable CMUX, dedicate channel 2 to NMEA, get 10Hz.
 *                  (see sim7600_cmux_* and the project docs)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim7600.h"
#include "sim7600_priv.h"

/* CGNSSINFO response fields:
 * +CGNSSINFO: <mode>,<GPS-SVs>,<GLONASS-SVs>,<BEIDOU-SVs>,
 *   <lat>,<N/S>,<lon>,<E/W>,<date>,<UTC-time>,<alt>,<speed>,<course>,
 *   <PDOP>,<HDOP>,<VDOP>
 */
static int parse_dm_to_deg(const char *str, char hem, double *out_deg)
{
    /* Input "ddmm.mmmmmm" (lat) or "dddmm.mmmmmm" (lon) */
    double value = atof(str);
    int deg = (int)(value / 100.0);
    double min = value - (double)deg * 100.0;
    double deg_out = (double)deg + min / 60.0;
    if (hem == 'S' || hem == 'W') {
        deg_out = -deg_out;
    }
    *out_deg = deg_out;
    return SIM7600_OK;
}

static uint32_t parse_utc_to_ms(const char *str)
{
    /* "hhmmss.s" -> ms since midnight */
    int hh = 0, mm = 0;
    float ss = 0.0f;
    if (sscanf(str, "%2d%2d%f", &hh, &mm, &ss) == 3) {
        return (uint32_t)(((hh * 60 + mm) * 60) * 1000 + (uint32_t)(ss * 1000.0f));
    }
    return 0;
}

int sim7600_gps_start(sim7600_t *modem)
{
    return sim7600_at_cmd(modem, "AT+CGPS=1", "OK", NULL, 0, 3000);
}

int sim7600_gps_stop(sim7600_t *modem)
{
    return sim7600_at_cmd(modem, "AT+CGPS=0", "OK", NULL, 0, 3000);
}

int sim7600_gps_set_nmea_mask(sim7600_t *modem, uint32_t mask)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CGPSNMEA=%lu", (unsigned long)mask);
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 3000);
}

int sim7600_gps_set_rate(sim7600_t *modem, uint8_t rate)
{
    if (rate > 1) {
        return SIM7600_ERR_PARAM;
    }
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CGPSNMEARATE=%u", rate);
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 3000);
}

int sim7600_gps_set_gnss_mode(sim7600_t *modem, uint8_t gnss_mode, uint8_t dpo_mode)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CGNSSMODE=%u,%u", gnss_mode, dpo_mode);
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 3000);
}

int sim7600_gps_set_info_cfg(sim7600_t *modem, uint8_t time, uint32_t config)
{
    char cmd[48];
    snprintf(cmd, sizeof(cmd), "AT+CGPSINFOCFG=%u,%lu", time,
             (unsigned long)config);
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 3000);
}

int sim7600_gps_get_fix(sim7600_t *modem, sim7600_gnss_fix_t *fix,
                        uint32_t timeout_ms)
{
    if (modem == NULL || fix == NULL) {
        return SIM7600_ERR_PARAM;
    }

    char resp[256];
    int rc = sim7600_at_query(modem, "AT+CGNSSINFO", "+CGNSSINFO:",
                              resp, sizeof(resp), timeout_ms);
    if (rc != SIM7600_OK) {
        return rc;
    }

    /* Reset */
    memset(fix, 0, sizeof(*fix));

    /* Skip leading space if present */
    const char *s = resp;
    while (*s == ' ') {
        s++;
    }

    int mode = 0, gps = 0, glo = 0, bd = 0;
    char lat[16] = {0}, ns = 0, lon[16] = {0}, ew = 0;
    int date = 0;
    char utc[16] = {0};
    float alt = 0.0f, speed_knots = 0.0f, course = 0.0f;
    float pdop = 0.0f, hdop = 0.0f, vdop = 0.0f;

    int n = sscanf(s,
                   "%d,%d,%d,%d,%15[^,],%c,%15[^,],%c,%d,%15[^,],%f,%f,%f,%f,%f,%f",
                   &mode, &gps, &glo, &bd,
                   lat, &ns, lon, &ew, &date, utc,
                   &alt, &speed_knots, &course, &pdop, &hdop, &vdop);

    if (n < 10) {
        /* No fix -> all fields empty ("+CGNSSINFO: ,,,,,,,,,,,,,,,") */
        fix->fix_mode = SIM7600_FIX_NONE;
        return SIM7600_OK;
    }

    fix->fix_mode = (sim7600_fix_mode_t)mode;
    fix->gps_svs = (uint8_t)gps;
    fix->glonass_svs = (uint8_t)glo;
    fix->beidou_svs = (uint8_t)bd;
    fix->date = (uint16_t)date;
    fix->utc_time_ms = parse_utc_to_ms(utc);
    fix->alt_m = alt;
    fix->speed_kmh = speed_knots * 1.852f;   /* knots -> km/h */
    fix->course_deg = course;
    fix->pdop = pdop;
    fix->hdop = hdop;
    fix->vdop = vdop;

    parse_dm_to_deg(lat, ns, &fix->lat);
    parse_dm_to_deg(lon, ew, &fix->lon);

    return SIM7600_OK;
}

int sim7600_gps_cold_start(sim7600_t *modem)
{
    return sim7600_at_cmd(modem, "AT+CGPSCOLD", "OK", NULL, 0, 5000);
}

int sim7600_gps_hot_start(sim7600_t *modem)
{
    return sim7600_at_cmd(modem, "AT+CGPSHOT", "OK", NULL, 0, 5000);
}

int sim7600_gps_xtra_enable(sim7600_t *modem, uint8_t on)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CGPSXE=%u", on);
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 3000);
}

int sim7600_gps_xtra_download(sim7600_t *modem, uint32_t timeout_ms)
{
    return sim7600_at_cmd(modem, "AT+CGPSXD", "OK", NULL, 0, timeout_ms);
}

int sim7600_gps_xtra_auto(sim7600_t *modem, uint8_t on)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CGPSXDAUTO=%u", on);
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 3000);
}
