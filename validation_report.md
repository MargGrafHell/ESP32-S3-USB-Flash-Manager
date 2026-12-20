# Hardware validation — v1.1.0

[Русский](validation_report_RU.md) · [README](../README.md) · [Repeatable tests](../tests/README.md)

## Scope and provenance

The maintainer supplied hardware logs and a PC screenshot during development. Both Arduino sketches were compiled, flashed and run on the target YD-ESP32-23 / ESP32-S3 N8R2 board. The project targets Arduino-ESP32 3.2.0, EspUsbHost 2.7.0, one directly connected FAT32 USB flash drive via USB-C OTG and, for the sensor example, an LM75-compatible I²C module at 0x48. These are the declared configuration settings; independent readback of compiler flags and dependency versions was not supplied.

Tests ran on the release candidate with the same logic. The release changes only the header filename (and references), version comment and startup banner, plus documentation and test evidence. The retitled sketches were not independently reflashed in this environment. Host regression tests of the released source were rerun successfully.

## File manager hardware results

| Check | Result |
|---|---|
| Text console, help, ping, status, diag | Responsive; PONG; state consistent |
| Switch JSON and back | Successful; mounted state retained |
| Nested directories, create/append, list, rename, delete, remove directories | Successful |
| exists/size/cat | 1, 26 bytes, exact hex for two CRLF-terminated lines |
| Invalid command, missing file, invalid path | INVALID_COMMAND, NOT_FOUND, INVALID_PATH |
| Logging | 14 samples, then separate 10-sample test; complete saved rows |
| BUSY guard | External write rejected; logging continued; exists=0 after stop |
| Eject | Success; subsequent filesystem commands rejected with NOT_MOUNTED |
| Manual remount | pending result followed by USB_MOUNT_OK, no reboot |
| Physical remount | USB_REMOVED then USB_MOUNT_OK, no reboot |
| Data retention | 91 synthetic samples and one header, 1201 bytes in final cat |

The first 14-sample JSON run had 13 intervals of exactly 1000 ms, as recorded in sample uptime. The subsequent 10-sample run averaged 1000.67 ms across 9 intervals. The first 23 rows of the final synthetic CSV originated in earlier tests; the rest were appended across sessions. Counter and uptime resets in this synthetic sketch are intentional after reboot.

One JSON session ended after manual remount with mounts=2, attempts=24, losses=0, mismatches=0, fault=0. In another boot, the final physical-remount diagnostic had mounts=4, attempts=17, attach_events=4, detach_events=3, losses=2, mismatches=0, fault=0. The two observed mount losses occurred before the final orderly eject/reconnect; the precise cause was not independently established. The final physical reconnect did not increment losses.

- [Synthetic CSV transcribed from final cat output](../tests/results/measurements.csv)
- [Selected actual serial log lines](../tests/results/serial_log.txt)

## LM75 hardware results

Initial CSV: 20 existing measurements (previous project tests), retained without overwrite. scan identified address 72 decimal (0x48); temp returned 28.500 °C.

| Recording session | Recovered sample | First new sample | Last sample | New rows | Mean interval |
|---|---:|---:|---:|---:|---:|
| Initial run | 20 | 21 | 37 | 17 | 1001.00 ms |
| After physical reconnect without resetting ESP32 | 37 | 38 | 43 | 6 | 1001.60 ms |
| After power-cycle / restart | 43 | 44 | 53 | 10 | 1001.33 ms |

Means calculated from CSV uptime timestamps within each session, excluding breaks. Combined 30 intervals: 1001.20 ms. All 33 new measurements returned 28.500 °C. These measurements confirm reading and recording, not calibrated sensor accuracy.

After the final restart, status initially showed samples=0 and mounts=1, time_ms=25765. start returned value=43. SAMPLE_SAVED recorded #44 at uptime_ms=30553, lower than the preceding #43 uptime_ms=93103. This confirms recovery of sequence from disk rather than relying on volatile state. The new session ended with 53 samples, no losses, mismatches or protective mount faults, and successful eject.

Final CSV contains **53 consecutive samples, one header, 875 bytes**; the serial readback covers all rows. A PC screenshot of the opened CSV confirms that the file could be read after eject and visibly includes the final sample #53 (the first rows are above the visible scroll position).

- [Temperature CSV reconstructed from full serial readback](../examples/LM75_USB_Logger/results/temperature.csv)
- [Serial log excerpts](../examples/LM75_USB_Logger/results/serial_log.txt)
- [Plot of recorded temperatures](../examples/LM75_USB_Logger/results/temperature_plot.svg)

Both CSV files are reconstructed from the supplied console rows, not original file attachments; they use the observed CRLF header and LF data lines and their reconstructed byte lengths match the reported size commands.

## Host regression tests

Run `python3 tests/run_host_tests.py` from the repository root. Actual shared project header is compiled with mock Arduino/FS/USB/Wire APIs. Tests passed for both variants; 28 and 34 emitted JSON records respectively were successfully parsed, and exact text/binary payload and state-machine assertions passed. Injected read/write errors, malformed input, mount mismatch, sensor error, and invalid CSV recovery were exercised on mocks. Direct C++ API and redirected Print output are desktop-tested; no independent touchscreen, external UART, Wi-Fi or BLE integration was hardware-tested.

## Limitations

This report validates the demonstrated hardware configuration and normal mount/unmount procedures, not every flash drive, board revision, filesystem, sensor type or power supply. Sudden power loss during writing is outside the tested scope. The two earlier observed mount losses do not establish spontaneous electrical instability or its cause. Approximate 1 Hz timing is not a real-time guarantee. The final synthetic CSV was verified via ESP32; separate PC readback is confirmed for LM75 only. The sketch cannot guarantee storage durability after a write when power is interrupted.
