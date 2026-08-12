# Sim7600-lilygo-normal

Driver fino AT para la serie **SIMCOM SIM7600** (LilyGO T-SIM7600X) — GPS/GNSS, CMUX, MQTT nativo, LBS, telemetría y control total del modem. Construido para **MotoMami Ultimate** con el objetivo de quitarle a la Raspberry Pi todo el manejo del SIM7600 y delegarlo al ESP32.

> Thin AT driver for the SIMCOM SIM7600 series (LilyGO T-SIM7600X). See `README.md`.

---

## Por qué este driver

| Capacidad | TinyGSM | **Sim7600-lilygo-normal** |
|---|---|---|
| Sentencias NMEA crudas | ❌ las descarta | ✅ push mode + canal CMUX |
| Salida a 10 Hz (`AT+CGPSNMEARATE`) | ❌ | ✅ |
| Conteo de satélites por constelación | ❌ `vsat/usat` siempre 0 | ✅ |
| AGPS / XTRA | ❌ | ✅ |
| MQTT nativo por LTE (`AT+CMQTT*`) | ❌ (librería externa, sin TLS) | ✅ |
| CMUX 4 canales virtuales | ❌ | ✅ |
| Fallback LBS (torres celulares) | parcial | ✅ |
| Despacho URC / asíncrono | ❌ (los descarta) | ✅ |
| Cobertura de comandos AT | ~5% | 100% vía API pública |

---

## Hardware

- **Placa**: LilyGO T-SIM7600X (ESP32-WROVER-E + SIM7600G-H R2)
- **UART**: `Serial1` / UART1 — TX GPIO27, RX GPIO26, 115200 baud
- **Pines de energía**: PWRKEY GPIO4 (pulso 500ms para arrancar), FLIGHT GPIO25 (HIGH = online), DTR GPIO32 (LOW = despierto), RING GPIO33, STATUS GPIO34
- **ADC**: batería GPIO35 (divisor ÷2), solar GPIO36
- **SD card**: GPIO2/13/14/15 — **quitar la SD antes de flashear** (conflicto con IO2)

Tabla completa de pines en [`docs/es/pins.md`](docs/es/pins.md).

---

## Inicio rápido

```c
#include "sim7600.h"
#include "sim7600_port_esp32.h"
#include "nmea_parser.h"

sim7600_port_t port;
sim7600_t *modem;

void on_nmea(sim7600_t *m, const char *sentence, void *user) {
    static nmea_data_t data;
    if (nmea_parse(sentence, &data) == 0 && data.rmc_valid) {
        printf("lat=%.6f lon=%.6f spd=%.1f km/h\n",
               data.lat, data.lon, data.speed_kmh);
    }
}

void app_main(void) {
    sim7600_port_esp32_create(&port, UART_NUM_1, 115200, 27, 26);
    port.uart_init(&port, 115200, 27, 26);
    sim7600_init(&modem, &port);
    sim7600_set_nmea_callback(modem, on_nmea, NULL);

    sim7600_power_on(modem);                  // FLIGHT HIGH, DTR LOW, pulso PWRKEY
    sim7600_gps_set_gnss_mode(modem, 15, 1);  // GPS+GLONASS+BEIDOU+GALILEO
    sim7600_gps_set_nmea_mask(modem, 31);     // GGA+RMC+GSV+GSA+VTG
    sim7600_gps_set_info_cfg(modem, 1, 31);   // push NMEA @1Hz por el puerto AT
    sim7600_gps_start(modem);

    for (;;) { sim7600_at_pump(modem); vTaskDelay(pdMS_TO_TICKS(10)); }
}
```

Ejemplo completo ejecutable: [`examples/basic_gps/`](examples/basic_gps/).

---

## Arquitectura

```
┌─────────────────────────────────────────────────────────┐
│ Aplicación (proyecto Motomami-GPS)                      │
├─────────────────────────────────────────────────────────┤
│ sim7600.h            API pública                        │
│  ├─ sim7600_at_*     transporte AT + despacho URC       │
│  ├─ sim7600_power_*  secuencia PWRKEY/FLIGHT/DTR        │
│  ├─ sim7600_cmux_*   multiplexor GSM 07.10 (4 canales)  │
│  ├─ sim7600_gps_*    sesión, config NMEA, CGNSSINFO     │
│  ├─ sim7600_lbs_*    fallback por torres                │
│  ├─ sim7600_net_*    señal, registro, operador          │
│  ├─ sim7600_telemetry_* batería, temperatura            │
│  └─ sim7600_mqtt_*   MQTT nativo por LTE                │
│  nmea_parser         parsing GGA/RMC/GSV/GSA/VTG        │
├─────────────────────────────────────────────────────────┤
│ sim7600_port_t       I/O de plataforma (UART/GPIO/time) │
│  └─ port/sim7600_port_esp32.c  implementación ESP-IDF   │
└─────────────────────────────────────────────────────────┘
```

- **Núcleo agnóstico al framework**: todo el I/O pasa por `sim7600_port_t`.
- **Comandos síncronos + streaming asíncrono**: los comandos bloquean hasta su
  timeout, mientras NMEA/URCs se despachan desde `sim7600_at_pump()`.
- **Dos estrategias de extracción GPS**:
  - *Push mode* (por defecto): `AT+CGPSINFOCFG=1,31` — el modem empuja NMEA por el puerto AT.
  - *Modo CMUX*: canal virtual dedicado para NMEA a 10 Hz (ver `docs/`).

---

## Tópicos MQTT (MQTT nativo del modem)

El propio SIM7600 puede publicar MQTT por el enlace celular (sin WiFi):

```c
sim7600_mqtt_options_t opts = {
    .client_id = "motomami-gps",
    .host      = "mqtt.thingsboard.cloud",
    .port      = 1883,
    .keep_alive = 60,
};
sim7600_mqtt_start(modem, 20000);
sim7600_mqtt_connect(modem, &opts, 20000);
sim7600_mqtt_publish(modem, "v1/devices/me/telemetry",
                     payload, strlen(payload), 0, 0, 10000);
```

---

## Documentación

| Doc | EN | ES |
|---|---|---|
| Mapa de pines | [docs/en/pins.md](docs/en/pins.md) | [docs/es/pins.md](docs/es/pins.md) |
| Cobertura de comandos AT | [docs/en/at-commands.md](docs/en/at-commands.md) | [docs/es/at-commands.md](docs/es/at-commands.md) |
| Estrategias GPS | [docs/en/gps.md](docs/en/gps.md) | [docs/es/gps.md](docs/es/gps.md) |

---

## Compilación

```bash
# Ejemplo (desde la raíz del repo)
pio run -d examples/basic_gps
# Flashear (COM3 en Windows, /dev/ttyUSB0 en Linux)
pio run -d examples/basic_gps -t upload
# Monitor
pio run -d examples/basic_gps -t monitor
```

---

## Licencia

MIT — ver [LICENSE](LICENSE).
