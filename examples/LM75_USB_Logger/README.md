# LM75 USB temperature logger

[Русский](README_RU.md) · [All examples](../README.md) · [Project README](../../README.md)

An optional standalone Arduino v1.1.0 application example of the USB Flash Manager subsystem. It demonstrates real sensor data acquisition, command-controlled CSV recording, direct API and JSON, and recovery of sample numbering in the same file after restart. Validated on the test ESP32-S3 board. The LM75 sensor is not required by the main file manager; sensor-specific functionality belongs to this example.

## Target hardware and software

- YD-ESP32-23 / ESP32-S3 N8R2 (board information: [rtek1000/YD-ESP32-23](https://github.com/rtek1000/YD-ESP32-23)).
- LM75-compatible I²C temperature sensor module, address 0x48.
- A directly connected FAT32 USB flash drive and USB-C OTG adapter.
- Arduino IDE, Arduino-ESP32 3.2.0, EspUsbHost 2.7.0.
- Built-in Arduino `Wire.h` for the I²C sensor; no additional sensor library.

Use the board settings in the [main README](../../README.md) and follow the project's [USB hardware guide](../../docs/hardware.md).

## Wiring

![LM75 and USB flash drive wiring](wiring.svg)

| LM75 module | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO8 |
| SCL | GPIO9 |
| OS / INT | Not connected |

Connect with power off. If address pins A0/A1/A2 are exposed, set all three low for 0x48. The module must support 3.3 V operation. If the module has no I²C pull-up resistors, add approximately 4.7 kΩ from SDA and SCL to 3V3 separately; do not pull up these signals to 5 V. Use the same single-power-source USB arrangement as the main project.

I²C runs at 100 kHz. `LM75_ADDRESS` defaults to 0x48; use scan to check the address. `LM75_BITS = 9` is the default (0.5 °C resolution). For a verified 11-bit NXP LM75A, change it to 11 (0.125 °C resolution). Resolution is not a guarantee of absolute accuracy. See [TI LM75 datasheet](https://www.ti.com/lit/ds/symlink/lm75b.pdf) and [NXP LM75A datasheet](https://www.nxp.com/docs/en/data-sheet/LM75A.pdf).

## Getting started

1. Open [LM75_USB_Logger.ino](LM75_USB_Logger.ino) in Arduino IDE and upload through COM. Use the native USB port for the drive.
2. Open Serial Monitor at 115200 baud with Newline. Enter each command separately.
3. Enter `scan` and `temp` to verify the I²C connection and the measured temperature.
4. Insert the USB drive and wait for `USB_MOUNT_OK`.
5. Enter `start`, wait 10–15 seconds, then enter `stop`.
6. Enter `cat /temperature.csv`, `size /temperature.csv` and `status`.
7. Enter `eject` and wait for `USB_EJECTED` before switching power off.
8. Power on again, wait for `USB_MOUNT_OK`, enter `start`, wait, then enter `stop`.
9. Read the file with `cat /temperature.csv`; verify the previous rows and continuous numbering. Finally eject and check the file on a PC.

## Commands

| Command | Action |
|---|---|
| `scan` | Scan I²C addresses 0x48–0x4F |
| `temp` | Read a single temperature without saving |
| `start` | Create or validate CSV, restore last sample number and start logging |
| `stop` | Stop recording |
| `status` / `diag` | Logger and mount status / diagnostics |
| `cat /temperature.csv` | Read CSV through Serial Monitor |
| `size /temperature.csv` | Get file size |
| `eject` | Stop logging and request unmount |
| `mount` | Request remount |

All standard [file manager commands](../../docs/api.md) also remain available. Mutating file commands are rejected while recording; stop the logger first.

## CSV format and persistence

```csv
sample,uptime_ms,temperature_c
1,93290,28.000
2,94290,28.000
```

- `sample`: sequential number recovered from existing CSV at each start.
- `uptime_ms`: ESP32 uptime; resets at board restart and is not wall-clock time.
- `temperature_c`: measured temperature in degrees Celsius.

The logger writes about once per second, flushes and closes the file after each row. A new header is written only when the file is created. Existing files are checked for a valid header and complete, sequential rows before logging resumes. A sensor or write error stops the logger. An invalid CSV is not overwritten; back up and inspect it before trying again. Checking a large file at start may take time. After a reboot, USB reconnection or mount loss, logging must be restarted explicitly. Do not remove power or unplug the drive during a write; flushing does not guarantee storage durability under unexpected power loss.

## Validation and JSON

The hardware test began with a CSV containing 20 existing samples. Three new sessions appended 17, 6 and 10 samples: 20 → 37 → 43 → 53. The second session followed physical removal and remount without reboot; the last followed a board restart (uptime and mount counters reset). The final start recovered 43 and the next saved sample was 44. The final CSV was 875 bytes with one header and 53 consecutive samples, and was opened on a PC.

[CSV measurements](results/temperature.csv) · [Hardware log excerpts](results/serial_log.txt) · [Full validation report](../../docs/validation_report.md)

![Temperature measurements](results/temperature_plot.svg)

In Serial enter mode json, scan, temp, start, stop, cat /temperature.csv. SAMPLE_SAVED includes numeric sample, uptime_ms and temperature_c. A new successful start result contains value = last saved sample number. Send mode text to switch back.
