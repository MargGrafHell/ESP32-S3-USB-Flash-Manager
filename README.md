# ESP32-S3 USB Flash File Manager

**Release `v1.0.0` — tested on YD-ESP32-23 / ESP32-S3 N8R2** — a serial-console USB Mass Storage file manager and 1 Hz CSV logger for ESP32-S3.

[Русский](README_RU.md) · [Commands](docs/commands.md) · [Hardware](docs/hardware.md) · [Hot-plug](docs/hotplug.md) · [Diagnostics](docs/mount_diagnostics.md) · [Troubleshooting](docs/troubleshooting.md) · [Validation and test procedure](docs/validation_report.md) · [Command interface and integration](docs/command_interface.md)

## Features

- Automatic mounting of a directly connected FAT32 USB flash drive.
- Create nested directories, list contents and remove empty directories.
- Create, overwrite, append, read, inspect size, rename, move and delete files.
- Command-controlled CSV logging at approximately 1 Hz with `start` and `stop`; existing data is appended to.
- Filesystem unmount with `eject`, automatic mounting after physical reconnection and manual `mount` without resetting ESP32.
- Mount diagnostics and protective lockout on inconsistent filesystem state.

## Hardware validation

Actual board logs confirm the file operations, serial console, CSV logging and automatic/manual remount. A 295-byte CSV containing 23 samples was retained after a board reset and both types of remount. One boot included three mounts, two attach events and one detach event, with no mount losses, mismatches or faults. In a separate session the mount remained stable for about 24 minutes.

See the [complete validation report and reproducible test procedure](docs/validation_report.md) for actual logs and test scope. The release preserves the tested logic; only documentation has been revised. Independent PC readback after eject has not been reported.

**Back up your USB drive.** `rm` deletes files and `write` truncates them. Use a spare FAT32 drive. Never disconnect during a write.

## Hardware

[YD-ESP32-23 board photographs, layout and schematics](https://github.com/rtek1000/YD-ESP32-23).

![Direct connection diagram](docs/images/connection_diagram.svg)


- YD-ESP32-23 (YD-ESP32-S3) N8R2 board with separate `COM` and native `USB` connectors.
- PC to `COM` for flashing / Serial Monitor.
- USB flash drive directly to the native `USB` OTG port via a suitable adapter.
- On the documented board circuit, the USB-OTG 0 Ω link bypasses D2 and supplies VBUS to the native USB port. See the [board-specific procedure and cautions](docs/hardware.md). Adequate, correctly wired USB host VBUS power is required. **Do not bridge an undocumented `USB-OTG` solder jumper based only on this project**: board revisions vary and power sources may backfeed. Verify the schematic and measure the circuit first.

## Software

- Arduino IDE
- Espressif **arduino-esp32 3.2.0**
- **EspUsbHost 2.7.0** by TANAKA Masayuki: https://github.com/tanakamasayuki/EspUsbHost

The [upstream compatibility report](https://github.com/tanakamasayuki/EspUsbHost/blob/main/docs/COMPATIBILITY.2.7.0.md) reports a successful build of its own storage example on core 3.2.0. This is not a build test of this project. The documented MSC filesystem wrapper is `EspUsbHostMscFS`, compatible with Arduino `fs::FS`.

### Arduino IDE settings (N8R2)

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

## Quick start

1. Back up and format a test USB flash drive as FAT32.
2. Open `src/USB_File_Manager/USB_File_Manager.ino` in Arduino IDE.
3. Select the ESP32-S3 board, install the listed core and library, and upload via `COM`.
4. Open Serial Monitor at **115200 baud**, with **Newline** line ending.
5. Insert the USB drive in the native USB OTG connector.
6. Wait for `USB_MOUNT_OK`, then try (one command per line):

```text
ping
status
diag
ls /
mkdir /TEST
write /TEST/hello.txt Hello ESP32
cat /TEST/hello.txt
append /TEST/hello.txt Another line
start
stop
cat /measurements.csv
eject
```

The expected ping response is `PONG`. A received non-empty command is echoed with `> `. Select a line ending: CR, LF or CRLF are accepted. Without a terminator, the pending command is discarded after 3 s of inactivity, without execution. If ping does not reply, see [serial troubleshooting](docs/troubleshooting.md).

Wait several seconds between `start` and `stop`. The console commands are entered individually. `eject` requests filesystem unmounting. Wait for `USB_EJECTED` before unplugging. After the host detects removal, automatic mounting is re-enabled for the next drive. Alternatively send `mount` to re-enable mounting without unplugging. A mount fault still requires investigation/reset. See [hot-plug test](docs/hotplug.md).

## Limitations

- Commands are limited to 255 bytes; paths containing spaces are not supported. Overlong commands are rejected.
- `cat` streams raw bytes and is intended for text, not binary files.
- `write` overwrites; no interactive confirmation.
- Logging targets 1 Hz with a synthetic counter, not a sensor; slow file operations or long console commands may delay samples. The counter resets on reboot.
- The sketch does not include a real-time clock; timestamps are milliseconds since boot.
- File system handling depends on the installed library and FAT32 support.
- Validation covers one board, adapter and FAT32 drive. NTFS, exFAT, multiple drives, unexpected removal during writing and other board revisions are outside the verified compatibility scope.
- TXT, CSV, LOG, JSON and other text extensions can store text; the sketch does not parse these formats. Binary files can be listed, renamed, deleted or streamed as raw bytes, but the console is not a binary transfer protocol.

## Examples

- [LM75 USB Temperature Logger](examples/LM75_USB_Logger/README.md) —
  Real temperature measurements, CSV logging and recording
  continuation after a power cycle.

## License

Original project code and documentation: MIT, see [LICENSE](LICENSE). [Russian translation](LICENSE_RU.md) is provided for reference. `EspUsbHost` is an external dependency and is not vendored here.
