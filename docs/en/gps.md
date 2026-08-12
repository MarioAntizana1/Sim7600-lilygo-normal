# GPS Extraction Strategies

The SIM7600 can deliver position data to the host in three ways. This driver
supports all of them; the **push mode** is the default recommendation.

## 1. Push mode (default) — NMEA on the AT port

```
AT+CGPSNMEA=31            # enable GGA+RMC+GSV+GSA+VTG
AT+CGPSNMEARATE=0         # 1Hz
AT+CGPSINFOCFG=1,31       # report NMEA every 1s on the AT port
AT+CGPS=1
```

The modem pushes complete NMEA sentences to the AT UART. The driver detects
`$`-prefixed lines and dispatches them to the NMEA callback registered with
`sim7600_set_nmea_callback()`.

| Pros | Cons |
|------|------|
| Simple, no CMUX needed | Max 1Hz (push config has 1s granularity) |
| Non-blocking streaming | Shares the UART with commands |

Use for: telemetry at 1Hz, minimal complexity.

## 2. CMUX mode — dedicated NMEA channel at 10 Hz

```
AT+CMUX=0                 # enable 4 virtual channels
# channel 0 = AT, channel 2 = NMEA data (via AT+CATR=6)
AT+CGPSNMEA=31
AT+CGPSNMEARATE=1         # 10Hz!
AT+CGPS=1
```

Register a channel callback with `sim7600_cmux_set_channel_cb(modem, 2, cb, user)`
and the driver routes UIH frames from channel 2 to your callback.

| Pros | Cons |
|------|------|
| 10 Hz output | CMUX 07.10 framing complexity |
| NMEA stream never collides with AT commands | Handshake varies by firmware |
| Full bandwidth for fast fixes | More test effort on the bench |

Use for: the MotoMami real-time telemetry goal (10 fixes/second).

## 3. Poll mode — CGNSSINFO

```
AT+CGPS=1
AT+CGNSSINFO             # one consolidated fix per call
```

`sim7600_gps_get_fix()` returns lat/lon/speed/alt/DOP/satellite counts per
constellation in a single parse. Blocking (~100-250ms per call).

| Pros | Cons |
|------|------|
| Single parse, rich data (DOP, per-constellation sats) | Blocking, poll-driven |
| No streaming needed | Rate limited by round-trip time |

Use for: diagnostics, telemetry aggregation every few seconds, fallback checks.

## AGPS / XTRA

For faster time-to-first-fix (TTFF), especially in urban environments:

```
AT+CGPSXE=1               # enable XTRA
AT+CGPSXDAUTO=1           # auto-download assist file at boot
AT+CGPSXD                 # manual download now
```

Requires an active SIM with data connection.

## LBS fallback (no GPS signal)

When GPS is lost (tunnels, garages), query tower location:

```c
sim7600_lbs_result_t lbs;
if (sim7600_lbs_get_position(modem, &lbs, 10000) == SIM7600_OK &&
    lbs.location_code == 0) {
    printf("LBS: lat=%.6f lon=%.6f acc=%lu m\n", lbs.lat, lbs.lon,
           (unsigned long)lbs.accuracy);
}
```

Accuracy is typically 200m-2km; use it only as a fallback source.
