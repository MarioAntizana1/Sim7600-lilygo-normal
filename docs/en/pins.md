# T-SIM7600X Pin Map

Source: LilyGO T-SIM7600X (ESP32) — `LILYGO_SIM7600X` configuration from
[Xinyuan-LilyGO/LilyGo-Modem-Series](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series).

## GPIO allocation

| GPIO | Function | Direction | Notes |
|------|----------|-----------|-------|
| 4  | `PWRKEY` | Output | Boot pulse 500ms HIGH; power-off pulse 3000ms |
| 25 | `FLIGHT` | Output | **Must be HIGH** to connect to cellular network |
| 26 | `MODEM_RX` | Input | Modem UART RX (ESP32 UART1 RX) |
| 27 | `MODEM_TX` | Output | Modem UART TX (ESP32 UART1 TX) |
| 32 | `DTR` | Output | LOW = awake, HIGH = modem sleep |
| 33 | `RI` | Input | Ring indicator; LOW on call/SMS; ext0 wakeup source |
| 34 | `STATUS` | Input | Modem status indicator (input only) |
| 12 | `LED` | Output | Onboard blue LED, HIGH = ON |
| 35 | `BAT_ADC` | Input | Battery voltage, 2:1 divider → multiply by 2 |
| 36 | `SOLAR_ADC` | Input | Solar voltage, 2:1 divider → multiply by 2 |
| 2  | `SD_MISO` | — | SD SPI (conflicts with flashing! remove SD to flash) |
| 13 | `SD_CS` | — | SD SPI |
| 14 | `SD_SCK` | — | SD SPI |
| 15 | `SD_MOSI` | — | SD SPI |
| 21 | `SDA` | — | **Free** (I2C) |
| 22 | `SCL` | — | **Free** (I2C) |

## Modem GPIO (via AT commands, not physical pins)

| Virtual GPIO | Command | Notes |
|--------------|---------|-------|
| 127 | `MODEM_GPS_ENABLE` | AUXVDD rail for active GPS antenna (enabled via AT) |

## DIP switches

| Switch | ON | OFF |
|--------|----|-----|
| P1 (GPIO27) | modem RX/TX connected to ESP | modem works as USB modem |
| P2 (GPIO26) | same as P1 | same as P1 |
| P3 | not connected | not connected |
| P4 (PWRKEY) | modem auto-power at boot | ESP controls power via PWRKEY |

For normal operation with the ESP32 driving the modem: **P1/P2 ON, P4 OFF**.

## Power

- VBUS pin = 5V only when USB-C is connected.
- VBAT pin = battery voltage; charge management on board.
- Board resets when switching USB ↔ battery (no seamless power path).
- USB-C input must supply ≥2A peak.

## Wiring notes / warnings

1. Do **not** connect wires to GPIO4, GPIO25, GPIO32, GPIO33 header positions.
2. GPS antenna must be **active**, 3.3V powered (e.g. MK-76, 2.5-5.5V).
3. LTE antenna: connect to **MAIN** IPEX (1st gen); AUX optional.
