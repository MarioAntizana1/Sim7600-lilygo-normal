/*
 * nmea_parser.h - NMEA-0183 sentence parser for GPS/GNSS.
 *
 * Supports: GGA, RMC, GSV, GSA, VTG.
 * Framework-agnostic, no allocation, thread-safe when used from one task.
 */

#ifndef NMEA_PARSER_H
#define NMEA_PARSER_H

#include <stdbool.h>
#include <stdint.h>
#include "sim7600_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Parsed NMEA data accumulator (one per sentence type or combined) */
typedef struct {
    /* GGA */
    uint32_t utc_time_ms;      /* hhmmss.s -> ms */
    double   lat;              /* decimal degrees */
    double   lon;              /* decimal degrees */
    uint8_t  fix_quality;      /* 0=invalid, 1=GPS, 2=DGPS */
    uint8_t  sats_used;        /* from GGA */
    float    hdop;
    float    alt_m;            /* MSL */
    /* RMC */
    bool     rmc_valid;
    float    speed_kmh;        /* converted from knots */
    float    course_deg;
    uint16_t date;             /* ddmmyy */
    /* GSV (accumulated) */
    uint8_t  sats_in_view;
    /* GSA */
    bool     gsa_valid;
    float    pdop, vdop;
    uint8_t  fix_mode;         /* 1=no fix, 2=2D, 3=3D */
} nmea_data_t;

/* Parse one NMEA sentence (e.g. "$GPGGA,...") and update data.
 * Returns 0 on success (sentence recognized), nonzero if not recognized. */
int nmea_parse(const char *sentence, nmea_data_t *data);

/* Reset all fields to zero / invalid. */
void nmea_data_reset(nmea_data_t *data);

#ifdef __cplusplus
}
#endif

#endif /* NMEA_PARSER_H */
