/*
 * sim7600_cmux.h - GSM 07.10 multiplexer over UART (SIM7600).
 *
 * After AT+CMUX=0 the modem exposes 4 virtual channels (DLCI 0-3):
 *   channel 0: AT command port (default)
 *   channel 1-3: data ports (NMEA, PPP, etc.)
 * Routing of URCs/NMEA to a channel is done with AT+CATR (see docs).
 *
 * Frame format (basic option):
 *   flag 0xF9 | address | control | length | info | FCS | flag 0xF9
 *   - escape byte 0xFD: next byte ^ 0x20
 *   - FCS = 0xFF - (sum of all bytes in frame, excluding flags)
 */

#ifndef SIM7600_CMUX_H
#define SIM7600_CMUX_H

#include "sim7600_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sim7600 sim7600_t;

/* Feed one received byte to the CMUX framer (called by sim7600_at_pump). */
void sim7600_cmux_rx_byte(sim7600_t *modem, uint8_t byte);

/* Register NMEA callback for a CMUX channel (1-3). */
int sim7600_cmux_set_channel_cb(sim7600_t *modem, uint8_t channel,
                                void (*cb)(sim7600_t *, const char *, void *),
                                void *user);

/* Build a 07.10 basic-mode frame for a channel (used for handshake). */
size_t sim7600_cmux_build_frame(uint8_t channel, uint8_t control,
                                const uint8_t *info, size_t info_len,
                                uint8_t *out, size_t out_size);

#ifdef __cplusplus
}
#endif

#endif /* SIM7600_CMUX_H */
