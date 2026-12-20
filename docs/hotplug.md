# Hot-plug without ESP reset

[Русский](hotplug_RU.md) · [README](../README.md)

Target: a single directly attached USB flash drive. The host tracks USB connect/disconnect events independently of FAT filesystem mounting.

## Procedure

1. Mount the flash drive, run `status`, `diag`, and `cat /measurements.csv`.
2. Run `stop`, then `eject`. Wait for `USB_EJECTED`. Status should report mounted=0, recording=0, ejected=1. The filesystem wrapper is checked after unmount; it does not independently certify the device's internal cache.
3. Leave the flash drive physically connected for 5–10 seconds. There should be no new mount. `diag` must show ejected=1 and fs=0.
4. Remove it. The host disconnect event should cause `USB_REMOVED ... waiting for USB drive`; ejected returns to 0. If it does not appear, use `diag` to inspect event counters.
5. Reinsert. Allow several seconds for enumeration and mount. `USB_MOUNT_OK` should show increasing mount count and uptime without a new firmware boot banner.
6. Verify `status`, `diag`, `ls /`, and `cat /measurements.csv`. The previous contents should be intact. Repeat three cycles.
7. For manual remount while still attached: eject, wait for confirmation, then send `mount`. Wait for USB_MOUNT_OK. File logging remains stopped until a new start command.

**Never remove a drive during writing.** Always stop/eject and wait for confirmation; if the console reports a mount fault, do not assume the device is safely unmounted. A fault still requires investigation/reset, and is not cleared by the mount command.

After eject, the automatic mount loop is held until a host-level disconnect callback (or explicit mount). In the supported direct single-device setup this normally corresponds to removal. A callback is not independent proof of a physical unplug: electrical loss or USB re-enumeration can also cause host events. If no disconnect event is delivered, `mount` manually releases the normal eject hold. Do not deliberately use this command while removing the drive.

The USB callbacks only increment atomic counters; no storage I/O runs in callbacks. Mount/unmount takes place in the loop. The event monitor does not alter USB power, does not power-cycle the drive and does not reset ESP32. `attach_events` and `detach_events` in diag count events during the current boot.

Confirmed on the target board: physical reconnect and manual remount in the same boot. See the [validation report](validation_report.md).

See the [JSON format and error codes](api.md).
