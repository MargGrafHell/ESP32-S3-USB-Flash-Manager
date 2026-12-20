# Desktop mount state test

[Русский](README_RU.md) · [Project README](../README.md)

With Python 3 and g++ installed:

```bash
python3 tests/check_mount_state.py
```

The test extracts the actual mount/eject/request functions from the sketch and compiles them against simple fake time, USB-drive and serial objects. It tests stable state, safe-eject hold, disconnect/reconnect, manual remount, unexpected loss, unmount failure and mismatch lockout. It does **not** compile Arduino firmware, test the actual EspUsbHost API, USB timing, storage flush or electrical behavior. Real hardware tests remain necessary.
