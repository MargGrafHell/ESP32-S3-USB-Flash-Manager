# ESP32-S3 USB Flash Manager v1.1.0

[Русский](README_RU.md) · [API and JSON](docs/api.md) · [Arduino IDE settings](docs/arduino_settings.md) · [Hardware](docs/hardware.md) · [Examples](examples/README.md) · [Tests](tests/README.md)

**A general-purpose USB storage management and data logging subsystem for embedded applications on ESP32-S3.**

The project provides a unified interface for managing USB flash drives, files and directories, controlling data logging, monitoring storage status and processing structured command results and events. It uses Arduino and EspUsbHost with USB Host and FAT32 support.

The command-processing and file-management interfaces do not depend on a particular graphical library or command transport. The manager can be integrated into custom firmware through its direct C++ API or text commands; the Serial console is the included, hardware-tested interface. Other control interfaces, such as a touchscreen, an external controller or a web application, require their own integration code.

**Stable release v1.1.0.** Hardware-validated on YD-ESP32-23 / ESP32-S3 N8R2. The main sketch records synthetic test data; an optional real-sensor example demonstrates application integration and recovery of sample numbering. No sensor is required for basic file management. The current logger has compile-time source and CSV formats, not a configurable sensor-provider API.

## Features

- USB Host: automatic mounting of one directly attached FAT32 drive, filesystem eject and automatic/manual remount without reboot after normal removal.
- File and directory management: nested directory creation, listing, file creation, overwrite, text append, reading, size and existence checks, rename/move and deletion.
- Data logging: command-controlled CSV recording at approximately 1 Hz with `start` and `stop`; file mutations are blocked while recording.
- Unified control: `executeCommand()` for text commands, or direct typed C++ functions without parsing command strings.
- Structured results: `CommandResult`, `UsbStatus`, explicit error codes and pending mount requests.
- Flexible output: text or JSON Lines via Arduino `Print` (Serial, another UART, network client or custom adapter); separate routing of command data and events.
- Diagnostics: mount attempts, successful mounts, losses, mismatches, faults, attach/detach events and logger state.

## Architecture

![Architecture](docs/images/architecture_diagram.svg)

Dashed interface blocks indicate possible integrations, not finished frontend implementations. The C++ API, text commands, event output and JSON Lines are documented in the [programmatic interface reference](docs/api.md).

## Hardware validation

The main sketch retained 91 synthetic samples (1201 bytes) and passed file operations, error handling, logging, BUSY protection, JSON mode and physical/manual remount. A separate sensor application demonstrated append-to-existing-file logging and recovery of sample numbering after normal removal and a complete board restart; all 53 consecutive measurements (875 bytes) were retained in one CSV, which was opened on a PC. No mount mismatches or protective faults were reported in these sessions.

See the [hardware validation report](docs/validation_report.md), [application example results](examples/README.md) and [repeatable test plan](tests/README.md). Validation covers the tested configuration only.

## Installation

1. Use an ESP32-S3 with native USB and a separate COM USB-UART port. For YD-ESP32-23 see [board photos and schematics](https://github.com/rtek1000/YD-ESP32-23) and [hardware notes](docs/hardware.md). Verify your board revision and USB power circuit before modifying hardware.
2. Arduino IDE, Arduino-ESP32 **3.2.0**, [EspUsbHost **2.7.0**](https://github.com/tanakamasayuki/EspUsbHost). [Recommended N8R2 settings](docs/arduino_settings.md).
3. Extract the entire archive. Open **[src/USB_File_Manager/USB_File_Manager.ino](src/USB_File_Manager/USB_File_Manager.ino)**. Keep `USB_Flash_Manager.h` beside the INO. The main sketch needs no sensor or display. Optional application sketches have their own instructions in [Examples](examples/README.md).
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

## Application examples

Examples demonstrate how the same manager can be used in a real embedded application; their hardware is not required by the main sketch.

- [LM75 temperature logger](examples/LM75_USB_Logger/README.md): a hardware-validated example of sensor acquisition, CSV recording and continuation in the same file after reconnection or reboot.

See [all examples](examples/README.md) for scope and measured results. Additional sources of data and UI implementations can be developed on top of the manager; a generic source-provider API is not yet implemented in v1.1.0.

## Safety and limitations

- Back up data. write overwrites and rm deletes without confirmation. The supplied sketches reject external filesystem mutations while logging; use `stop` first.
- Do not unplug the drive or cut power during writes. Flush/close do not guarantee durability after sudden power loss. Stop, eject and check the response before removal.
- Call APIs on the same Arduino task. Operations are synchronous and can block a UI; large reads can delay samples. USB callbacks only update atomic counters.
- Text commands are up to 255 bytes; absolute paths up to 255 bytes without whitespace, backslashes or '..'. JSON cat sends hex chunks; this is not a full file-transfer protocol.
- The main sketch logs a synthetic counter to `/measurements.csv`; its sequence resets on reboot. Recovery of sample numbering and CSV validation are implemented in the optional sensor example, not in the default logger. Timestamps are milliseconds since boot, not calendar time. See the [example documentation](examples/README.md) for its startup scan and persistence behavior.
- JSON assumes valid UTF-8 text. Print does not guarantee delivery or remote acknowledgement.
- One directly connected FAT32 drive is the target configuration. Other filesystems, hubs and unexpected removal during writing are outside validation scope.

[MIT](LICENSE); [Russian reference translation](LICENSE_RU.md). EspUsbHost is an external dependency.
