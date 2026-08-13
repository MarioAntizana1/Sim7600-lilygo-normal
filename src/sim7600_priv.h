/*
 * sim7600_priv.h - Private driver state shared across compilation units.
 * Do NOT include from application code.
 */

#ifndef SIM7600_PRIV_H
#define SIM7600_PRIV_H

#include "sim7600.h"
#include "sim7600_cmux.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SIM7600_LINE_MAX 512

/* CMUX frame reassembly state */
typedef struct {
    uint8_t  buf[1024];
    size_t   len;
    bool     in_frame;
    bool     escaped;
} cmux_frame_t;

struct sim7600 {
    sim7600_port_t *port;

    /* AT line buffer */
    char     line[SIM7600_LINE_MAX];
    size_t   line_len;

    /* Pending command expectation */
    const char *expect;
    bool     expect_done;
    bool     expect_any_ok;
    bool     expect_error;   /* el modem respondio ERROR/+CME ERROR */
    char    *resp_buf;
    size_t   resp_size;

    /* Callbacks */
    sim7600_urc_cb_t  urc_cb;
    void             *urc_user;
    sim7600_nmea_cb_t nmea_cb;
    void             *nmea_user;

    /* CMUX state */
    bool      cmux_enabled;
    bool      cmux_handshake_done;
    cmux_frame_t cmux_frame;
    sim7600_nmea_cb_t cmux_cbs[4];
    void            *cmux_users[4];
};

/* CMUX: alimentar el parser de lineas AT con un payload del canal 0.
 * (interno, llamado por el framer CMUX) */
void sim7600_core_line_feed(sim7600_t *modem, const uint8_t *data, size_t len);

/* CMUX: enviar payload por un canal (interno). */
int sim7600_cmux_send(sim7600_t *modem, uint8_t channel,
                      const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* SIM7600_PRIV_H */
