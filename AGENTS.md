# Sim7600-lilygo-normal — AGENTS.md

## Stack

- C99, ESP-IDF (PlatformIO) — núcleo agnóstico al framework
- Hardware: LilyGO T-SIM7600X (ESP32-WROVER-E + SIM7600G-H R2)
- UART1: TX GPIO27 / RX GPIO26 @ 115200
- Fuente de verdad: `005073_SIM7500_SIM7600_Series_AT_Command_Manual_V3.00.pdf`
  (guardado en el repo hermano Motomami-GPS)

## Estructura

- `src/sim7600.h` — API pública (documentada)
- `src/sim7600_types.h` — tipos compartidos + pin map
- `src/sim7600_priv.h` — estado privado (NO incluir en apps)
- `src/sim7600.c` — núcleo: transporte AT, pump, despacho URC/NMEA
- `src/sim7600_power.c` — secuencia PWRKEY/FLIGHT/DTR
- `src/sim7600_cmux.c/.h` — multiplexor GSM 07.10
- `src/sim7600_gps.c` — GPS/GNSS (CGPS, NMEA, CGNSSINFO, XTRA)
- `src/sim7600_lbs.c` — fallback por torres (AT+CLBS)
- `src/sim7600_net.c` — señal, registro, operador, modo de red
- `src/sim7600_telemetry.c` — batería, temperatura
- `src/sim7600_mqtt.c` — MQTT nativo del modem (AT+CMQTT*)
- `src/nmea/nmea_parser.c/.h` — parser GGA/RMC/GSV/GSA/VTG
- `src/port/` + `src/sim7600_port_esp32.*` — capa de plataforma
- `examples/basic_gps/` — ejemplo completo ejecutable
- `docs/{en,es}/` — documentación bilingüe

## Reglas

1. No romper la API pública de `sim7600.h` sin actualizar docs.
2. Cambios en pinout → actualizar `docs/{en,es}/pins.md`.
3. Nuevos comandos AT envueltos → actualizar `docs/{en,es}/at-commands.md`.
4. El núcleo no debe depender de ESP-IDF; solo `port/`.
5. Errores: devolver `sim7600_err_t`; no imprimir en el núcleo (usar callbacks/log del port si aplica).
6. Comentarios en español en el código (patrón de MotoMami); docs bilingües.

## Comandos

```bash
# Build del ejemplo
python -m platformio run -d examples/basic_gps
python -m platformio run -d examples/basic_gps -t upload   # quitar SD primero
python -m platformio run -d examples/basic_gps -t monitor
```

## Referencias

- Datasheet AT: `Motomami-esp32/Motomami-GPS/005073_SIM7500_SIM7600_Series_AT_Command_Manual_V3.00.pdf`
- Pinout oficial: https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/docs/en/esp32/sim7600-esp32/README.MD
- Consumidor principal: https://github.com/MarioAntizana1/Motomami-gps
