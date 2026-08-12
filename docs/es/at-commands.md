# Cobertura de comandos AT

Cobertura del manual AT del SIM7600 (V3.00) implementada por esta librería.
Los comandos marcados con ✅ están envueltos en la API pública.

## GPS / GNSS (capítulo 17)

| Comando | Propósito | API |
|---------|-----------|-----|
| `AT+CGPS` | Iniciar/detener sesión GPS | ✅ `sim7600_gps_start/stop` |
| `AT+CGPSINFO` | Info de posición (poll) | (usar CGNSSINFO) |
| `AT+CGPSCOLD` | Cold start | ✅ `sim7600_gps_cold_start` |
| `AT+CGPSHOT` | Hot start | ✅ `sim7600_gps_hot_start` |
| `AT+CGPSAUTO` | Auto-start al boot | — |
| `AT+CGPSNMEA` | Máscara de sentencias NMEA | ✅ `sim7600_gps_set_nmea_mask` |
| `AT+CGPSNMEARATE` | 1Hz / 10Hz | ✅ `sim7600_gps_set_rate` |
| `AT+CGPSINFOCFG` | Push NMEA periódico | ✅ `sim7600_gps_set_info_cfg` |
| `AT+CGPSPMD` | Modos de posicionamiento | — |
| `AT+CGNSSINFO` | Fix consolidado | ✅ `sim7600_gps_get_fix` |
| `AT+CGNSSMODE` | Multi-constelación | ✅ `sim7600_gps_set_gnss_mode` |
| `AT+CGPSXE` | XTRA on/off | ✅ `sim7600_gps_xtra_enable` |
| `AT+CGPSXD` | Descarga XTRA | ✅ `sim7600_gps_xtra_download` |
| `AT+CGPSXDAUTO` | Auto-descarga XTRA | ✅ `sim7600_gps_xtra_auto` |
| `AT+CGPSURL` | URL servidor AGPS | — |
| `AT+CGPSXTRADATA` | Validez XTRA | — |

## MQTT (capítulo 16)

| Comando | Propósito | API |
|---------|-----------|-----|
| `AT+CMQTTSTART` | Iniciar servicio MQTT | ✅ `sim7600_mqtt_start` |
| `AT+CMQTTSTOP` | Detener servicio MQTT | ✅ `sim7600_mqtt_stop` |
| `AT+CMQTTACCQ` | Adquirir cliente | ✅ (en connect) |
| `AT+CMQTTSSLCFG` | Contexto SSL | — |
| `AT+CMQTTWILLTOPIC/MSG` | Mensaje will | — |
| `AT+CMQTTCONNECT` | Conectar | ✅ `sim7600_mqtt_connect` |
| `AT+CMQTTDISC` | Desconectar | ✅ `sim7600_mqtt_disconnect` |
| `AT+CMQTTTOPIC/PAYLOAD/PUB` | Publicar | ✅ `sim7600_mqtt_publish` |
| `AT+CMQTTSUBTOPIC/SUB` | Suscribir | ✅ `sim7600_mqtt_subscribe` |
| `AT+CMQTTUNSUBTOPIC/UNSUB` | Cancelar suscripción | ✅ `sim7600_mqtt_unsubscribe` |

## Red (capítulos 3-4)

| Comando | Propósito | API |
|---------|-----------|-----|
| `AT+CSQ` | Calidad de señal | ✅ `sim7600_net_signal_dbm` |
| `AT+CREG` | Estado de registro | ✅ `sim7600_net_reg_status` |
| `AT+COPS` | Nombre del operador | ✅ `sim7600_net_operator` |
| `AT+CNSMOD` | Modo de red (LTE/WCDMA/GSM) | ✅ `sim7600_net_system_mode` |
| `AT+CPIN` | PIN de SIM | — |
| `AT+CIMI` | IMSI | — |
| `AT+CCID` | CCID de SIM | — |

## LBS (capítulo 18)

| Comando | Propósito | API |
|---------|-----------|-----|
| `AT+CLBS` | Localización por torres | ✅ `sim7600_lbs_get_position` |
| `AT+CLBSCFG` | Config servidor LBS | — |

## Hardware / telemetría (capítulo 19)

| Comando | Propósito | API |
|---------|-----------|-----|
| `AT+CBC` | Voltaje de batería | ✅ `sim7600_telemetry_battery_mv` |
| `AT+CPMUTEMP` | Temperatura del modem | ✅ `sim7600_telemetry_temperature` |
| `AT+CADC` | Lectura ADC | — |
| `AT+CMUX` | Multiplexor | ✅ `sim7600_cmux_enable/disable` |
| `AT+CATR` | Puerto destino de URCs | — |
| `AT+CSCLK` | Sleep del UART | — |

## TCP/IP (capítulo 11)

Aún no envuelto — se puede usar `sim7600_at_cmd()` directamente, o ver
`docs/en/gps.md` para el roadmap. Planificado: `sim7600_tcp_open/close/send/recv`.

## SMS (capítulo 9)

Aún no envuelto — usar `sim7600_at_cmd()` directamente:
`AT+CMGF=1` (modo texto), `AT+CMGS="<número>"`, escribir el texto, Ctrl+Z (0x1A).

## Control de estado (capítulo 3)

| Comando | Propósito | API |
|---------|-----------|-----|
| `AT+CFUN` | Funcionalidad del teléfono | — |
| `AT+CRESET` | Reset del módulo | — |
| `AT+CPOF` | Apagado | ✅ `sim7600_power_off` (GPIO) |
