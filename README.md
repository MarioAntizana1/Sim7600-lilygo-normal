# Sim7600-lilygo-normal

Thin AT driver for the **SIMCOM SIM7600 series** (LilyGO T-SIM7600X) — GPS/GNSS, CMUX, native MQTT, LBS, telemetry and full modem control. Built for **MotoMami Ultimate** to offload all SIM7600 handling from the Raspberry Pi to the ESP32.

> Driver fino AT para SIMCOM SIM7600 (LilyGO T-SIM7600X) — GPS/GNSS, CMUX, MQTT nativo, LBS y telemetría. Ver `README.es.md`.

---

## Why this driver? / ¿Por qué este driver?

| Capability | TinyGSM | **Sim7600-lilygo-normal** |
|---|---|---|
| NMEA sentences (raw) | ❌ discarded | ✅ push mode + CMUX channel |
| 10 Hz output (`AT+CGPSNMEARATE`) | ❌ | ✅ |
| Multi-constellation sat counts | ❌ `vsat/usat` always 0 | ✅ per-constellation |
| AGPS / XTRA assist | ❌ | ✅ |
| Native MQTT over LTE (`AT+CMQTT*`) | ❌ (needs external lib, no TLS) | ✅ |
| CMUX 4 virtual channels | ❌ | ✅ |
| LBS fallback (tower location) | partial | ✅ |
| URC / async dispatch | ❌ (drops) | ✅ |
| Full AT coverage | ~5% | 100% via public API |

---

## Hardware / Hardware

- **Board**: LilyGO T-SIM7600X (ESP32-WROVER-E + SIM7600G-H R2)
- **UART**: `Serial1` / UART1 — TX GPIO27, RX GPIO26, 115200 baud
- **Power pins**: PWRKEY GPIO4 (500ms pulse to boot), FLIGHT GPIO25 (HIGH = online), DTR GPIO32 (LOW = awake), RING GPIO33, STATUS GPIO34
- **ADC**: battery GPIO35 (÷2 divider), solar GPIO36
- **SD card**: GPIO2/13/14/15 — **remove SD card before flashing** (IO2 conflict)

Full pin table in [`docs/en/pins.md`](docs/en/pins.md).

---

## Quick start / Inicio rápido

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

    sim7600_power_on(modem);                  // FLIGHT HIGH, DTR LOW, PWRKEY pulse
    sim7600_gps_set_gnss_mode(modem, 15, 1);  // GPS+GLONASS+BEIDOU+GALILEO
    sim7600_gps_set_nmea_mask(modem, 31);     // GGA+RMC+GSV+GSA+VTG
    sim7600_gps_set_info_cfg(modem, 1, 31);   // push NMEA @1Hz on AT port
    sim7600_gps_start(modem);

    for (;;) { sim7600_at_pump(modem); vTaskDelay(pdMS_TO_TICKS(10)); }
}
```

Full runnable example: [`examples/basic_gps/`](examples/basic_gps/).

---

## Architecture / Arquitectura

```
┌─────────────────────────────────────────────────────────┐
│ Application (Motomami-GPS project)                      │
├─────────────────────────────────────────────────────────┤
│ sim7600.h            public API                         │
│  ├─ sim7600_at_*     AT transport + URC dispatch        │
│  ├─ sim7600_power_*  PWRKEY/FLIGHT/DTR sequence         │
│  ├─ sim7600_cmux_*   GSM 07.10 multiplexer (4 channels) │
│  ├─ sim7600_gps_*    session, NMEA config, CGNSSINFO    │
│  ├─ sim7600_lbs_*    tower-location fallback            │
│  ├─ sim7600_net_*    signal, registration, operator     │
│  ├─ sim7600_telemetry_* battery, temperature            │
│  └─ sim7600_mqtt_*   native MQTT over LTE               │
│  nmea_parser         GGA/RMC/GSV/GSA/VTG parsing        │
├─────────────────────────────────────────────────────────┤
│ sim7600_port_t       platform I/O (UART/GPIO/time)      │
│  └─ port/sim7600_port_esp32.c  ESP-IDF implementation   │
└─────────────────────────────────────────────────────────┘
```

- **Framework-agnostic core**: all hardware I/O goes through `sim7600_port_t`.
- **Synchronous commands + async streaming**: commands block up to their
  timeout, while NMEA/URCs are dispatched from `sim7600_at_pump()`.
- **Two GPS extraction strategies**:
  - *Push mode* (default): `AT+CGPSINFOCFG=1,31` — modem pushes NMEA on the AT port.
  - *CMUX mode*: dedicated virtual channel for NMEA at 10 Hz (see `docs/`).

---

## MQTT topics (native modem MQTT)

The SIM7600 itself can publish MQTT over the cellular link (no WiFi needed):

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

## Documentation / Documentación

| Doc | EN | ES |
|---|---|---|
| Pin map | [docs/en/pins.md](docs/en/pins.md) | [docs/es/pins.md](docs/es/pins.md) |
| AT command coverage | [docs/en/at-commands.md](docs/en/at-commands.md) | [docs/es/at-commands.md](docs/es/at-commands.md) |
| GPS strategies | [docs/en/gps.md](docs/en/gps.md) | [docs/es/gps.md](docs/es/gps.md) |

---

## Build / Compilación

```bash
# Example (from repo root)
pio run -d examples/basic_gps
# Flash (COM3 on Windows, /dev/ttyUSB0 on Linux)
pio run -d examples/basic_gps -t upload
# Monitor
pio run -d examples/basic_gps -t monitor
```

---

## License / Licencia

MIT — see [LICENSE](LICENSE).
