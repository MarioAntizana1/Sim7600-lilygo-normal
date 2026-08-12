/*
 * basic_gps.ino - Minimal SIM7600 example (LilyGO T-SIM7600X).
 *
 * Powers on the modem, starts GPS, configures NMEA output at 1Hz on the
 * AT port (push mode), parses sentences and logs fixes to serial.
 *
 * Platform: PlatformIO + ESP-IDF (see platformio.ini)
 */

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_log.h"

#include "sim7600.h"
#include "sim7600_port_esp32.h"
#include "nmea_parser.h"

#define TAG "GPS_EXAMPLE"

static sim7600_port_t port;
static sim7600_t *modem = NULL;

/* NMEA sentence callback (push mode) */
static void on_nmea(sim7600_t *m, const char *sentence, void *user)
{
    (void)m;
    (void)user;

    static nmea_data_t data;
    if (nmea_parse(sentence, &data) == 0) {
        if (strncmp(sentence + 2, "RMC", 3) == 0 && data.rmc_valid) {
            ESP_LOGI(TAG, "FIX lat=%.6f lon=%.6f spd=%.1f km/h crs=%.1f",
                     data.lat, data.lon, data.speed_kmh, data.course_deg);
        }
    }
}

/* URC callback (diagnostics) */
static void on_urc(sim7600_t *m, const char *line, void *user)
{
    (void)m;
    (void)user;
    ESP_LOGI(TAG, "URC: %s", line);
}

void app_main(void)
{
    ESP_LOGI(TAG, "=== SIM7600 basic GPS ===");

    /* 1. Create ESP-IDF port (UART1, T-SIM7600X pins) */
    int rc = sim7600_port_esp32_create(&port, UART_NUM_1,
                                       SIM7600_BAUD_DEFAULT,
                                       SIM7600_GPIO_TX, SIM7600_GPIO_RX);
    if (rc != 0) {
        ESP_LOGE(TAG, "port create failed");
        return;
    }
    port.uart_init(&port, SIM7600_BAUD_DEFAULT, SIM7600_GPIO_TX, SIM7600_GPIO_RX);

    /* 2. Driver instance */
    if (sim7600_init(&modem, &port) != SIM7600_OK) {
        ESP_LOGE(TAG, "driver init failed");
        return;
    }
    sim7600_set_nmea_callback(modem, on_nmea, NULL);
    sim7600_set_urc_callback(modem, on_urc, NULL);

    /* 3. Power on + AT ping */
    if (sim7600_power_on(modem) != SIM7600_OK) {
        ESP_LOGE(TAG, "modem did not respond to AT");
        return;
    }
    ESP_LOGI(TAG, "Modem OK");

    /* 4. Configure GNSS: multi-constellation + NMEA sentences GGA/RMC/GSV/GSA/VTG */
    sim7600_gps_set_gnss_mode(modem, 15, 1);        /* GPS+GLONASS+BEIDOU+GALILEO */
    sim7600_gps_set_nmea_mask(modem, 31);           /* GGA+RMC+GSV+GSA+VTG */
    sim7600_gps_set_info_cfg(modem, 1, 31);         /* push NMEA every 1s */

    /* 5. Start session */
    if (sim7600_gps_start(modem) != SIM7600_OK) {
        ESP_LOGE(TAG, "GPS start failed");
        return;
    }
    ESP_LOGI(TAG, "GPS session started - waiting for fix...");

    /* 6. Pump loop */
    while (1) {
        sim7600_at_pump(modem);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
