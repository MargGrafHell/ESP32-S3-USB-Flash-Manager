# Programmatic interface, commands and output

[Русский](api_RU.md) · [README](../README.md)

## 1. Independent layers

```text
Serial / button / touchscreen / UART / network handler
           ↓
executeCommand(input, out, mode) OR direct typed API
           ↓
File manager + logger + USB host
           ↓
CommandResult / UsbStatus / Print data / events
```

Command results are independent of their input source or output destination. No need to simulate keystrokes or send a command to your own Serial port.

## 2. Result

```cpp
struct CommandResult {
  CommandStatus status;  // Success, Error, Pending
  ErrorCode code;
  const char *message;
  bool hasValue;
  uint64_t value;
  bool ok() const;
};
```

Success means completion at the available API level; Error carries a code and readable message. Pending means a mount request has been accepted but the filesystem is not ready yet: check usbIsMounted(), status or USB_MOUNT_OK. ok() is true only for Success. Check hasValue before interpreting value, whose meaning depends on the function. message points to a static string literal.

## 3. Direct API

| Function | Result |
|---|---|
| usbGetStatus() | UsbStatus: hostReady, localMounted, fsMounted, mounted, recording, ejected, mountFault, samples, attempts, mounts, losses, mismatches, attachEvents, detachEvents |
| usbIsMounted(), loggerIsRecording() | bool |
| loggerGetSampleCount() | uint32_t |
| loggerStart(), loggerStop() | CommandResult; new start returns last sample number in value |
| usbRequestMount(), usbEject() | CommandResult; mount may be Pending |
| usbCreateDirectory(path), usbRemoveDirectory(path) | CommandResult |
| usbRemoveFile(path), usbRenameFile(from,to) | CommandResult |
| usbFileExists(path) | value 1/0, also for directories; underlying exists() may not distinguish absence from error |
| usbFileSize(path) | value in bytes |
| usbWriteText(path,text), usbAppendText(path,text) | value = bytes written including CRLF |
| usbListDirectory(path,out,mode) | records to Print; value = entry count |
| usbReadFile(path,out,mode) | streamed data to Print; value = bytes read |

Paths and text are const char* (use .c_str() for Arduino String). Default mode is OutputMode::Text. The direct read API streams raw bytes without BEGIN/END and does not allocate the whole file. Mutations are blocked while recording. Direct functions do not automatically print their final result; requested listing/read data and separate asynchronous events can be emitted.

Codes: None, InvalidCommand, InvalidArgument, InvalidPath, NotMounted, HostNotReady, MountFault, Busy, NotFound, IoError, SensorError, InvalidCsv, Limit. JSON uses uppercase underscore names. NotFound may mean failure to open rather than definitive absence. The underlying library does not expose every directory enumeration, flush/close or remote output error; success is not a durability guarantee.

For LM75, readTemperature(float &celsius) returns a bool; temp and scan are also available as commands.

## 4. Command interface

```cpp
CommandResult r = executeCommand("mkdir /DATA", Serial, OutputMode::Text);
CommandResult s = executeCommand("status", Serial, OutputMode::Json);
```

executeCommand accepts const char* or Arduino String, one command without CR/LF, maximum 255 bytes. Command keywords are case-insensitive; path/text case is preserved. Leading/trailing command spaces are trimmed; use typed text functions when whitespace must be preserved.

| Command | Purpose |
|---|---|
| help, ping | Help, PONG |
| status, diag | State, diagnostic counters |
| ls [dir] | Directory listing; defaults to / |
| cat /file | File content; console text adds BEGIN/END |
| size /file, exists /file | Size, existence |
| mkdir /dir, rmdir /dir | Create, remove empty directory |
| rm /file, mv /old /new | Delete, move/rename |
| write /file text, append /file text | Overwrite/append line with CRLF |
| start, stop | Logger control |
| eject, mount | Unmount and request mount |
| temp, scan | LM75 only: temperature and address scan |
| mode json, mode text | Serial console format only |

For other interfaces, pass OutputMode directly to executeCommand; mode does not change global console settings through the API. JSON has no '>' echo. Serial console text retains echo. Overlong frames and incomplete frames after a 3 s timeout are rejected without execution.

## 5. JSON Lines

Each line is one independent JSON object. Illustrative examples:

```json
{"type":"result","command":"ping","status":"success","code":"NONE","message":"PONG"}
{"type":"result","command":"size","status":"success","code":"NONE","message":"","value":26}
{"type":"result","command":"mount","status":"pending","code":"NONE","message":"USB mount requested"}
{"type":"result","command":"rm","status":"error","code":"NOT_MOUNTED","message":"drive not mounted"}
```

One final result follows zero or more data records. ls emits name, size, directory; status/diag counters and 0/1 flags; temp temperature_c; scan address (decimal) and configured. cat emits up to 32 bytes per positional hex chunk:

```json
{"type":"data","command":"cat","encoding":"hex","offset":0,"data":"48656c6c6f"}
{"type":"result","command":"cat","status":"success","code":"NONE","message":"","value":5}
```

Hex preserves arbitrary bytes including CR/LF, NUL and quotes. A failed read can emit partial data before the error result; check final result and offsets. This is not an acknowledged file transfer protocol.

Event records (type=event) may appear between commands: name, time_ms, message, samples, mounts, mount_attempts. SAMPLE_SAVED additionally includes sample, uptime_ms and value (main sketch) or temperature_c (LM75). Other events: HOST_STARTED, HOST_ERROR, I2C_ERROR, USB_MOUNT_OK, USB_MOUNT_LOST, USB_MOUNT_MISMATCH, USB_REMOVED, LOGGER_ERROR. Eject returns a command result rather than a separate event. ROM boot messages and other libraries' diagnostics are outside this formatter.

## 6. Output routing

```cpp
executeCommand("ls /", Serial2, OutputMode::Json);
setEventOutput(Serial2, OutputMode::Json);
```

Configure Serial2 pins and baud rate first. Any Arduino Print implementation can be used. Command output and events can target different sinks. setEventOutput affects subsequent events; the sink must remain alive while registered. muteEvents() disables events, not command output. Serial mode changes also change event format only if the event sink is Serial.

## 7. Integrate with a custom UI

Copy USB_Flash_Manager.h beside your INO. This skeleton uses a custom loop; Serial is retained for optional diagnostics:

```cpp
#define USBFM_LM75 0  // 1 for LM75
#define USBFM_CUSTOM_SKETCH
#include "USB_Flash_Manager.h"

void setup() {
  Serial.begin(115200);
  managerBegin();
}
void onStartButton() {
  CommandResult r = loggerStart();
  // Pass r.status, r.code and r.message to the display UI.
}
void onStopButton() {
  loggerStop();
}
void loop() {
  managerService();
  // Poll buttons/touchscreen and call your handlers.
  // UsbStatus s = usbGetStatus(); render the UI from s.
  delay(5);
}
```

Bind handlers to your GUI framework. All manager API calls and managerService must run on one task, never an ISR, USB callback or network callback on a different task. For complex interfaces, use a dedicated manager-owner task and a request/response queue. Filesystem operations remain synchronous and can block the caller. Concurrent access is unsupported.

## 8. Compatibility

Existing commands retain their purpose. Extra arguments are rejected, unknown commands have a distinct error code, writes check byte counts, both sketches reject external mutations while logging, and mount reports Pending. LM75's CSV ready message is replaced by the start result carrying the last sample number in value; numbering is retained. Text diagnostics are not a stable machine protocol; use the typed API or JSON for integrations.
