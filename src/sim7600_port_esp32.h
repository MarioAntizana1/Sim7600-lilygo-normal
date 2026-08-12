/*
 * sim7600_port_esp32.h - ESP-IDF port factory.
 */

#ifndef SIM7600_PORT_ESP32_H
#define SIM7600_PORT_ESP32_H

#include "sim7600_port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Create an ESP-IDF UART port. uart_num: UART_NUM_1 etc.
 * Pins: TX=27, RX=26 for LilyGO T-SIM7600X (or custom).
 * Returns 0 on success. The port struct must remain valid for the
 * driver lifetime; use a static or heap instance. */
int sim7600_port_esp32_create(sim7600_port_t *out, int uart_num,
                              uint32_t baud, int tx_pin, int rx_pin);

#ifdef __cplusplus
}
#endif

#endif /* SIM7600_PORT_ESP32_H */
