/*
 * sim7600_port.h - Platform abstraction layer.
 *
 * The driver core is framework-agnostic: every hardware interaction
 * (UART, GPIO, time) goes through this interface. Implementations:
 *   - port/sim7600_port_esp32.c  (ESP-IDF, used by Motomami-GPS)
 *   - port/sim7600_port_stub.c   (test harness / no-op)
 */

#ifndef SIM7600_PORT_H
#define SIM7600_PORT_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sim7600_port sim7600_port_t;

struct sim7600_port {
    void *ctx;   /* implementation-private state */

    /* ---- UART ---- */
    int  (*uart_init)(sim7600_port_t *p, uint32_t baud, int tx_pin, int rx_pin);
    void (*uart_deinit)(sim7600_port_t *p);
    int  (*uart_write)(sim7600_port_t *p, const uint8_t *data, size_t len);
    /* Read up to len bytes. Returns bytes read (>0), 0 on timeout, <0 on error. */
    int  (*uart_read)(sim7600_port_t *p, uint8_t *data, size_t len, uint32_t timeout_ms);
    void (*uart_flush)(sim7600_port_t *p);

    /* ---- GPIO ---- */
    void (*gpio_write)(sim7600_port_t *p, int pin, int level);
    int  (*gpio_read)(sim7600_port_t *p, int pin);

    /* ---- Time ---- */
    uint64_t (*millis)(sim7600_port_t *p);
    void (*delay_ms)(sim7600_port_t *p, uint32_t ms);
};

#ifdef __cplusplus
}
#endif

#endif /* SIM7600_PORT_H */
