# Memory — Sim7600-lilygo-normal

## Contexto

Librería thin AT para SIMCOM SIM7600 (LilyGO T-SIM7600X) creada para MotoMami-GPS.
Núcleo agnóstico al framework; solo `port/sim7600_port_esp32.c` depende de ESP-IDF.

## Decisiones (2026-08-12)

1. **Thin AT driver** en vez de TinyGSM: NMEA crudo, 10Hz, CMUX, MQTT nativo, LBS, satélites por constelación.
2. **API por módulos** (at/power/cmux/gps/lbs/net/telemetry/mqtt) con `sim7600.h` como puerta única.
3. **Estado privado** en `sim7600_priv.h` (no exponer en headers públicos).
4. **Push mode por defecto** para GPS (AT+CGPSINFOCFG); CMUX disponible para 10Hz.
5. QoS/simplicidad: comandos síncronos con timeout; streaming asíncrono vía pump.

## Cobertura actual

- ✅ Power-on sequence, AT ping
- ✅ CMUX 07.10 (basic mode, 4 DLCIs, handshake SABM/UA)
- ✅ GPS: start/stop, NMEA mask, rate 1/10Hz, CGNSSMODE, CGNSSINFO fix, XTRA
- ✅ LBS: AT+CLBS con accuracy
- ✅ Red: CSQ→dBm, CREG, COPS, CNSMOD
- ✅ Telemetría: CBC (mV), CPMUTEMP
- ✅ MQTT nativo: start/stop/connect/publish/subscribe/unsubscribe
- ⏳ Pendiente: SSL contexts (CSSLCFG), TCP sockets (CIPOPEN), SMS, HTTP, will message

## Gotchas

- `AT+CGPSNMEA` y `AT+CGNSSMODE` requieren reboot del modem.
- CMUX: algunos firmwares no hacen handshake SABM/UA; el driver no lo trata como fatal.
- FCS del frame 07.10 = 0xFF - sum(octetos), 1 byte.
- La librería compila con -Isrc, -Isrc/nmea, -Isrc/port (ver library.json build.flags).

## Pruebas

```bash
python -m platformio run -d examples/basic_gps
```
