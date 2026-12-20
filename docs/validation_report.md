# Hardware validation report — v1.0.0

[Русский](validation_report_RU.md) · [README](../README.md)

Results are based on serial logs supplied by the hardware tester. The release preserves the tested firmware logic. This report separates reported physical-board observations from the desktop state-machine test and recommended additional checks; it is not an independent hardware certification.

## Configuration

- YD-ESP32-23 / YD-ESP32-S3 N8R2 (reported: 8 MB flash, 2 MB PSRAM).
- PC to COM; a single directly attached USB Mass Storage drive through a USB-C OTG adapter; specific board USB-OTG link closed to supply VBUS.
- Arduino IDE, Arduino-ESP32 3.2.0 and EspUsbHost 2.7.0 (reported versions); Serial Monitor 115200 baud, Newline.
- FAT32 volume; exact flash-drive model, capacity and board revision were not independently verified.

## Results

| Test | Reported observation |
|---|---|
| USB enumeration | Address 1, Full-Speed, class 08/subclass 06/protocol 50 (MSC) |
| Host startup and FAT mount | Host started; mounted=1, host=1, local=1, fs=1 |
| Command reception | Newline resolved missing replies; ping returned PONG; status and diag responded |
| Directory operations | Root listing; nested mkdir, ls and empty-folder rmdir succeeded |
| File operations | Write, append, cat, size (26 bytes), rename and delete succeeded |
| CSV logging | 13 then 10 samples; 23 samples plus header, 295 bytes |
| Stability | One mount, no losses, mismatches or faults over about 24 minutes |
| Eject | mounted=0, recording=0, ejected=1; fs=0; ls and cat rejected |
| Reset and reconnect | All 23 CSV samples retained |
| Physical reconnect without reset | mounts=2, attach_events=2, detach_events=1; CSV retained |
| Manual remount while still attached | mounts=3, attach/detach unchanged; CSV retained |
| Logger after remount | recording=0; logging requires a new start command |

## Actual serial-log excerpts

### File and folder operations

```text
> ping
PONG
> status
mounted=1 recording=0 ejected=0 samples=0
> mkdir /TEST3
OK
> mkdir /TEST3/DATA
OK
> write /TEST3/DATA/test.txt Hello ESP32
OK
> append /TEST3/DATA/test.txt Second line
OK
> cat /TEST3/DATA/test.txt
--- BEGIN ---
Hello ESP32
Second line

--- END ---
> size /TEST3/DATA/test.txt
26 bytes
> ls /TEST3/DATA
FILE  26  test.txt
> mv /TEST3/DATA/test.txt /TEST3/DATA/new.txt
OK
> rm /TEST3/DATA/new.txt
OK
> rmdir /TEST3/DATA
OK
```

### Stability and eject

```text
DIAG t=21837 host=1 local=1 fs=1 attempts=2 mounts=1 losses=0 mismatches=0 fault=0 ejected=0
DIAG t=1446312 host=1 local=1 fs=1 attempts=2 mounts=1 losses=0 mismatches=0 fault=0 ejected=0
> status
mounted=0 recording=0 ejected=1 samples=10
> diag
DIAG t=1560988 host=1 local=0 fs=0 attempts=2 mounts=1 losses=0 mismatches=0 fault=0 ejected=1
> ls /
ERR: drive not mounted
> cat /measurements.csv
ERR: drive not mounted
```

### Automatic and manual remount in a single boot

```text
USB_MOUNT_OK t=18073 mounts=1 attempts=3 begin=1
DIAG t=63393 host=1 local=1 fs=1 attempts=3 mounts=1 losses=0 mismatches=0 fault=0 ejected=0 attach_events=1 detach_events=0
> stop
Logger stopped
> eject
USB_EJECTED: remove USB drive; reconnect to mount again, or type mount
USB_REMOVED t=78015; waiting for USB drive
USB_MOUNT_OK t=80536 mounts=2 attempts=4 begin=1
> diag
DIAG t=96626 host=1 local=1 fs=1 attempts=4 mounts=2 losses=0 mismatches=0 fault=0 ejected=0 attach_events=2 detach_events=1
> eject
USB_EJECTED: remove USB drive; reconnect to mount again, or type mount
> mount
USB mount requested
USB_MOUNT_OK t=167650 mounts=3 attempts=5 begin=1
> status
mounted=1 recording=0 ejected=0 samples=0
> diag
DIAG t=179326 host=1 local=1 fs=1 attempts=5 mounts=3 losses=0 mismatches=0 fault=0 ejected=0 attach_events=2 detach_events=1
```

The removal event and next mount were 2521 ms apart, including the operator’s reinsertion and USB enumeration; this is not a guaranteed reconnect latency.

### CSV content read back after manual remount

```csv
sample,time_ms,value
1,228309,1
2,229307,2
3,230311,3
4,231315,4
5,232319,5
6,233323,6
7,234327,7
8,235331,8
9,236335,9
10,237339,10
11,238343,11
12,239347,12
13,240351,13
1,1418368,1
2,1419372,2
3,1420376,3
4,1421380,4
5,1422384,5
6,1423388,6
7,1424392,7
8,1425396,8
9,1426400,9
10,1427404,10
```

The first 13 samples had a mean interval of 1003.5 ms (12.042 s between first and last); the next ten averaged 1004 ms. Counter and uptime restart on a board reset, but the file is appended to. Real-time accuracy is not guaranteed. All 23 samples were readable through ESP32 after reconnecting.

## Desktop state-machine test

[check_mount_state.py](../tests/check_mount_state.py) checks stable mount state, eject hold, disconnect/reconnect, manual remount, unexpected loss, unmount failure and mismatch lockout. See [test instructions](../tests/README.md). It uses stubs and is not an Arduino firmware build or hardware test.

## Reproducible validation on your board

1. Back up a spare FAT32 drive. Verify [wiring and power](hardware.md), and install the dependencies and Arduino IDE settings listed in the README.
2. Upload via COM. Try `ping` without a drive and with CR, LF and CRLF. An unfinished command should be discarded after 3 s; commands longer than 255 bytes should be rejected. Use non-destructive commands for these checks.
3. Insert the drive after boot; wait for `USB_MOUNT_OK`. Run diag twice, 10 seconds apart. Verify stable state and counters.
4. Follow the [file operation example](commands.md) to check directory and file functions.
5. Enter start, wait for at least 10 rows, enter stop, then check CSV with cat and size. Another start should append data.
6. Follow the [hot-plug procedure](hotplug.md): verify access lockout after eject, then repeat three reconnect cycles without board reset. Also test manual mount without removal. Verify data retention and recording=0.
7. Stop/eject, wait for confirmation, then read the files on a PC. Compare against the data read through ESP32.

## Validation scope

Independent PC readback after eject has not been reported. Physical-board tests of CR/CRLF, timeout and excessive command length, repeated cycles with other drives, prolonged logging, clock accuracy and power-loss behavior are not confirmed. The release sketch itself has not been rebuilt for the board during archive preparation. Results apply to the stated hardware setup, not every USB device. Never unplug during a write.
