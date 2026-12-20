# ESP32-S3 USB Flash Manager v1.1.0

[Русский](README_RU.md) · [API and JSON](docs/api.md) · [Arduino IDE settings](docs/arduino_settings.md) · [Hardware](docs/hardware.md) · [LM75](examples/LM75_USB_Logger/README.md) · [Tests](tests/README.md)

**Stable release.** Hardware-validated on YD-ESP32-23 / ESP32-S3 N8R2. The release preserves the logic exercised during testing (only the version label and header filename changed). Retains the text console and adds structured command results, a direct C++ API, JSON Lines and output routing. Both sketches were compiled, uploaded and operated on the test board.

## Features

- Automatic mounting of one directly attached FAT32 drive, filesystem eject and automatic/manual remount without reboot after normal removal.
- Nested directory creation, listing, creation, overwrite, text append, reading, file size, existence checks, rename/move and deletion.
- Command-controlled logging at approximately 1 Hz: the main sketch records a synthetic counter in /measurements.csv; the LM75 example records temperature in /temperature.csv and recovers the sequence on restart.
- Text commands from any application via executeCommand or direct typed functions without parsing text.
- Output through Print (Serial, another UART, network client or custom adapter), separate event sink, JSON Lines for machine processing.
- Structured mount and logger status and error codes.

## Architecture

![Architecture](docs/images/architecture_diagram.svg)

## Hardware validation

The main sketch retained 91 synthetic samples (1201 bytes) and passed file operations, error handling, logging, BUSY protection, JSON mode and physical/manual remount. The LM75 sketch recovered pre-existing data, appended 33 real samples across three recording sessions, continued after removal and a complete board restart, and retained all 53 samples in one CSV (875 bytes). The final file was opened on a PC. No mount mismatches or protective faults were reported in these sessions.

See the [hardware validation report](docs/validation_report.md), [recorded temperature data](examples/LM75_USB_Logger/results/temperature.csv) and [repeatable test plan](tests/README.md). Validation covers the tested configuration only.

## Installation

1. Use an ESP32-S3 with native USB and a separate COM USB-UART port. For YD-ESP32-23 see [board photos and schematics](https://github.com/rtek1000/YD-ESP32-23) and [hardware notes](docs/hardware.md). Verify your board revision and USB power circuit before modifying hardware.
2. Arduino IDE, Arduino-ESP32 **3.2.0**, [EspUsbHost **2.7.0**](https://github.com/tanakamasayuki/EspUsbHost). [Recommended N8R2 settings](docs/arduino_settings.md).
3. Extract the entire archive. Open **src/USB_File_Manager/USB_File_Manager.ino** or **examples/LM75_USB_Logger/LM75_USB_Logger.ino**. Keep USB_Flash_Manager.h beside the respective INO. Both are standalone sketches with identical shared headers.
4. Upload via COM. Open Serial Monitor at 115200 baud with Newline. The starting mode is text.
5. Attach a spare FAT32 USB drive via OTG to native USB and wait for USB_MOUNT_OK.

![Connection diagram](docs/images/connection_diagram.svg)

## Quick test

Enter one command per line:

```text
ping
status
diag
ls /
mkdir /TEST_NEW
mkdir /TEST_NEW/DATA
write /TEST_NEW/DATA/test.txt Hello ESP32
append /TEST_NEW/DATA/test.txt Second line
cat /TEST_NEW/DATA/test.txt
size /TEST_NEW/DATA/test.txt
exists /TEST_NEW/DATA/test.txt
mv /TEST_NEW/DATA/test.txt /TEST_NEW/DATA/new.txt
rm /TEST_NEW/DATA/new.txt
rmdir /TEST_NEW/DATA
start
```

Wait 10 seconds, then stop, cat /measurements.csv, eject. Wait for USB_EJECTED, reconnect the drive, check status. Alternatively issue mount after eject without physical removal: the request is pending until USB_MOUNT_OK.

For JSON:

```text
mode json
ping
status
ls /
cat /measurements.csv
mode text
```

Each JSON-mode record is one JSON object. Data and final command results are separate. ROM boot messages and other libraries' diagnostic output are not controlled by this manager. Reboot returns the console to text mode.

## Safety and limitations

- Back up data. write overwrites and rm deletes without confirmation. Both sketches reject external filesystem mutations while logging; use stop first.
- Do not unplug the drive or cut power during writes. Flush/close do not guarantee durability after sudden power loss. Stop, eject and check the response before removal.
- Call APIs on the same Arduino task. Operations are synchronous and can block a UI; large reads can delay samples. USB callbacks only update atomic counters.
- Text commands are up to 255 bytes; absolute paths up to 255 bytes without whitespace, backslashes or '..'. JSON cat sends hex chunks; this is not a full file-transfer protocol.
- Synthetic sequence resets on reboot; LM75 sequence is restored from CSV. Timestamps are milliseconds since boot, not calendar time. LM75 scans the existing CSV at start.
- JSON assumes valid UTF-8 text. Print does not guarantee delivery or remote acknowledgement.
- One directly connected FAT32 drive is the target configuration. Other filesystems, hubs and unexpected removal during writing are outside validation scope.

[MIT](LICENSE); [Russian reference translation](LICENSE_RU.md). EspUsbHost is an external dependency.
