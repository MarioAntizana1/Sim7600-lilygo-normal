# AT Command Coverage

Coverage of the SIM7600 AT command manual (V3.00, chapter: command) implemented
by this library. Commands marked ✅ are wrapped in the public API.

## GPS / GNSS (chapter 17)

| Command | Purpose | API |
|---------|---------|-----|
| `AT+CGPS` | Start/stop GPS session | ✅ `sim7600_gps_start/stop` |
| `AT+CGPSINFO` | Position info (poll) | (use CGNSSINFO instead) |
| `AT+CGPSCOLD` | Cold start | ✅ `sim7600_gps_cold_start` |
| `AT+CGPSHOT` | Hot start | ✅ `sim7600_gps_hot_start` |
| `AT+CGPSAUTO` | Auto-start on boot | — |
| `AT+CGPSNMEA` | NMEA sentence mask | ✅ `sim7600_gps_set_nmea_mask` |
| `AT+CGPSNMEARATE` | 1Hz / 10Hz | ✅ `sim7600_gps_set_rate` |
| `AT+CGPSINFOCFG` | Periodic NMEA push | ✅ `sim7600_gps_set_info_cfg` |
| `AT+CGPSPMD` | Positioning modes | — |
| `AT+CGNSSINFO` | Consolidated fix | ✅ `sim7600_gps_get_fix` |
| `AT+CGNSSMODE` | Multi-constellation | ✅ `sim7600_gps_set_gnss_mode` |
| `AT+CGPSXE` | XTRA on/off | ✅ `sim7600_gps_xtra_enable` |
| `AT+CGPSXD` | XTRA download | ✅ `sim7600_gps_xtra_download` |
| `AT+CGPSXDAUTO` | XTRA auto-download | ✅ `sim7600_gps_xtra_auto` |
| `AT+CGPSURL` | AGPS server URL | — |
| `AT+CGPSXTRADATA` | XTRA validity | — |

## MQTT (chapter 16)

| Command | Purpose | API |
|---------|---------|-----|
| `AT+CMQTTSTART` | Start MQTT service | ✅ `sim7600_mqtt_start` |
| `AT+CMQTTSTOP` | Stop MQTT service | ✅ `sim7600_mqtt_stop` |
| `AT+CMQTTACCQ` | Acquire client | ✅ (in connect) |
| `AT+CMQTTSSLCFG` | SSL context | — |
| `AT+CMQTTWILLTOPIC/MSG` | Will message | — |
| `AT+CMQTTCONNECT` | Connect | ✅ `sim7600_mqtt_connect` |
| `AT+CMQTTDISC` | Disconnect | ✅ `sim7600_mqtt_disconnect` |
| `AT+CMQTTTOPIC/PAYLOAD/PUB` | Publish | ✅ `sim7600_mqtt_publish` |
| `AT+CMQTTSUBTOPIC/SUB` | Subscribe | ✅ `sim7600_mqtt_subscribe` |
| `AT+CMQTTUNSUBTOPIC/UNSUB` | Unsubscribe | ✅ `sim7600_mqtt_unsubscribe` |

## Network (chapters 3-4)

| Command | Purpose | API |
|---------|---------|-----|
| `AT+CSQ` | Signal quality | ✅ `sim7600_net_signal_dbm` |
| `AT+CREG` | Registration status | ✅ `sim7600_net_reg_status` |
| `AT+COPS` | Operator name | ✅ `sim7600_net_operator` |
| `AT+CNSMOD` | System mode (LTE/WCDMA/GSM) | ✅ `sim7600_net_system_mode` |
| `AT+CPIN` | SIM PIN | — |
| `AT+CIMI` | IMSI | — |
| `AT+CCID` | SIM CCID | — |

## LBS (chapter 18)

| Command | Purpose | API |
|---------|---------|-----|
| `AT+CLBS` | Tower location | ✅ `sim7600_lbs_get_position` |
| `AT+CLBSCFG` | LBS server config | — |

## Hardware / telemetry (chapter 19)

| Command | Purpose | API |
|---------|---------|-----|
| `AT+CBC` | Battery voltage | ✅ `sim7600_telemetry_battery_mv` |
| `AT+CPMUTEMP` | Modem temperature | ✅ `sim7600_telemetry_temperature` |
| `AT+CADC` | ADC reading | — |
| `AT+CMUX` | Multiplexer | ✅ `sim7600_cmux_enable/disable` |
| `AT+CATR` | URC destination port | — |
| `AT+CSCLK` | UART sleep | — |

## TCP/IP (chapter 11)

Not yet wrapped — raw `sim7600_at_cmd()` can issue these directly, or see
`docs/en/gps.md` for the roadmap. Planned: `sim7600_tcp_open/close/send/recv`.

## SMS (chapter 9)

Not yet wrapped — use `sim7600_at_cmd()` directly:
`AT+CMGF=1` (text mode), `AT+CMGS="<number>"`, send text, Ctrl+Z (0x1A).

## Status control (chapter 3)

| Command | Purpose | API |
|---------|---------|-----|
| `AT+CFUN` | Phone functionality | — |
| `AT+CRESET` | Reset module | — |
| `AT+CPOF` | Power down | ✅ `sim7600_power_off` (GPIO) |
