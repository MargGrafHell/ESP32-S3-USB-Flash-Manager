# Validation v1.1.0

[Русский](README_RU.md) · [README](../README.md)

## Completed desktop checks

```bash
python3 tests/run_host_tests.py
```

Requires Python 3 and g++ with C++17 for the simulated environment only. The test compiles both actual shared-header variants against simulated Arduino/FS/EspUsbHost/Wire and parses each emitted JSON line with Python. Assertions cover results and error codes, absent drive, nested directories, write/append/exact read, size/exists/list, rename/delete, invalid arguments/paths, injected read/write errors, console modes and frame timeout/length, mutation lock during logging, saved samples, mount/eject/reconnect, fault lockout, LM75 sensor error and sample recovery on retained disk, damaged CSV refusal.

These are mock tests, not an Arduino-ESP32 firmware build or hardware validation of USB, FAT32 or LM75. Separate successful hardware runs of both sketches are documented in the [validation report](../docs/validation_report.md).

## Hardware test plan

1. Use a spare FAT32 drive and back up existing data. Install the dependencies/settings in README. Compile and upload both sketches via COM.
2. Boot without a drive. ping → PONG, status → mounted=0. Attach the drive; wait for USB_MOUNT_OK and check status/diag.
3. Run the entire README quick test. Expect 26 bytes and two lines in test.txt. Ensure the write path is disposable. During logging write must report Busy (BUSY in JSON).
4. stop, cat /measurements.csv, eject. Wait for USB_EJECTED. ls / must fail. Without resetting ESP32, remove and reattach the drive; expect USB_REMOVED and USB_MOUNT_OK. Verify data. Repeat eject/mount without physical removal.
5. mode json, ping, status, diag, ls /, cat /measurements.csv, size /measurements.csv, exists /measurements.csv. Check separate JSON records, final result and hex chunks. Send unknown, rm /../test, rm /file extra; expect errors and no changes. mode text returns to text.
6. With LM75, run scan/temp, start, wait around ten samples, stop, cat /temperature.csv. In JSON, the new start result.value is the previous sample and SAMPLE_SAVED contains temperature_c. Eject, power off, reboot, wait for mount, repeat start/stop. Confirm a single header, consecutive samples and old data preserved. uptime_ms reset is expected after reboot.
7. Stop/eject, remove the drive, open the CSV on a PC, compare it with the log. Do not test sudden power loss or removal on valuable data.

Keep build output, actual dependency versions, both console logs and CSV for reporting. Repeat tests when changing program logic, dependencies or hardware.
