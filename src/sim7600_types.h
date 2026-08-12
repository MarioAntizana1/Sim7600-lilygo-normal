/*
 * sim7600_types.h - Common types and constants for the SIM7600 driver.
 *
 * Thin AT driver for SIMCOM SIM7600 series (LilyGO T-SIM7600X).
 * C99, framework-agnostic core; I/O goes through sim7600_port_t.
 */

#ifndef SIM7600_TYPES_H
#define SIM7600_TYPES_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ----------------------------------------------------------------
 * Pin map - LilyGO T-SIM7600X (ESP32, LILYGO_SIM7600X)
 * Source: Xinyuan-LilyGO/LilyGo-Modem-Series utilities.h
 * ---------------------------------------------------------------- */
#define SIM7600_GPIO_PWRKEY   4    /* Modem power on/off (HIGH pulse) */
#define SIM7600_GPIO_FLIGHT   25   /* Flight mode: HIGH = exit airplane mode */
#define SIM7600_GPIO_TX       27   /* Modem UART TX (ESP -> modem) */
#define SIM7600_GPIO_RX       26   /* Modem UART RX (modem -> ESP) */
#define SIM7600_GPIO_DTR      32   /* Sleep control: LOW = awake */
#define SIM7600_GPIO_RING     33   /* Ring indicator (LOW = ring) */
#define SIM7600_GPIO_STATUS   34   /* Modem status (input only) */
#define SIM7600_GPIO_BAT_ADC  35   /* Battery ADC (2:1 divider, x2) */
#define SIM7600_GPIO_SOLAR_ADC 36  /* Solar ADC (2:1 divider, x2) */
#define SIM7600_GPIO_LED      12   /* Onboard blue LED (HIGH = ON) */

/* UART / timing defaults (SIM7600 family) */
#define SIM7600_BAUD_DEFAULT        115200U
#define SIM7600_PWRKEY_PULSE_MS     500U    /* power-on pulse */
#define SIM7600_POWEROFF_PULSE_MS   3000U   /* power-off pulse */
#define SIM7600_START_WAIT_MS       15000U  /* wait after power-on */
#define SIM7600_CMUX_CHANNELS       4U      /* virtual ports */

/* ----------------------------------------------------------------
 * Error codes
 * ---------------------------------------------------------------- */
typedef enum {
    SIM7600_OK            = 0,
    SIM7600_ERR_TIMEOUT   = -1,
    SIM7600_ERR_AT        = -2,   /* ERROR / +CME ERROR */
    SIM7600_ERR_IO        = -3,
    SIM7600_ERR_MEMORY    = -4,
    SIM7600_ERR_PARAM     = -5,
    SIM7600_ERR_NOT_READY = -6,   /* modem not powered/registered */
    SIM7600_ERR_CMUX      = -7,
    SIM7600_ERR_FCS       = -8,   /* CMUX frame checksum */
    SIM7600_ERR_OVERFLOW  = -9,
} sim7600_err_t;

/* ----------------------------------------------------------------
 * Network registration status (AT+CREG / AT+CGREG / AT+CEREG)
 * ---------------------------------------------------------------- */
typedef enum {
    SIM7600_REG_UNKNOWN      = -1,
    SIM7600_REG_UNREGISTERED = 0,
    SIM7600_REG_HOME         = 1,
    SIM7600_REG_SEARCHING    = 2,
    SIM7600_REG_DENIED       = 3,
    SIM7600_REG_UNKNOWN_4    = 4,
    SIM7600_REG_ROAMING      = 5,
} sim7600_reg_t;

/* GNSS fix mode (AT+CGNSSINFO <mode>) */
typedef enum {
    SIM7600_FIX_NONE = 0,
    SIM7600_FIX_2D   = 2,
    SIM7600_FIX_3D   = 3,
} sim7600_fix_mode_t;

/* Position source (for MQTT payloads) */
typedef enum {
    SIM7600_SRC_GPS = 0,
    SIM7600_SRC_LBS = 1,
} sim7600_src_t;

/* ----------------------------------------------------------------
 * GPS / GNSS fix (one consolidated fix)
 * ---------------------------------------------------------------- */
typedef struct {
    sim7600_fix_mode_t fix_mode;   /* 0 = no fix, 2 = 2D, 3 = 3D */
    uint8_t  gps_svs;              /* GPS satellites used (00-12) */
    uint8_t  glonass_svs;          /* GLONASS satellites used */
    uint8_t  beidou_svs;           /* BEIDOU satellites used */
    double   lat;                  /* decimal degrees (WGS84) */
    double   lon;                  /* decimal degrees (WGS84) */
    uint16_t date;                 /* ddmmyy */
    uint32_t utc_time_ms;          /* hhmmss.s -> milliseconds since 00:00 */
    float    alt_m;                /* MSL altitude, meters */
    float    speed_kmh;            /* ground speed, km/h (converted) */
    float    course_deg;           /* degrees, 0-360 */
    float    pdop, hdop, vdop;     /* dilution of precision */
    uint8_t  sats_in_view;         /* from GSV (accumulated) */
} sim7600_gnss_fix_t;

/* ----------------------------------------------------------------
 * LBS result (AT+CLBS)
 * ---------------------------------------------------------------- */
typedef struct {
    uint8_t  location_code;        /* 0 = success */
    double   lat;                  /* decimal degrees */
    double   lon;                  /* decimal degrees */
    uint32_t accuracy;             /* positioning accuracy (meters) */
    uint16_t date;                 /* ddmmyy */
    uint32_t utc_time_ms;          /* hhmmss.s */
} sim7600_lbs_result_t;

/* ----------------------------------------------------------------
 * Battery / telemetry
 * ---------------------------------------------------------------- */
typedef struct {
    uint16_t battery_mv;           /* AT+CBC voltage in mV */
    float    temperature_c;        /* AT+CPMUTEMP in Celsius */
} sim7600_telemetry_t;

#ifdef __cplusplus
}
#endif

#endif /* SIM7600_TYPES_H */
