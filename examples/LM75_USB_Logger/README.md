# LM75 USB temperature logger

[Русский](README_RU.md) · [Project README](../../README.md)

A stand-alone Arduino example based on ESP32-S3 USB Flash Manager v1.0.0. It records real temperature measurements to a FAT32 USB flash drive on command and resumes the same CSV after a power cycle without duplicating its header or resetting sample numbering. The original file-manager sketch is unchanged.

## Tested hardware and software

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

All standard [file manager commands](../../docs/commands.md) also remain available. Mutating file commands are rejected while recording; stop the logger first.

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

## Hardware validation

The following data were provided by the board tester; PC readback was additionally confirmed by the tester after the experiment.

| Verification | Observed result |
|---|---|
| I²C enumeration | 0x48; `temp` returned 29.000 °C |
| First recording | 11 samples, stopped by command |
| Clean eject and restart | Successful remount; uptime reset |
| Second recording | `CSV ready: last_sample=11; next=12`; 9 additional samples |
| CSV read through ESP32 | Single header; all 20 rows; sequential sample numbers 1–20 |
| Independent PC readback | Tester confirmed the CSV opened and contained all 20 samples |
| Sample range | 28.0–28.5 °C |
| Mean interval, first recording | 1000.20 ms (10 intervals) |
| Mean interval, second recording | 1000.75 ms (8 intervals) |

![Measured temperature over 20 samples; restart between samples 11 and 12](results/temperature_plot.svg)

- [Recorded CSV](results/temperature.csv): transcribed from the actual serial readback; line endings may differ from the original medium.
- [Serial log excerpt](results/serial_log.txt): supplied by the tester, with the relevant commands and responses.
- [Desktop regression test](check_logger.py): run with Python 3 and g++. It simulates time, sensor and storage and checks both supported resolutions, persistence and error handling; it does not replace a real firmware build or hardware test.

This result confirms the tested configuration and orderly restart, not every drive, sensor variant or unexpected power-loss scenario. No external reference thermometer or real-time clock was used.
