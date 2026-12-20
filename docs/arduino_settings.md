# Arduino IDE settings (N8R2)

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Port | COM port for the USB-UART bridge (e.g. COM10) |
| USB CDC On Boot | Disabled |
| CPU Frequency | 240MHz (WiFi) |
| Core Debug Level | None (Info/Verbose for diagnostics) |
| USB DFU On Boot | Disabled |
| Erase All Flash Before Sketch Upload | Disabled |
| Events Run On | Core 1 |
| Flash Mode | QIO 80MHz (use supported mode for your board) |
| Flash Size | 8MB (64Mb) |
| JTAG Adapter | Disabled |
| Arduino Runs On | Core 1 |
| USB Firmware MSC On Boot | Disabled |
| Partition Scheme | 8M with spiffs, if offered (3MB APP/1.5MB SPIFFS); otherwise compatible scheme fitting within 8MB |
| PSRAM | QSPI PSRAM (R2; optional for this sketch) |
| Upload Mode | UART0 / Hardware CDC |
| Upload Speed | 921600 (460800/115200 if unstable) |
| USB Mode | USB-OTG (TinyUSB), if available |
| Zigbee Mode | Disabled |
| Monitor | 115200 baud, Newline (recommended) or Both NL & CR |

Use COM, not native USB, for uploading and Serial Monitor. Do not initialize a USB device-mode stack on the native port while running USB Host. The internal flash partition scheme does not affect USB-drive capacity. These are recommended settings, not a readback of the tested board configuration. See the [Arduino ESP32 Tools menu](https://docs.espressif.com/projects/arduino-esp32/en/latest/guides/tools_menu.html).

