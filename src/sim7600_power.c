/*
 * sim7600_power.c - Modem power management (PWRKEY/FLIGHT/DTR).
 *
 * Sequence from LilyGO T-SIM7600X (LilyGo-Modem-Series ATdebug example):
 *   1. FLIGHT pin HIGH  -> exit airplane mode
 *   2. DTR pin LOW      -> ensure modem stays awake
 *   3. PWRKEY: LOW 100ms -> HIGH 500ms -> LOW   (boot pulse)
 *   4. Wait 15 seconds  (MODEM_START_WAIT_MS) for modem to boot
 *   5. Verify with AT ping
 *
 * Power-off: PWRKEY pulse of 3000ms.
 */

#include "sim7600.h"
#include "sim7600_priv.h"

#define SIM7600_POWER_TAG "SIM7600_POWER"

#if defined(ESP_PLATFORM)
#include "esp_log.h"
#define SIM7600_POWER_LOGI(tag, ...) ESP_LOGI(tag, __VA_ARGS__)
#else
#define SIM7600_POWER_LOGI(tag, ...) ((void)0)
#endif

int sim7600_power_on(sim7600_t *modem)
{
    if (modem == NULL) {
        return SIM7600_ERR_PARAM;
    }
    if (modem->port->gpio_write == NULL || modem->port->delay_ms == NULL) {
        return SIM7600_ERR_IO;
    }

    sim7600_port_t *p = modem->port;

    /* 1. Exit flight mode */
    p->gpio_write(p, SIM7600_GPIO_FLIGHT, 1);

    /* 2. Keep modem awake */
    p->gpio_write(p, SIM7600_GPIO_DTR, 0);

    /* 3. Power cycle limpio: si el modem ya estaba encendido (p.ej. con
     * modo CMUX residual de una sesion previa), un pulso de 500ms no lo
     * apaga. Pulsar 3s garantiza el apagado; luego el pulso de arranque
     * deja el modem en estado limpio y el switch GPS del M2 arranca solo. */
    p->gpio_write(p, SIM7600_GPIO_PWRKEY, 1);
    p->delay_ms(p, SIM7600_POWEROFF_PULSE_MS);   /* 3000ms: apaga si encendido */
    p->gpio_write(p, SIM7600_GPIO_PWRKEY, 0);
    p->delay_ms(p, 2000);                        /* esperar apagado completo */

    p->gpio_write(p, SIM7600_GPIO_PWRKEY, 1);
    p->delay_ms(p, SIM7600_PWRKEY_PULSE_MS);     /* 500ms: encender */
    p->gpio_write(p, SIM7600_GPIO_PWRKEY, 0);

    /* 4. Wait for modem boot */
    p->delay_ms(p, SIM7600_START_WAIT_MS);

    /* 5. Flush UART garbage and ping with retries: el modem puede tardar
     * mas de 15s en arrancar (medido en bench: ~18s). Reintentar da
     * margen sin penalizar el arranque normal. */
    if (p->uart_flush != NULL) {
        p->uart_flush(p);
    }

    for (int attempt = 0; attempt < 5; attempt++) {
        int rc = sim7600_at_ping(modem, 5000);
        if (rc == SIM7600_OK) {
            return SIM7600_OK;
        }
        ESP_LOGI(SIM7600_POWER_TAG, "AT ping intento %d/5 fallo; reintentando en 5s...",
                 attempt + 1);
        p->delay_ms(p, 5000);
    }

    return SIM7600_ERR_TIMEOUT;
}

int sim7600_power_off(sim7600_t *modem)
{
    if (modem == NULL) {
        return SIM7600_ERR_PARAM;
    }
    if (modem->port->gpio_write == NULL || modem->port->delay_ms == NULL) {
        return SIM7600_ERR_IO;
    }

    sim7600_port_t *p = modem->port;

    /* Graceful power off via PWRKEY long pulse */
    p->gpio_write(p, SIM7600_GPIO_PWRKEY, 1);
    p->delay_ms(p, SIM7600_POWEROFF_PULSE_MS);
    p->gpio_write(p, SIM7600_GPIO_PWRKEY, 0);
    return SIM7600_OK;
}
