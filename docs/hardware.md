# Hardware — YD-ESP32-23 / YD-ESP32-S3

[Русский](hardware_RU.md) · [Back to README](../README.md)

Board photographs, layouts and schematics: [rtek1000/YD-ESP32-23](https://github.com/rtek1000/YD-ESP32-23). Locate the **USB-OTG** silkscreen near the native USB connector on the back. Do not confuse it with RGB or IN-OUT. Check the PCB revision and the module memory marking.

| Item | Tested or target configuration |
|---|---|
| Hardware used in enumeration test | YD-ESP32-23, ESP32-S3 N8R2 (reported by tester) |
| Module configuration | 8 MB flash, 2 MB PSRAM |
| COM | USB-to-UART; CH343P in linked board documentation |
| USB | Native full-speed USB OTG (12 Mbit/s maximum signaling rate) |
| Native data pins | GPIO19 = D−, GPIO20 = D+ |
| Media | Single USB flash drive, FAT32 for file tests |
| USB-OTG link | 0 Ω, 0603 in the supplied schematic |
| USB-C CC pins | R9/R10: 5.1 kΩ to ground in the supplied schematic |

## Direct connection

![Connection diagram](images/connection_diagram.svg)

- PC to **COM** for power, programming and serial console.
- Native **USB** to a suitable USB-C-to-USB-A female OTG adapter, then the flash drive.
- A single source of power; sufficient current for the board and the flash drive is essential.

## What the USB-OTG jumper does

![Simplified VBUS circuit](images/vbus_schematic.svg)

In the supplied schematic, the normally open USB-OTG link is a footprint for a 0 Ω 0603 resistor in parallel with D2 (marked D26). With the link open, D2 allows VBUS from the native USB connector towards the board's 5 V rail but blocks power in the reverse direction. Closing the link bypasses the diode and permits the 5 V rail to power a directly attached flash drive. The bridge does **not** configure the USB controller as a host; the firmware does that.

R9 and R10 connect CC1 and CC2 to ground through 5.1 kΩ resistors (Rd, sink advertisement). Closing the link does not replace these with host/source Rp terminations or provide USB-C power-role management. The resulting setup is not a general-purpose compliant USB-C host port.

## Board-specific preparation

1. Confirm the PCB marking, schematic revision and jumper location. Other boards may differ. Do not assume every board revision is identical.
2. Disconnect every cable and power source. Use continuity/resistance measurements to confirm that the link is open and actually bridges D2 on your board.
3. Only for a confirmed matching circuit, a competent solderer can install a 0 Ω 0603 resistor or bridge the intended USB-OTG pads. Do not modify the RGB or IN-OUT links.
4. Inspect for unintended solder bridges. With COM as the only power source, verify about 5 V on the native port VBUS using a labeled USB breakout or tester before plugging in a drive. Do not probe closely spaced live USB contacts directly.
5. Check the combined current against the ratings of the PC port, cable and board. Use a protected dedicated host power arrangement if the ratings are unknown or inadequate.

**Caution:** bypassing D2 removes reverse-current isolation on this path. Do not attach the native USB connector to a PC or a second power source with the link closed. Inrush, excess current, or a short circuit may reset the board or damage hardware. Do not assume the jumper adds any current limit.

## Sources

- [Board documentation (rtek1000/YD-ESP32-23)](https://github.com/rtek1000/YD-ESP32-23)
- [Schematic PDF linked in the board repository (V1.4)](https://github.com/rtek1000/YD-ESP32-23/blob/main/YD-ESP32-S3-SCH-V1.4.pdf)
- [Published schematic image](https://github.com/rtek1000/YD-ESP32-23/blob/main/schematic.png)
- Supplied schematic excerpt showing D2, USB-OTG and CC1/CC2 (used to draw our simplified figure; not redistributed).

The simplified diagrams were created for this project and do not replace the complete board schematic. External source materials are not covered by the project's MIT license.
