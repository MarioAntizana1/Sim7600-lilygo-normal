# Mapa de pines T-SIM7600X

Fuente: LilyGO T-SIM7600X (ESP32) — configuración `LILYGO_SIM7600X` de
[Xinyuan-LilyGO/LilyGo-Modem-Series](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series).

## Asignación de GPIO

| GPIO | Función | Dirección | Notas |
|------|---------|-----------|-------|
| 4  | `PWRKEY` | Salida | Pulso de arranque 500ms HIGH; apagado con pulso 3000ms |
| 25 | `FLIGHT` | Salida | **Debe estar HIGH** para conectarse a la red celular |
| 26 | `MODEM_RX` | Entrada | RX UART del modem (UART1 RX del ESP32) |
| 27 | `MODEM_TX` | Salida | TX UART del modem (UART1 TX del ESP32) |
| 32 | `DTR` | Salida | LOW = despierto, HIGH = modem en sleep |
| 33 | `RI` | Entrada | Indicador de ring; LOW en llamada/SMS; fuente de wakeup ext0 |
| 34 | `STATUS` | Entrada | Indicador de estado del modem (solo entrada) |
| 12 | `LED` | Salida | LED onboard azul, HIGH = ON |
| 35 | `BAT_ADC` | Entrada | Voltaje de batería, divisor 2:1 → multiplicar por 2 |
| 36 | `SOLAR_ADC` | Entrada | Voltaje solar, divisor 2:1 → multiplicar por 2 |
| 2  | `SD_MISO` | — | SPI SD (¡conflicto al flashear! quitar la SD) |
| 13 | `SD_CS` | — | SPI SD |
| 14 | `SD_SCK` | — | SPI SD |
| 15 | `SD_MOSI` | — | SPI SD |
| 21 | `SDA` | — | **Libre** (I2C) |
| 22 | `SCL` | — | **Libre** (I2C) |

## GPIO del modem (vía AT, no son pines físicos)

| GPIO virtual | Comando | Notas |
|--------------|---------|-------|
| 127 | `MODEM_GPS_ENABLE` | Riel AUXVDD para antena GPS activa (se activa por AT) |

## Interruptores DIP

| Switch | ON | OFF |
|--------|----|-----|
| P1 (GPIO27) | RX/TX del modem conectados al ESP | modem como USB modem |
| P2 (GPIO26) | igual que P1 | igual que P1 |
| P3 | no conectado | no conectado |
| P4 (PWRKEY) | modem arranca solo al alimentar | el ESP controla el power vía PWRKEY |

Para operación normal con el ESP32 controlando el modem: **P1/P2 ON, P4 OFF**.

## Alimentación

- Pin VBUS = 5V solo cuando el USB-C está conectado.
- Pin VBAT = voltaje de batería; gestión de carga onboard.
- La placa se resetea al cambiar USB ↔ batería (no hay camino de poder continuo).
- La entrada USB-C debe entregar ≥2A pico.

## Notas de cableado / advertencias

1. **No** conectar cables a las posiciones de GPIO4, GPIO25, GPIO32, GPIO33 del header.
2. La antena GPS debe ser **activa**, alimentada a 3.3V (p.ej. MK-76, 2.5-5.5V).
3. Antena LTE: conectar a **MAIN** IPEX (1ª gen); AUX opcional.
