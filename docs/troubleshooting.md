# Troubleshooting

[Русский](troubleshooting_RU.md) · [README](../README.md)

| Symptom | Action |
|---|---|
| No response to commands | Select the COM USB-UART port, 115200 baud, Newline. Close other serial terminals. Send `ping`; expect PONG, even without a drive. |
| Incomplete command discarded | Select Newline or Both NL & CR. Resend the whole command. Unfinished lines are not executed. |
| Upload fails | Connect PC to COM, check data cable and port, reduce upload speed; verify board and flash settings. |
| Sketch does not compile | Verify Arduino-ESP32 3.2.0 and EspUsbHost 2.7.0. Read the first full compiler error. |
| Drive has no power or never enumerates | Check native USB connector, OTG adapter, VBUS and board-specific jumper per [hardware](hardware.md). |
| USB device detected but no FAT mount | Use a spare FAT32 drive; confirm the upstream library's storage example works. |
| Mount messages repeat | Compare event timestamps/counters and `diag`. See [mount diagnostics](mount_diagnostics.md). |
| Drive unavailable after eject | Wait for physical disconnect event and reconnect, or use `mount` with the drive still attached. |
| fault=1 or mismatched mount state | Stop I/O, investigate and reset once safe. Do not assume cleanup succeeded; `mount` does not bypass lockout. |
| Garbled serial output or repeated boot messages | Verify baud rate, USB-UART cable and supply capacity. Check for board resets. |
| File operations fail | Check mounted state, absolute paths, parent directories, free space and write permissions. |
| Logging stops | Check filesystem availability, write errors and remaining capacity; inspect CSV with `cat` after stopping. |

To diagnose serial receive issues, compare with a second terminal at 115200, 8N1, no hardware flow control after closing Arduino Serial Monitor. Opening a terminal can reset the board.

USB enumeration confirms detection, not FAT availability. A directly attached test drive enumerated at full speed as interface 08/06/50 after board-specific VBUS preparation. See the [validation report](validation_report.md).

Always back up data. Stop logging, eject and wait for confirmation before removing the drive. Never blindly bridge power pads or connect a second power source; consult the [hardware guide](hardware.md).

Upstream library: [EspUsbHost](https://github.com/tanakamasayuki/EspUsbHost).

See the [JSON format and error codes](api.md).
