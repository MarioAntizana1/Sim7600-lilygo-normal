# Estrategias de extracción GPS

El SIM7600 puede entregar datos de posición al host de tres maneras. Este
driver soporta las tres; el **push mode** es la recomendación por defecto.

## 1. Push mode (por defecto) — NMEA por el puerto AT

```
AT+CGPSNMEA=31            # habilitar GGA+RMC+GSV+GSA+VTG
AT+CGPSNMEARATE=0         # 1Hz
AT+CGPSINFOCFG=1,31       # reportar NMEA cada 1s por el puerto AT
AT+CGPS=1
```

El modem empuja sentencias NMEA completas al UART AT. El driver detecta
líneas con prefijo `$` y las despacha al callback NMEA registrado con
`sim7600_set_nmea_callback()`.

| Pros | Contras |
|------|---------|
| Simple, no requiere CMUX | Máximo 1Hz (el push config tiene granularidad de 1s) |
| Streaming no bloqueante | Comparte el UART con los comandos |

Usar para: telemetría a 1Hz, complejidad mínima.

## 2. Modo CMUX — canal NMEA dedicado a 10 Hz

```
AT+CMUX=0                 # habilitar 4 canales virtuales
# canal 0 = AT, canal 2 = datos NMEA (vía AT+CATR=6)
AT+CGPSNMEA=31
AT+CGPSNMEARATE=1         # ¡10Hz!
AT+CGPS=1
```

Registrar un callback de canal con `sim7600_cmux_set_channel_cb(modem, 2, cb, user)`
y el driver enruta los frames UIH del canal 2 a tu callback.

| Pros | Contras |
|------|---------|
| Salida a 10 Hz | Complejidad del framing 07.10 |
| El stream NMEA nunca choca con los comandos AT | El handshake varía según firmware |
| Ancho de banda completo para fixes rápidos | Más esfuerzo de prueba en bench |

Usar para: el objetivo de telemetría en tiempo real de MotoMami (10 fixes/segundo).

## 3. Modo poll — CGNSSINFO

```
AT+CGPS=1
AT+CGNSSINFO             # un fix consolidado por llamada
```

`sim7600_gps_get_fix()` devuelve lat/lon/velocidad/alt/DOP/conteo de satélites
por constelación en un solo parse. Bloqueante (~100-250ms por llamada).

| Pros | Contras |
|------|---------|
| Un solo parse, datos ricos (DOP, sats por constelación) | Bloqueante, basado en poll |
| No requiere streaming | Limitado por el round-trip |

Usar para: diagnóstico, agregación de telemetría cada pocos segundos, checks de fallback.

## AGPS / XTRA

Para un tiempo hasta el primer fix (TTFF) más rápido, sobre todo en entornos urbanos:

```
AT+CGPSXE=1               # habilitar XTRA
AT+CGPSXDAUTO=1           # auto-descargar archivo de asistencia al boot
AT+CGPSXD                 # descarga manual ahora
```

Requiere SIM activa con conexión de datos.

## Fallback LBS (sin señal GPS)

Cuando se pierde el GPS (túneles, garajes), consultar la posición por torres:

```c
sim7600_lbs_result_t lbs;
if (sim7600_lbs_get_position(modem, &lbs, 10000) == SIM7600_OK &&
    lbs.location_code == 0) {
    printf("LBS: lat=%.6f lon=%.6f acc=%lu m\n", lbs.lat, lbs.lon,
           (unsigned long)lbs.accuracy);
}
```

La precisión típica es de 200m-2km; usarlo solo como fuente de respaldo.
