/*
 * nmea_parser.c - NMEA-0183 parser (GGA/RMC/GSV/GSA/VTG).
 *
 * Pure C, no allocation. Input must be a single $ sentence (no CR/LF).
 * Invalid or unrecognized sentences return nonzero without corrupting
 * the accumulator.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "nmea_parser.h"

void nmea_data_reset(nmea_data_t *d)
{
    memset(d, 0, sizeof(*d));
    d->fix_quality = 0;
    d->rmc_valid = false;
    d->gsa_valid = false;
}

/* Convert "ddmm.mmmm" + N/S or E/W to decimal degrees */
static double dm_to_deg(const char *field, char hem)
{
    if (field[0] == '\0') {
        return 0.0;
    }
    double v = atof(field);
    int deg = (int)(v / 100.0);
    double min = v - (double)deg * 100.0;
    double out = (double)deg + min / 60.0;
    if (hem == 'S' || hem == 'W') {
        out = -out;
    }
    return out;
}

static uint32_t hhmmss_to_ms(const char *field)
{
    int hh = 0, mm = 0;
    float ss = 0.0f;
    if (sscanf(field, "%2d%2d%f", &hh, &mm, &ss) == 3) {
        return (uint32_t)(((hh * 60 + mm) * 60) * 1000 + (uint32_t)(ss * 1000.0f));
    }
    return 0;
}

/* Split a sentence into N comma-separated fields. Returns count. */
static int split_fields(const char *sentence, const char **fields, int max_fields)
{
    int count = 0;
    const char *p = sentence;

    while (count < max_fields) {
        fields[count++] = p;
        const char *comma = strchr(p, ',');
        if (comma == NULL) {
            break;
        }
        p = comma + 1;
    }
    return count;
}

static void parse_gga(const char *sentence, nmea_data_t *d)
{
    const char *f[16];
    int n = split_fields(sentence, f, 16);
    if (n < 10) {
        return;
    }

    /* f[0]=talker+GGA, f[1]=time, f[2]=lat, f[3]=N/S, f[4]=lon,
       f[5]=E/W, f[6]=fix, f[7]=sats, f[8]=hdop, f[9]=alt */
    d->utc_time_ms = hhmmss_to_ms(f[1]);
    if (f[2][0] != '\0' && f[3][0] != '\0') {
        d->lat = dm_to_deg(f[2], f[3][0]);
    }
    if (f[4][0] != '\0' && f[5][0] != '\0') {
        d->lon = dm_to_deg(f[4], f[5][0]);
    }
    d->fix_quality = (uint8_t)atoi(f[6]);
    d->sats_used = (uint8_t)atoi(f[7]);
    d->hdop = (float)atof(f[8]);
    d->alt_m = (float)atof(f[9]);
}

static void parse_rmc(const char *sentence, nmea_data_t *d)
{
    const char *f[14];
    int n = split_fields(sentence, f, 14);
    if (n < 10) {
        return;
    }

    /* f[0]=talker+RMC, f[1]=time, f[2]=A/V, f[3]=lat, f[4]=N/S,
       f[5]=lon, f[6]=E/W, f[7]=speed(knots), f[8]=course, f[9]=date */
    d->rmc_valid = (f[2][0] == 'A');
    if (d->rmc_valid) {
        d->utc_time_ms = hhmmss_to_ms(f[1]);
        if (f[3][0] != '\0' && f[4][0] != '\0') {
            d->lat = dm_to_deg(f[3], f[4][0]);
        }
        if (f[5][0] != '\0' && f[6][0] != '\0') {
            d->lon = dm_to_deg(f[5], f[6][0]);
        }
        d->speed_kmh = (float)atof(f[7]) * 1.852f;
        d->course_deg = (float)atof(f[8]);
        d->date = (uint16_t)atoi(f[9]);   /* ddmmyy */
    }
}

static void parse_gsv(const char *sentence, nmea_data_t *d)
{
    const char *f[20];
    int n = split_fields(sentence, f, 20);
    if (n < 4) {
        return;
    }
    /* f[1]=total msgs, f[2]=msg num, f[3]=sats in view */
    d->sats_in_view = (uint8_t)atoi(f[3]);
}

static void parse_gsa(const char *sentence, nmea_data_t *d)
{
    const char *f[18];
    int n = split_fields(sentence, f, 18);
    if (n < 17) {
        return;
    }
    /* f[1]=auto/manual, f[2]=fix mode(1-3), f[15]=pdop, f[16]=hdop, f[17]=vdop
       Note: fields 3-14 are satellite PRNs. */
    d->gsa_valid = true;
    d->fix_mode = (uint8_t)atoi(f[2]);
    d->pdop = (float)atof(f[15]);
    d->hdop = (float)atof(f[16]);
    d->vdop = (float)atof(f[17]);
}

static void parse_vtg(const char *sentence, nmea_data_t *d)
{
    const char *f[10];
    int n = split_fields(sentence, f, 10);
    if (n < 6) {
        return;
    }
    /* f[1]=course, f[2]=T, f[3]=magnetic, f[4]=M, f[5]=speed(knots), f[6]=K */
    d->course_deg = (float)atof(f[1]);
    if (f[6][0] != '\0') {
        d->speed_kmh = (float)atof(f[6]);   /* already km/h in VTG */
    }
}

int nmea_parse(const char *sentence, nmea_data_t *d)
{
    if (sentence == NULL || d == NULL || sentence[0] != '$') {
        return -1;
    }

    /* Identify sentence type: after 3-char talker ID (e.g. "GPGGA") */
    const char *type = strchr(sentence, ',');
    size_t type_len = type ? (size_t)(type - sentence) : strlen(sentence);

    if (type_len >= 5 && strncmp(sentence + 2, "GGA", 3) == 0) {
        parse_gga(sentence, d);
        return 0;
    }
    if (type_len >= 5 && strncmp(sentence + 2, "RMC", 3) == 0) {
        parse_rmc(sentence, d);
        return 0;
    }
    if (type_len >= 5 && strncmp(sentence + 2, "GSV", 3) == 0) {
        parse_gsv(sentence, d);
        return 0;
    }
    if (type_len >= 5 && strncmp(sentence + 2, "GSA", 3) == 0) {
        parse_gsa(sentence, d);
        return 0;
    }
    if (type_len >= 5 && strncmp(sentence + 2, "VTG", 3) == 0) {
        parse_vtg(sentence, d);
        return 0;
    }
    return -1;
}
