# Mount diagnostics

[Русский](mount_diagnostics_RU.md) · [README](../README.md)

## Status and events

`status` shows actual mount availability (mounted), logging state (recording), eject hold (ejected) and the synthetic counter since boot (samples), or the last sequence number recovered from CSV in the LM75 example.

| Event | Meaning |
|---|---|
| `USB_MOUNT_OK` | New successful mount; includes uptime, mount count, attempts and begin result |
| `USB_MOUNT_LOST` | Filesystem mount disappeared; logger stopped |
| `USB_MOUNT_MISMATCH` | begin result and mounted flag disagree; protective lockout until reset |
| `USB_EJECTED` | Filesystem unmounted; a normal eject holds mounting |
| `USB_REMOVED` | Host disconnect released the eject hold; wait for another drive |

`diag` prints the following fields:

| Field | Meaning |
|---|---|
| t | Uptime in milliseconds |
| host | Host initialization succeeded |
| local | Sketch mount flag |
| fs | Library filesystem mount flag |
| attempts | Number of mount attempts |
| mounts | Successful mounts |
| losses | Observed mount losses |
| mismatches | Inconsistent mount results |
| fault | Protective lockout |
| ejected | Normal eject hold |
| attach_events | Host connect callback count since boot |
| detach_events | Host disconnect callback count since boot |

Automatic attempts are separated by a two-second delay measured from the end of the last attempt. No repeated begin calls occur while mounted. A fault blocks further mounting and file I/O until reset. Manual mount does not bypass this protection.

## Stable-mount check

Send `diag`, wait 10 seconds, and send it again. A stable mounted drive should have host=1, local=1, fs=1, fault=0, ejected=0, with unchanged mounts, losses and mismatches. Attempts may exceed the mount count if a drive is absent or not ready. Counters start from zero after a board reset.

If repeated event text has identical timestamps and counts while diag counters remain unchanged, investigate serial-terminal duplication; this alone does not demonstrate repeated physical connections. Increasing loss or mount counters indicate changing observed filesystem state. Check VBUS, adapter and host logs. Host callbacks can reflect electrical loss or USB re-enumeration as well as a physical connection.

See [hardware](hardware.md), [troubleshooting](troubleshooting.md) and [validation](validation_report.md).

In JSON mode status and diag produce a data record followed by a result. USB_EJECTED is a command result; SAMPLE_SAVED and mount notifications are event records. [JSON format](api.md).
