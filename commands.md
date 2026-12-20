# Commands

[Русский](commands_RU.md) · [README](../README.md)

Serial Monitor: **115200 baud**, **Newline** (CR, LF and CRLF accepted). Incomplete input is discarded after 3 s. Absolute paths start with `/`. Paths with spaces, backslashes or `..` are not supported. Command length is limited to 255 bytes.

| Command | Purpose |
|---|---|
| `help` | Show commands |
| `ping` | Check serial reception; replies PONG (no drive needed) |
| `status` | Mount and logger status |
| `diag` | Uptime, raw and local mount state, attempts, counts and losses |
| `ls /` | List root directory |
| `ls /MEASURE` | List a directory |
| `mkdir /MEASURE` | Create directory |
| `mkdir /MEASURE/2026` | Create nested directory (parent must exist) |
| `write /MEASURE/a.txt Hello` | Overwrite/create text file |
| `append /MEASURE/a.txt World` | Append a line |
| `cat /MEASURE/a.txt` | Print file content |
| `size /MEASURE/a.txt` | File size |
| `mv /MEASURE/a.txt /MEASURE/b.txt` | Rename/move |
| `rm /MEASURE/b.txt` | Delete file (no confirmation) |
| `rmdir /MEASURE` | Remove empty directory |
| `start` | Log synthetic sample each second to `/measurements.csv` |
| `stop` | Stop logging |
| `eject` | Unmount; wait for removal |
| `mount` | Request mount manually after eject; no board reset needed in normal operation |

With no path, `ls` lists the root. File operations require a mounted drive. Enter one command at a time; the text argument of `write` and `append` may contain spaces. The parent directory must exist. `size` returns bytes; `cat` streams raw bytes between BEGIN and END markers.

**Caution:** `write` overwrites and `rm` deletes without confirmation; `rmdir` is for empty directories. Stop the logger before modifying any file or directory.

## File operation example

Choose an unused test directory name. Enter each command separately.

```text
mkdir /TEST3
mkdir /TEST3/DATA
write /TEST3/DATA/test.txt Hello ESP32
append /TEST3/DATA/test.txt Second line
cat /TEST3/DATA/test.txt
size /TEST3/DATA/test.txt
ls /TEST3/DATA
mv /TEST3/DATA/test.txt /TEST3/DATA/new.txt
rm /TEST3/DATA/new.txt
rmdir /TEST3/DATA
rmdir /TEST3
```

The two text lines are `Hello ESP32` and `Second line`; their combined size is 26 bytes, including CRLF after each line.

## CSV logging

`start` creates `/measurements.csv` with a header if absent, then starts logging. `stop` stops recording. Starting again in the same boot continues the sample counter. Reset restarts the counter and uptime but does not erase the existing file. Format:

```csv
sample,time_ms,value
1,1000,1
2,2004,2
```

Example format only; actual timestamps depend on when logging starts. `sample` is the sample number, `time_ms` is ESP32 uptime in milliseconds, and `value` is a synthetic counter. To log real measurements, adapt value generation in `sampleTask()` to sensor or external MCU data. Communication with a separate MCU is not implemented. Each row opens, writes, flushes and closes the file; the approximately one-second interval is not a real-time guarantee. Logging does not restart automatically on reconnect.

Before removal: `stop`, `eject`, wait for `USB_EJECTED`. See [hot-plug](hotplug.md).

## JSON and direct API

Additional commands: `exists /file` (1/0), `mode json`, `mode text`; the LM75 example also supports `scan` and `temp`. While logging, all external mutations are rejected with BUSY. JSON cat streams hex chunks with offsets, and mount may return pending; wait for USB_MOUNT_OK. [Full API and JSON reference](api.md).
