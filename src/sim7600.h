/*
 * sim7600.h - Public API of the SIM7600 thin AT driver.
 *
 * Architecture:
 *   sim7600_t            -> driver instance (opaque)
 *   sim7600_port_t       -> platform I/O (UART/GPIO/time)
 *   sim7600_at_*         -> AT command transport + URC dispatch
 *   sim7600_power_*      -> power-on/off sequence (PWRKEY/FLIGHT/DTR)
 *   sim7600_cmux_*       -> GSM 07.10 multiplexer (4 virtual channels)
 *   sim7600_gps_*        -> GPS/GNSS session, NMEA config, CGNSSINFO
 *   sim7600_lbs_*        -> base-station location fallback
 *   sim7600_net_*        -> network status, signal, operator
 *   sim7600_telemetry_*  -> battery, temperature
 *   sim7600_mqtt_*       -> native modem MQTT over cellular (AT+CMQTT*)
 *   nmea_parser_*        -> NMEA sentence parsing (GGA/RMC/GSV/GSA/VTG)
 *
 * License: MIT
 */

#ifndef SIM7600_H
#define SIM7600_H

#include "sim7600_types.h"
#include "sim7600_port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque driver handle */
typedef struct sim7600 sim7600_t;

/* Callback for unsolicited result codes (URC) */
typedef void (*sim7600_urc_cb_t)(sim7600_t *modem, const char *urc_line, void *user);

/* Callback for incoming NMEA sentence (raw, no trailing CR/LF) */
typedef void (*sim7600_nmea_cb_t)(sim7600_t *modem, const char *sentence, void *user);

/* ----------------------------------------------------------------
 * Driver lifecycle
 * ---------------------------------------------------------------- */

/* Initialize driver instance with a port implementation.
 * Returns 0 on success, negative on error. */
int sim7600_init(sim7600_t **out, sim7600_port_t *port);

/* Free driver resources. */
void sim7600_free(sim7600_t *modem);

/* Set URC callback (any unsolicited line not consumed by the API). */
void sim7600_set_urc_callback(sim7600_t *modem, sim7600_urc_cb_t cb, void *user);

/* Set NMEA callback (sentences arriving on AT port via CGPSINFOCFG). */
void sim7600_set_nmea_callback(sim7600_t *modem, sim7600_nmea_cb_t cb, void *user);

/* ----------------------------------------------------------------
 * AT transport
 * ---------------------------------------------------------------- */

/* Send a command without waiting for response. */
int sim7600_at_send(sim7600_t *modem, const char *command);

/* Send a formatted command (printf-style) without waiting. */
int sim7600_at_sendf(sim7600_t *modem, const char *fmt, ...);

/* Send command and wait for one of expect tokens.
 * Returns 0 if a token matched, SIM7600_ERR_TIMEOUT otherwise.
 * If resp != NULL, the first response line is copied into it. */
int sim7600_at_cmd(sim7600_t *modem, const char *command,
                   const char *expect, char *resp, size_t resp_size,
                   uint32_t timeout_ms);

/* Send command expecting a "+XXX:" data response, returns the data line
 * without the prefix. E.g. sim7600_at_query(modem, "AT+CGNSSINFO", "+CGNSSINFO:",
 * buf, size, 1500). */
int sim7600_at_query(sim7600_t *modem, const char *command, const char *prefix,
                     char *out, size_t out_size, uint32_t timeout_ms);

/* Pump the RX line once: process bytes for URCs/NMEA/CMUX.
 * Call from the main loop or a dedicated task. */
void sim7600_at_pump(sim7600_t *modem);

/* Wait until the modem responds to AT (echo test). */
int sim7600_at_ping(sim7600_t *modem, uint32_t timeout_ms);

/* ----------------------------------------------------------------
 * Power management
 * ---------------------------------------------------------------- */

/* Perform the full power-on sequence:
 *   FLIGHT=HIGH, DTR=LOW, PWRKEY pulse 500ms, wait 15s. */
int sim7600_power_on(sim7600_t *modem);

/* Power off: PWRKEY pulse 3000ms. */
int sim7600_power_off(sim7600_t *modem);

/* ----------------------------------------------------------------
 * CMUX (multiplexer over UART)
 * ---------------------------------------------------------------- */

/* Enable CMUX (AT+CMUX=0). After this, the AT channel is channel 0.
 * Returns 0 on success. */
int sim7600_cmux_enable(sim7600_t *modem);

/* Disable CMUX (AT+CMUX=0 off -> requires modem restart typically). */
int sim7600_cmux_disable(sim7600_t *modem);

/* Register a data callback for a virtual channel (e.g. channel 2 = NMEA).
 * nmea_cb receives complete NMEA sentences from that channel. */
int sim7600_cmux_set_channel_cb(sim7600_t *modem, uint8_t channel,
                                sim7600_nmea_cb_t cb, void *user);

/* ----------------------------------------------------------------
 * GPS / GNSS
 * ---------------------------------------------------------------- */

/* Start GPS session (AT+CGPS=1). */
int sim7600_gps_start(sim7600_t *modem);

/* Stop GPS session (AT+CGPS=0). */
int sim7600_gps_stop(sim7600_t *modem);

/* Configure NMEA sentence mask (AT+CGPSNMEA). Bitmask of sentence bits:
 *   bit0 GPGGA, bit1 GPRMC, bit2 GPGSV, bit3 GPGSA, bit4 GPVTG,
 *   bit6 GLGSV, bit7 GNGSA, bit8 GNGNS, bit10 GAGSV, bit16/17 BDGSA/BDGSV
 * Example: 31 = GGA+RMC+GSV+GSA+VTG. Requires modem reboot to take effect. */
