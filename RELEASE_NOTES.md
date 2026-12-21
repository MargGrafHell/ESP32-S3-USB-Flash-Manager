# ESP32-S3 USB Flash Manager v1.1.0

## What's new

- Direct C++ API and structured command results: Success, Error and Pending.
- JSON Lines output with separate result, data and event records.
- Separate command and event output routing using Arduino Print.
- File existence checks, explicit error codes and mutation protection during logging.
- Binary-safe hex chunks for file reads in JSON mode.
- Optional LM75 application example demonstrating real-sensor CSV logging with persistent sample numbering across reconnect and reboot.
- Updated English and Russian documentation, hardware report and regression tests.

## Validation

- Main manager: 91 synthetic samples retained in a 1201-byte CSV; file operations, error handling, manual and automatic remount verified on hardware.
- Sensor application example (LM75): 33 new measurements appended to 20 existing records; 53 consecutive samples in one 875-byte CSV, read on a PC after eject.
- Both source variants passed desktop regression tests.

Target: YD-ESP32-23 / ESP32-S3 N8R2, Arduino-ESP32 3.2.0, EspUsbHost 2.7.0. Normal direct FAT32 drive connection tested; other configurations and unexpected removal during writes are outside validation scope.

The release preserves the tested program logic. See [README](README.md) and [validation report](docs/validation_report.md).
