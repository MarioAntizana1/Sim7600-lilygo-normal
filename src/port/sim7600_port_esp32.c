/*
 * sim7600_port_esp32.c - ESP-IDF implementation of the port layer.
 *
 * UART1 (default pins 26 RX / 27 TX) at 115200 baud.
 * GPIO access via the standard ESP-IDF driver.
 */

#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "sim7600_port.h"

#define PORT_TAG "SIM7600_PORT"

typedef struct {
    uart_port_t uart_num;
    int tx_pin;
    int rx_pin;
    int pwrkey_pin;
    int flight_pin;
    int dtr_pin;
} esp32_port_ctx_t;

static int port_uart_init(sim7600_port_t *p, uint32_t baud, int tx_pin, int rx_pin)
{
    esp32_port_ctx_t *ctx = (esp32_port_ctx_t *)p->ctx;
    if (ctx == NULL) {
        return -1;
    }

    ctx->tx_pin = tx_pin;
    ctx->rx_pin = rx_pin;

    uart_config_t cfg = {
        .baud_rate = (int)baud,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t err = uart_driver_install(ctx->uart_num, 2048, 2048, 0, NULL, 0);
    if (err != ESP_OK) {
        ESP_LOGE(PORT_TAG, "uart_driver_install: %s", esp_err_to_name(err));
        return -1;
    }
    err = uart_param_config(ctx->uart_num, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(PORT_TAG, "uart_param_config: %s", esp_err_to_name(err));
        return -1;
    }
    err = uart_set_pin(ctx->uart_num, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        ESP_LOGE(PORT_TAG, "uart_set_pin: %s", esp_err_to_name(err));
        return -1;
    }

    ESP_LOGI(PORT_TAG, "UART%u listo (%u baud, TX=%d RX=%d)", ctx->uart_num,
             baud, tx_pin, rx_pin);
    return 0;
}

static void port_uart_deinit(sim7600_port_t *p)
{
    esp32_port_ctx_t *ctx = (esp32_port_ctx_t *)p->ctx;
    if (ctx != NULL) {
        uart_driver_delete(ctx->uart_num);
    }
}

static int port_uart_write(sim7600_port_t *p, const uint8_t *data, size_t len)
{
    esp32_port_ctx_t *ctx = (esp32_port_ctx_t *)p->ctx;
    if (ctx == NULL) {
        return -1;
    }
    int written = uart_write_bytes(ctx->uart_num, data, (int)len);
    return written < 0 ? -1 : 0;
}

static int port_uart_read(sim7600_port_t *p, uint8_t *data, size_t len,
                          uint32_t timeout_ms)
{
    esp32_port_ctx_t *ctx = (esp32_port_ctx_t *)p->ctx;
    if (ctx == NULL) {
        return -1;
    }
    /* Con timeout 0 (polling del pump): comprobar primero cuantos bytes hay
     * para evitar que uart_read_bytes haga un spin interno con el buffer
     * lleno (NMEA continuo a 10Hz) - esto colgaba el task watchdog. */
    if (timeout_ms == 0) {
        size_t available = 0;
        if (uart_get_buffered_data_len(ctx->uart_num, &available) != ESP_OK) {
            return 0;
        }
        if (available == 0) {
            return 0;
        }
        if (available < len) {
            len = available;
        }
        return uart_read_bytes(ctx->uart_num, data, (int)len,
                               pdMS_TO_TICKS(1));
    }
    int n = uart_read_bytes(ctx->uart_num, data, (int)len,
                            pdMS_TO_TICKS(timeout_ms));
    return n;
}

static void port_uart_flush(sim7600_port_t *p)
{
    esp32_port_ctx_t *ctx = (esp32_port_ctx_t *)p->ctx;
    if (ctx != NULL) {
        uart_flush_input(ctx->uart_num);
    }
}

static void port_gpio_write(sim7600_port_t *p, int pin, int level)
{
    esp32_port_ctx_t *ctx = (esp32_port_ctx_t *)p->ctx;
    if (ctx == NULL) {
        return;
    }
    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_OUTPUT);
    gpio_set_level((gpio_num_t)pin, level);
}

static int port_gpio_read(sim7600_port_t *p, int pin)
{
    return gpio_get_level((gpio_num_t)pin);
}

static uint64_t port_millis(sim7600_port_t *p)
{
    (void)p;
    return (uint64_t)(esp_timer_get_time() / 1000ULL);
}

static void port_delay_ms(sim7600_port_t *p, uint32_t ms)
{
    (void)p;
    /* Garantizar >= 1 tick: con tick de 100Hz (10ms), pdMS_TO_TICKS(5)
     * redondea a 0 y vTaskDelay(0) no cede el CPU (colgaba el WDT). */
    TickType_t ticks = pdMS_TO_TICKS(ms);
    if (ticks == 0) {
        ticks = 1;
    }
    vTaskDelay(ticks);
}

/* ----------------------------------------------------------------
 * Public constructor
 * ---------------------------------------------------------------- */

/* Create an ESP-IDF port on the given UART peripheral.
 * Default pins: TX=27, RX=26 (LilyGO T-SIM7600X). */
int sim7600_port_esp32_create(sim7600_port_t *out, uart_port_t uart_num,
                              uint32_t baud, int tx_pin, int rx_pin)
{
    if (out == NULL) {
        return -1;
    }

    esp32_port_ctx_t *ctx = calloc(1, sizeof(esp32_port_ctx_t));
    if (ctx == NULL) {
        return -1;
    }
    ctx->uart_num = uart_num;
    ctx->tx_pin = tx_pin;
    ctx->rx_pin = rx_pin;

    memset(out, 0, sizeof(*out));
    out->ctx = ctx;
    out->uart_init = port_uart_init;
    out->uart_deinit = port_uart_deinit;
    out->uart_write = port_uart_write;
    out->uart_read = port_uart_read;
    out->uart_flush = port_uart_flush;
    out->gpio_write = port_gpio_write;
    out->gpio_read = port_gpio_read;
    out->millis = port_millis;
    out->delay_ms = port_delay_ms;

    return 0;
}