int sim7600_gps_set_nmea_mask(sim7600_t *modem, uint32_t mask);

/* Set NMEA output rate (AT+CGPSNMEARATE): 0 = 1Hz, 1 = 10Hz. */
int sim7600_gps_set_rate(sim7600_t *modem, uint8_t rate);

/* Configure GNSS support mode (AT+CGNSSMODE): gnss_mode bitmask
 *   bit0 GLONASS, bit1 BEIDOU, bit2 GALILEO, bit3 QZSS. GPS always on.
 * dpo_mode: 1 = enable dynamic power optimization. Requires reboot. */
int sim7600_gps_set_gnss_mode(sim7600_t *modem, uint8_t gnss_mode, uint8_t dpo_mode);

/* Report NMEA sentences periodically on the AT port (AT+CGPSINFOCFG).
 * time = interval in seconds (0 disables), config = same bitmask as above.
 * Sentences are delivered via the NMEA callback. */
int sim7600_gps_set_info_cfg(sim7600_t *modem, uint8_t time, uint32_t config);

/* Get one consolidated fix (AT+CGNSSINFO). Returns 0 and fills fix on success. */
int sim7600_gps_get_fix(sim7600_t *modem, sim7600_gnss_fix_t *fix, uint32_t timeout_ms);

/* Cold start GPS (AT+CGPSCOLD). GPS must be stopped first. */
int sim7600_gps_cold_start(sim7600_t *modem);

/* Hot start GPS (AT+CGPSHOT). GPS must be stopped first. */
int sim7600_gps_hot_start(sim7600_t *modem);

/* AGPS XTRA: enable/disable (AT+CGPSXE). */
int sim7600_gps_xtra_enable(sim7600_t *modem, uint8_t on);

/* AGPS XTRA: download assistant file now (AT+CGPSXD). */
int sim7600_gps_xtra_download(sim7600_t *modem, uint32_t timeout_ms);

/* AGPS XTRA: auto-download on boot (AT+CGPSXDAUTO). */
int sim7600_gps_xtra_auto(sim7600_t *modem, uint8_t on);

/* ----------------------------------------------------------------
 * LBS (base-station location fallback)
 * ---------------------------------------------------------------- */

/* Query cell-tower location (AT+CLBS=1). result.accuracy = meters.
 * Returns 0 and fills result on success. */
int sim7600_lbs_get_position(sim7600_t *modem, sim7600_lbs_result_t *result,
                             uint32_t timeout_ms);

/* ----------------------------------------------------------------
 * Network status
 * ---------------------------------------------------------------- */

/* Signal quality (AT+CSQ). Returns RSSI in dBm (-113..-51), or 0. */
int sim7600_net_signal_dbm(sim7600_t *modem);

/* Registration status (AT+CREG). */
sim7600_reg_t sim7600_net_reg_status(sim7600_t *modem);

/* Operator name (AT+COPS). Copies into out. */
int sim7600_net_operator(sim7600_t *modem, char *out, size_t out_size);

/* Network system mode (AT+CNSMOD) -> "LTE"/"WCDMA"/"GSM"/"NO SERVICE". */
int sim7600_net_system_mode(sim7600_t *modem, char *out, size_t out_size);

/* ----------------------------------------------------------------
 * Telemetry
 * ---------------------------------------------------------------- */

/* Battery voltage via AT+CBC (mV). */
int sim7600_telemetry_battery_mv(sim7600_t *modem);

/* Modem temperature via AT+CPMUTEMP (Celsius, 0.1 resolution -> float). */
int sim7600_telemetry_temperature(sim7600_t *modem, float *temp_c);

/* ----------------------------------------------------------------
 * Native MQTT over cellular (AT+CMQTT*) - optional LTE data link
 * ---------------------------------------------------------------- */

typedef struct sim7600_mqtt_options {
    const char *client_id;
    const char *host;              /* broker address */
    uint16_t    port;              /* default 1883 (or 8883 for TLS) */
    uint8_t     ssl_ctx_index;     /* 0-9, set via sim7600_ssl_* */
    uint8_t     keep_alive;        /* seconds */
    const char *username;
    const char *password;
    const char *will_topic;
    const char *will_message;
    uint8_t     will_qos;
    uint8_t     will_retain;
} sim7600_mqtt_options_t;

/* Start MQTT service (activates PDP context, AT+CMQTTSTART). */
int sim7600_mqtt_start(sim7600_t *modem, uint32_t timeout_ms);

/* Stop MQTT service (AT+CMQTTSTOP). */
int sim7600_mqtt_stop(sim7600_t *modem);

/* Connect to broker (AT+CMQTTCONNECT). */
int sim7600_mqtt_connect(sim7600_t *modem, const sim7600_mqtt_options_t *opts,
                         uint32_t timeout_ms);

/* Disconnect (AT+CMQTTDISC). */
int sim7600_mqtt_disconnect(sim7600_t *modem);

/* Publish (AT+CMQTTTOPIC + AT+CMQTTPAYLOAD + AT+CMQTTPUB).
 * qos: 0-2, retain: 0/1. */
int sim7600_mqtt_publish(sim7600_t *modem, const char *topic,
                         const void *payload, size_t len, uint8_t qos,
                         uint8_t retain, uint32_t timeout_ms);

/* Subscribe (AT+CMQTTSUBTOPIC + AT+CMQTTSUB). qos: 0-2. */
int sim7600_mqtt_subscribe(sim7600_t *modem, const char *topic, uint8_t qos,
                           uint32_t timeout_ms);

/* Unsubscribe (AT+CMQTTUNSUBTOPIC + AT+CMQTTUNSUB). */
int sim7600_mqtt_unsubscribe(sim7600_t *modem, const char *topic,
                             uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif /* SIM7600_H */
