# Application examples

[Русский](README_RU.md) · [Project README](../README.md) · [Programmatic API](../docs/api.md)

The examples demonstrate practical integration with the USB storage management subsystem. They are optional applications, not hardware requirements for the core. The [main sketch](../src/USB_File_Manager/USB_File_Manager.ino) can manage files and record synthetic test data without any external sensor or display.

## Available examples

| Example | Purpose | Validation |
|---|---|---|
| [LM75 USB temperature logger](LM75_USB_Logger/README.md) | Real sensor measurements on a FAT32 USB drive; continue the same CSV and restore sample numbering after reconnect or reboot | Hardware-tested; 53 consecutive samples in one CSV read on a PC |

Each example has its own setup, hardware requirements and source sketch. See the [full hardware validation report](../docs/validation_report.md) and [repeatable test plan](../tests/README.md).

## Extending the project

The typed C++ API and `executeCommand()` let application code control storage and logging; data and event output can be routed through Arduino `Print`. Consult the [integration skeleton](../docs/api.md#7-integrate-with-a-custom-ui). The filesystem and command interfaces are separate from the application UI.

In v1.1.0 the two supplied logging variants select their sample source and CSV schema at compile time. Supporting a different sensor in the automatic logger requires an implementation change; a generic source-provider API and ready-to-run touchscreen/web interfaces are possible future extensions, not existing examples.
