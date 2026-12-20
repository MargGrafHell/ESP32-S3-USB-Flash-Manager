# Command interface and integration

[Русский](command_interface_RU.md) · [Project README](../README.md) · [Command reference](commands.md)

ESP32-S3 USB Flash Manager v1.0.0 separates reception of text commands from their execution. Arduino Serial Monitor is a convenient test client, not a requirement for storage operations. This guide describes the existing sketch and possible extensions; it does not introduce a new library or communication protocol.

## 1. Existing implementation

In [USB_File_Manager.ino](../src/USB_File_Manager/USB_File_Manager.ino):

| Function | Responsibility |
|---|---|
| `serviceConsole()` | Receives bytes on `Serial`, assembles complete lines and calls `command()` |
| `command(String input)` | Trims the input, extracts the command and arguments, dispatches operations |
| `ready()` | Checks USB host, filesystem, eject state and fault lockout |
| `serviceMount()` | Manages mount attempts, loss, fault and reconnect |
| `sampleTask()` | Periodic CSV recording while logging is enabled |
| `requestEject()` / `requestMount()` | Request filesystem unmount or a new mount attempt |

The Arduino loop services the console, mount state and recording. USB device callbacks only update atomic event counters. Keep all filesystem access in the same Arduino loop context.

```text
Serial Monitor / PC serial client -> serviceConsole() -> command()
Internal application logic ---------------------------> command()
Other MCU / GUI / Wi-Fi adapter (extension) ----------> command()
                                                              |
                        USB filesystem, mount state, logger <-+
```

## 2. Text syntax

```text
command [argument1] [argument2 or text]
```

Command names are case-insensitive; do not assume paths are case-insensitive in every filesystem. Use absolute paths starting with /, without spaces. The existing path validator rejects '..' and backslashes for file-mutating/file-reading commands; `ls` separately requires an absolute path. For `write` and `append`, the remainder of the line is treated as text and surrounding whitespace is trimmed. No quoting or escaped path syntax is implemented.

Examples:

```text
mkdir /DATA
write /DATA/report.txt First measurement
append /DATA/report.txt Second measurement
cat /DATA/report.txt
size /DATA/report.txt
mv /DATA/report.txt /DATA/saved.txt
ls /DATA
start
stop
eject
mount
```

`write` creates or replaces a file; `append` preserves previous contents. `rm` deletes without a confirmation prompt. Back up important data; any user interface should confirm destructive actions before sending them.

## 3. Direct invocation in your own sketch

You can call the dispatcher directly from the same sketch (or a linked C++ module with a matching declaration), without sending characters over Serial and without a newline:

```cpp
// Call these after USB_MOUNT_OK, in the Arduino loop context.
void saveMeasurement() {
  command("append /DATA/notes.txt Measurement received");
}

void beginRecording() {
  command("start");
}

void endRecording() {
  command("stop");
}
```

Create /DATA first, if needed, and check the reported result before depending on a file operation. In the main sketch, the logger appends synthetic samples to /measurements.csv. In the optional [LM75 example](../examples/LM75_USB_Logger/README.md), it logs real temperature to /temperature.csv and restores sample numbering from that file. Commands `temp` and `scan` belong to the LM75 example only.

For one mount/recording cycle, run these calls on events, not on every iteration of loop():

```cpp
command("start");  // once when a start event occurs
// Continue executing the existing loop and sampleTask().
command("stop");   // once when a stop event occurs later
```

Do not replace the original loop with a blocking delay: the mount and logger tasks need to continue running.

The 255-byte line limit, framing and incomplete-line timeout belong to `serviceConsole()`, not `command()`. For programmatic input from an adapter, validate a complete command before submitting it. For example, an optional wrapper:

```cpp
bool submitCommand(const String &line) {
  if (line.length() == 0 || line.length() > 255 ||
      line.indexOf('\r') >= 0 || line.indexOf('\n') >= 0) {
    return false;
  }
  command(line);
  return true; // Submitted for dispatch; NOT filesystem success.
}
```

Call this wrapper only from the same loop context. It is an integration example, not part of the released sketch.

## 4. Alternative sources of commands

| Source | Integration |
|---|---|
| PC program or serial terminal | Existing COM port at 115200 baud; send complete CR, LF or CRLF-terminated text |
| External MCU | TX/RX UART with matching 3.3 V logic and common GND; use a suitable UART, avoiding contention with the COM bridge. Adapt the receiver to the chosen serial port if it is not the existing `Serial`. |
| Physical buttons | Detect a debounced button event and call `command("start")` or `command("stop")` once |
| Touchscreen / GUI | Map user actions to the dispatcher; provide a separate way to display operation results |
| Wi-Fi, BLE, RS-485 | Additional transport adapter required. Accept only complete validated commands and queue them to the Arduino loop. Do not expose destructive commands over an unauthenticated interface. |

For a text transport, examples of the bytes sent by an external client are `start\n`, `stop\n`, and `cat /temperature.csv\n` (`\n` denotes a real LF byte, not two printable characters). The existing receiver accepts CR, LF and CRLF, rejects commands longer than 255 bytes and discards an unfinished command after 3 seconds of inactivity. A new receiver must implement equivalent framing, a bounded buffer and timeouts, using independent state for each input.

A network callback, UI task, separate FreeRTOS task or interrupt must not call USB filesystem operations concurrently. Put a bounded validated request into a queue (or set a suitable event flag), then dispatch it in loop(). Keep servicing mount state and sampling. Directory listing, mounting and reading large files can block and delay sampling or UI refresh; this is not a real-time control protocol.

## 5. Receiving results

The current signature is **void**. The dispatcher has no return value indicating success or failure. Results, file contents and diagnostics are written to `Serial`, including asynchronous mount and logger messages. For example:

```text
> ping
PONG
> status
mounted=1 recording=0 ejected=0 samples=20
> ls /
DIR   0  DATA
> size /DATA/notes.txt
42 bytes
```

These are illustrative responses, not a new binary or JSON protocol. A direct command call does not produce the console's '> ' input echo. For a PC program, handle unsolicited event messages and parse the expected response; do not assume every command returns exactly one line or 'OK'. `cat` streams raw bytes between markers; listings can span multiple lines.

For use within the sketch, the existing state variables can also be inspected from the same loop:

```cpp
bool storageAvailable = hostReady && mounted &&
                        !ejected && !mountFault &&
                        drive.mounted();
bool loggerActive = recording;
uint32_t currentSample = sampleCount;
```

The counter describes the logger's current runtime state, not an independent persistent file-size check. In the LM75 example the last sequence number is loaded at start. The `mount` command schedules a new attempt; wait for USB_MOUNT_OK before accessing files. After `eject`, inspect USB_EJECTED and the filesystem state; if an unmount error occurs, do not remove the drive.

When adding an interface that needs displayable file contents, structured success/error results or responses on another transport, refactor the output layer (e.g. pass a `Print &` sink or provide a typed result and file listing). These are proposed extensions, not implemented in v1.0.0. Do not use the example wrapper's boolean as a write-confirmation result.

## 6. Integration checklist

- Maintain the existing mount/eject logic, and run filesystem operations in one context.
- Validate length, complete framing, allowed commands and paths from every external source.
- Show a clear success/error state, confirm destructive actions, and do not restart recording automatically after reconnect unless deliberately designed and tested.
- Stop recording, eject, and wait for confirmation before removing the USB drive or switching power off.
- Test the new command source, response handling, malformed input, disconnect behavior and data retention on hardware before using it with valuable data.

The serial interface and LM75 example have been exercised on the target hardware; additional transports and GUI adapters described here are integration patterns, not independently tested implementations.
