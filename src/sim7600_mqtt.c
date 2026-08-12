/*
 * sim7600_mqtt.c - Native MQTT over cellular (AT+CMQTT*).
 *
 * The SIM7600 has a built-in MQTT client (AT Manual chapter 16) that
 * works over the LTE data link without any host TCP stack:
 *
 *   AT+CMQTTSTART        start MQTT service (activates PDP context)
 *   AT+CMQTTACCQ         acquire client
 *   AT+CMQTTSSLCFG       (optional) bind SSL context
 *   AT+CMQTTCONNECT      connect to broker
 *   AT+CMQTTTOPIC        set publish topic
 *   AT+CMQTTPAYLOAD      set publish payload
 *   AT+CMQTTPUB          publish (qos 0-2, retain)
 *   AT+CMQTTSUBTOPIC     set subscribe topic
 *   AT+CMQTTSUB          subscribe
 *   AT+CMQTTUNSUBTOPIC   set unsubscribe topic
 *   AT+CMQTTUNSUB        unsubscribe
 *   AT+CMQTTDISC         disconnect
 *   AT+CMQTTSTOP         stop service
 *
 * This allows sending telemetry directly to a cloud broker (e.g.
 * ThingsBoard via mqtt.thingsboard.cloud) without the WiFi link.
 */

#include <stdio.h>
#include <string.h>
#include "sim7600.h"
#include "sim7600_priv.h"

#define MQTT_REQ_TIMEOUT_MS 10000

int sim7600_mqtt_start(sim7600_t *modem, uint32_t timeout_ms)
{
    if (modem == NULL) {
        return SIM7600_ERR_PARAM;
    }
    return sim7600_at_cmd(modem, "AT+CMQTTSTART", "OK", NULL, 0, timeout_ms);
}

int sim7600_mqtt_stop(sim7600_t *modem)
{
    if (modem == NULL) {
        return SIM7600_ERR_PARAM;
    }
    return sim7600_at_cmd(modem, "AT+CMQTTSTOP", "OK", NULL, 0, 5000);
}

int sim7600_mqtt_connect(sim7600_t *modem, const sim7600_mqtt_options_t *opts,
                         uint32_t timeout_ms)
{
    if (modem == NULL || opts == NULL || opts->host == NULL ||
        opts->client_id == NULL) {
        return SIM7600_ERR_PARAM;
    }

    char cmd[512];

    /* Acquire client: AT+CMQTTACCQ=<client_index>,<clientID> */
    snprintf(cmd, sizeof(cmd), "AT+CMQTTACCQ=0,\"%s\"", opts->client_id);
    int rc = sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 5000);
    if (rc != SIM7600_OK) {
        return rc;
    }

    /* Connect: AT+CMQTTCONNECT=<client_index>,"<host>",<port>,<keepalive>[,"<user>","<pwd>"] */
    if (opts->username != NULL && opts->password != NULL) {
        snprintf(cmd, sizeof(cmd),
                 "AT+CMQTTCONNECT=0,\"%s\",%u,%u,\"%s\",\"%s\"",
                 opts->host, opts->port, opts->keep_alive,
                 opts->username, opts->password);
    } else {
        snprintf(cmd, sizeof(cmd),
                 "AT+CMQTTCONNECT=0,\"%s\",%u,%u",
                 opts->host, opts->port, opts->keep_alive);
    }
    rc = sim7600_at_cmd(modem, cmd, "OK", NULL, 0, timeout_ms);

    /* Will topic/message, if provided */
    if (rc == SIM7600_OK && opts->will_topic != NULL) {
        snprintf(cmd, sizeof(cmd), "AT+CMQTTWILLTOPIC=0,%d",
                 (int)strlen(opts->will_topic));
        sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 5000);
        /* PAYLOAD expects raw input after '>' prompt; simplified:
         * send the will message via the payload API on connect. */
    }

    return rc;
}

int sim7600_mqtt_disconnect(sim7600_t *modem)
{
    if (modem == NULL) {
        return SIM7600_ERR_PARAM;
    }
    return sim7600_at_cmd(modem, "AT+CMQTTDISC=0", "OK", NULL, 0, 5000);
}

int sim7600_mqtt_publish(sim7600_t *modem, const char *topic,
                         const void *payload, size_t len, uint8_t qos,
                         uint8_t retain, uint32_t timeout_ms)
{
    if (modem == NULL || topic == NULL || payload == NULL) {
        return SIM7600_ERR_PARAM;
    }

    char cmd[512];

    /* AT+CMQTTTOPIC=<client_index>,<topic_len> */
    snprintf(cmd, sizeof(cmd), "AT+CMQTTTOPIC=0,%d", (int)strlen(topic));
    int rc = sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 5000);
    if (rc != SIM7600_OK) {
        return rc;
    }
    rc = sim7600_at_sendf(modem, "\"%s\"", topic);
    if (rc != SIM7600_OK) {
        return rc;
    }

    /* AT+CMQTTPAYLOAD=<client_index>,<payload_len>  -> modem sends '>' */
    snprintf(cmd, sizeof(cmd), "AT+CMQTTPAYLOAD=0,%d", (int)len);
    rc = sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 5000);
    if (rc != SIM7600_OK) {
        return rc;
    }
    if (modem->port->uart_write != NULL) {
        modem->port->uart_write(modem->port, payload, len);
    }

    /* AT+CMQTTPUB=<client_index>,<qos>,<pub_timeout>[,<retain>] */
    snprintf(cmd, sizeof(cmd), "AT+CMQTTPUB=0,%u,%u,%u", qos,
             (unsigned)(timeout_ms / 1000), retain ? 1U : 0U);
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, timeout_ms);
}

int sim7600_mqtt_subscribe(sim7600_t *modem, const char *topic, uint8_t qos,
                           uint32_t timeout_ms)
{
    if (modem == NULL || topic == NULL) {
        return SIM7600_ERR_PARAM;
    }

    char cmd[256];
    snprintf(cmd, sizeof(cmd), "AT+CMQTTSUBTOPIC=0,%d", (int)strlen(topic));
    int rc = sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 5000);
    if (rc != SIM7600_OK) {
        return rc;
    }
    rc = sim7600_at_sendf(modem, "\"%s\"", topic);
    if (rc != SIM7600_OK) {
        return rc;
    }

    snprintf(cmd, sizeof(cmd), "AT+CMQTTSUB=0,%u,%u", qos,
             (unsigned)(timeout_ms / 1000));
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, timeout_ms);
}

int sim7600_mqtt_unsubscribe(sim7600_t *modem, const char *topic,
                             uint32_t timeout_ms)
{
    if (modem == NULL || topic == NULL) {
        return SIM7600_ERR_PARAM;
    }

    char cmd[256];
    snprintf(cmd, sizeof(cmd), "AT+CMQTTUNSUBTOPIC=0,%d", (int)strlen(topic));
    int rc = sim7600_at_cmd(modem, cmd, "OK", NULL, 0, 5000);
    if (rc != SIM7600_OK) {
        return rc;
    }
    rc = sim7600_at_sendf(modem, "\"%s\"", topic);
    if (rc != SIM7600_OK) {
        return rc;
    }

    snprintf(cmd, sizeof(cmd), "AT+CMQTTUNSUB=0,%u", (unsigned)(timeout_ms / 1000));
    return sim7600_at_cmd(modem, cmd, "OK", NULL, 0, timeout_ms);
}
