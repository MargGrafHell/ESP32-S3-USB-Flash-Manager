# Настройки Arduino IDE (N8R2)

| Параметр | Значение |
|---|---|
| Board | ESP32S3 Dev Module |
| Port | COM-порт USB–UART (например, COM10) |
| USB CDC On Boot | Disabled |
| CPU Frequency | 240MHz (WiFi) |
| Core Debug Level | None (Info/Verbose для диагностики) |
| USB DFU On Boot | Disabled |
| Erase All Flash Before Sketch Upload | Disabled |
| Events Run On | Core 1 |
| Flash Mode | QIO 80MHz (режим должен поддерживаться платой) |
| Flash Size | 8MB (64Mb) |
| JTAG Adapter | Disabled |
| Arduino Runs On | Core 1 |
| USB Firmware MSC On Boot | Disabled |
| Partition Scheme | 8M with spiffs, если доступно (3MB APP/1.5MB SPIFFS); иначе подходящая схема в пределах 8 МБ |
| PSRAM | QSPI PSRAM (R2; для скетча необязательна) |
| Upload Mode | UART0 / Hardware CDC |
| Upload Speed | 921600 (460800/115200 при сбоях) |
| USB Mode | USB-OTG (TinyUSB), если доступно |
| Zigbee Mode | Disabled |
| Monitor | 115200 бод, Newline (рекомендуется) или Both NL & CR |

Для загрузки и Serial Monitor используйте COM. Не запускайте USB Device на нативном порту одновременно с USB Host. Схема разделов внутренней Flash не влияет на объём USB-флешки. Это рекомендации, не точная выгрузка настроек испытанной платы. См. [документацию Arduino ESP32](https://docs.espressif.com/projects/arduino-esp32/en/latest/guides/tools_menu.html).

