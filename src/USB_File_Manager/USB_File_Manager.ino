#include <Arduino.h>
#include <FS.h>
#include <atomic>
#include "EspUsbHost.h"

// Experimental serial-controlled USB MSC file manager.
// Target: ESP32-S3, Arduino-ESP32 3.2.0, EspUsbHost 2.7.0.
EspUsbHost host;
EspUsbHostMscFS drive;

bool hostReady = false;
bool commandTooLong = false;
bool mounted = false;
bool mountFault = false;
bool ejected = false;
bool recording = false;
// USB callbacks run on a host task; only update atomic event counters there.
std::atomic<uint32_t> usbAttachEvents{0};
std::atomic<uint32_t> usbDetachEvents{0};
uint32_t ejectDetachBaseline = 0;
uint32_t lastRxTime = 0;
uint32_t lastMountAttempt = 0;
uint32_t mountAttempts = 0;
uint32_t mountCount = 0;
uint32_t mountLossCount = 0;
uint32_t mountMismatchCount = 0;
uint32_t lastSampleTime = 0;
uint32_t sampleCount = 0;
String lineBuffer;
const char *CSV = "/measurements.csv";

bool ready() {
  if (!hostReady || ejected || mountFault || !mounted || !drive.mounted()) {
    Serial.println("ERR: drive not mounted");
    return false;
  }
  return true;
}

bool validPath(const String &path) {
  return path.length() > 1 && path[0] == '/' &&
         path.indexOf("..") < 0 && path.indexOf('\\') < 0;
}

String shiftArg(String &s) {
  s.trim();
  int n = s.indexOf(' ');
  if (n < 0) { String v = s; s = ""; return v; }
  String v = s.substring(0, n);
  s = s.substring(n + 1);
  s.trim();
  return v;
}

void printHelp() {
  Serial.println("Commands: help, ping, status, diag, ls [dir], cat /file, size /file");
  Serial.println("  mkdir /dir, rmdir /dir, rm /file, mv /old /new");
  Serial.println("  write /file text, append /file text, start, stop, eject, mount");
  Serial.println("Serial: 115200 baud; select Newline, CR, or Both NL & CR.");
  Serial.println("WARNING: rm and write are destructive. No confirmation.");
}

void listDir(const String &path) {
  if (!ready()) return;
  File dir = drive.open(path.c_str(), FILE_READ);
  if (!dir || !dir.isDirectory()) { Serial.println("ERR: directory not found"); return; }
  File entry = dir.openNextFile();
  while (entry) {
    Serial.printf("%s  %lu  %s\n", entry.isDirectory() ? "DIR " : "FILE",
                  (unsigned long)entry.size(), entry.name());
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();
}

void readFile(const String &path) {
  if (!ready()) return;
  File f = drive.open(path.c_str(), FILE_READ);
  if (!f || f.isDirectory()) { Serial.println("ERR: cannot read file"); return; }
  Serial.println("--- BEGIN ---");
  while (f.available()) { Serial.write(f.read()); yield(); }
  Serial.println("\n--- END ---");
  f.close();
}

void writeText(const String &path, const String &text, bool append) {
  if (!ready()) return;
  File f = drive.open(path.c_str(), append ? FILE_APPEND : FILE_WRITE);
  if (!f) { Serial.println("ERR: cannot open for writing"); return; }
  size_t n = f.println(text);
  f.flush();
  f.close();
  Serial.println(n == text.length() + 2 ? "OK" : "Write attempted; verify with cat");
}

void sampleTask() {
  if (!recording) return;
  if (!mounted || !drive.mounted()) { recording = false; return; }
  if (millis() - lastSampleTime < 1000) return;
  lastSampleTime = millis();
  File f = drive.open(CSV, FILE_APPEND);
  if (!f) { Serial.println("ERR: logger open"); recording = false; return; }
  uint32_t next = sampleCount + 1;
  String s = String(next) + "," + String(millis()) + "," + String(next) + "\n";
  size_t n = f.print(s);
  f.flush();
  f.close();
  if (n != s.length()) { Serial.println("ERR: logger write"); recording = false; return; }
  sampleCount = next;
  Serial.printf("Saved sample %lu\n", (unsigned long)sampleCount);
}

// Only the Arduino loop calls these filesystem operations.
void requestEject() {
  recording = false;
  if (!hostReady) {
    Serial.println("ERR: USB host not initialized");
    return;
  }
  if (ejected && !drive.mounted()) {
    Serial.println("Already unmounted; waiting for removal or mount command");
    return;
  }
  if (!drive.mounted()) {
    Serial.println("No mounted drive");
    return;
  }

  // Snapshot before end() so a detach arriving during end() is not missed.
  ejectDetachBaseline = usbDetachEvents.load(std::memory_order_relaxed);
  ejected = true;
  drive.end();
  mounted = false;
  if (drive.mounted()) {
    mountFault = true;
    Serial.println("ERR: filesystem still mounted; do not remove; reset required");
    return;
  }
  if (mountFault) {
    Serial.println("USB_EJECTED: remove USB drive; mount fault still requires reset");
  } else {
    Serial.println("USB_EJECTED: remove USB drive; reconnect to mount again, or type mount");
  }
}

void requestMount() {
  if (!hostReady) {
    Serial.println("ERR: USB host not initialized");
    return;
  }
  if (mountFault) {
    Serial.println("ERR: mount fault; reset required");
    return;
  }
  if (drive.mounted()) {
    if (mounted) {
      Serial.println("USB already mounted");
    } else {
      mountFault = true;
      recording = false;
      Serial.println("ERR: inconsistent mount state; reset required");
    }
    return;
  }
  // Manual override of a successful eject, not of an inconsistent mount state.
  ejected = false;
  lastMountAttempt = millis() - 2000U;
  Serial.println("USB mount requested");
}

void command(String input) {
  input.trim();
  if (input.isEmpty()) return;
  String cmd = shiftArg(input);
  cmd.toLowerCase();
  if (cmd == "help") { printHelp(); return; }
  if (cmd == "ping") { Serial.println("PONG"); return; }
  if (cmd == "diag") {
    Serial.printf("DIAG t=%lu host=%d local=%d fs=%d attempts=%lu mounts=%lu losses=%lu mismatches=%lu fault=%d ejected=%d attach_events=%lu detach_events=%lu\n",
                  (unsigned long)millis(), hostReady, mounted,
                  hostReady && drive.mounted(), (unsigned long)mountAttempts,
                  (unsigned long)mountCount, (unsigned long)mountLossCount,
                  (unsigned long)mountMismatchCount, mountFault, ejected,
                  (unsigned long)usbAttachEvents.load(std::memory_order_relaxed),
                  (unsigned long)usbDetachEvents.load(std::memory_order_relaxed));
    return;
  }
  if (cmd == "status") {
    Serial.printf("mounted=%d recording=%d ejected=%d samples=%lu\n",
                  mounted && drive.mounted(), recording, ejected,
                  (unsigned long)sampleCount);
    return;
  }
  if (cmd == "stop") { recording = false; Serial.println("Logger stopped"); return; }
  if (cmd == "eject") { requestEject(); return; }
  if (cmd == "mount") { requestMount(); return; }
  if (cmd == "start") {
    if (!ready()) return;
    if (!drive.exists(CSV)) {
      File f = drive.open(CSV, FILE_WRITE);
      if (!f) { Serial.println("ERR: create CSV"); return; }
      f.println("sample,time_ms,value"); f.flush(); f.close();
    }
    lastSampleTime = millis(); recording = true;
    Serial.println("Logger started"); return;
  }
  if (cmd == "ls") {
    if (input.isEmpty()) input = "/";
    if (!input.startsWith("/")) { Serial.println("ERR: absolute path required"); return; }
    listDir(input); return;
  }
  String path = shiftArg(input);
  if (!validPath(path)) { Serial.println("ERR: absolute path required"); return; }
  if (cmd == "cat") { readFile(path); return; }
  if (cmd == "size") {
    if (!ready()) return;
    File f = drive.open(path.c_str(), FILE_READ);
    if (!f || f.isDirectory()) { Serial.println("ERR: file not found"); return; }
    Serial.printf("%lu bytes\n", (unsigned long)f.size()); f.close(); return;
  }
  if (cmd == "mkdir") { if (ready()) Serial.println(drive.mkdir(path.c_str()) ? "OK" : "ERR: mkdir"); return; }
  if (cmd == "rmdir") { if (ready()) Serial.println(drive.rmdir(path.c_str()) ? "OK" : "ERR: rmdir"); return; }
  if (cmd == "rm") { if (ready()) Serial.println(drive.remove(path.c_str()) ? "OK" : "ERR: rm"); return; }
  if (cmd == "mv") {
    String to = shiftArg(input);
    if (!validPath(to)) { Serial.println("ERR: destination path"); return; }
    if (ready()) Serial.println(drive.rename(path.c_str(), to.c_str()) ? "OK" : "ERR: mv");
    return;
  }
  if (cmd == "write" || cmd == "append") {
    writeText(path, input, cmd == "append"); return;
  }
  Serial.println("Unknown command; type help");
}

void setup() {
  Serial.begin(115200);
  delay(1200);
  Serial.println("ESP32-S3 USB Flash Manager v1.0.0");
  // Register before host.begin() so plug/unplug events are not missed.
  host.onDeviceConnected([](const EspUsbHostDeviceInfo &) {
    usbAttachEvents.fetch_add(1, std::memory_order_relaxed);
  });
  host.onDeviceDisconnected([](const EspUsbHostDeviceInfo &) {
    usbDetachEvents.fetch_add(1, std::memory_order_relaxed);
  });
  if (!host.begin()) {
    Serial.printf("USB host init failed: %s\n", host.lastErrorName());
    printHelp();
    return;
  }
  hostReady = true;
  Serial.println("USB host started");
  printHelp();
}

// CR, LF and CRLF are accepted; an empty second terminator is ignored.
// Never execute an unterminated command on timeout, especially rm/write.
void serviceConsole() {
  while (Serial.available()) {
    char c = Serial.read();
    lastRxTime = millis();

    if (c == '\r' || c == '\n') {
      if (commandTooLong) {
        Serial.println("ERR: command exceeds 255 bytes");
      } else if (lineBuffer.length() > 0) {
        Serial.print("> ");
        Serial.println(lineBuffer);
        command(lineBuffer);
      }
      lineBuffer = "";
      commandTooLong = false;
    } else if (!commandTooLong && lineBuffer.length() < 255) {
      lineBuffer += c;
    } else {
      commandTooLong = true;
    }
  }

  if ((lineBuffer.length() > 0 || commandTooLong) &&
      millis() - lastRxTime >= 3000) {
    lineBuffer = "";
    commandTooLong = false;
    Serial.println("ERR: incomplete command discarded; select Newline or Both NL & CR and resend");
  }
}

// Keep real mount/loss events visible, with sequence counters and uptime.
// A duplicate transport/display line retains the same count and timestamp.
void serviceMount() {
  if (mountFault) return;
  // Direct single-drive setup: the next USB disconnect event ends the
  // safe-eject hold. Do not mount while the ejected device stays attached.
  if (ejected) {
    if (usbDetachEvents.load(std::memory_order_relaxed) == ejectDetachBaseline) return;
    if (drive.mounted()) return;
    ejected = false;
    lastMountAttempt = millis();
    Serial.printf("USB_REMOVED t=%lu; waiting for USB drive\n", (unsigned long)millis());
    return;
  }

  if (mounted && !drive.mounted()) {
    mounted = false;
    recording = false;
    ++mountLossCount;
    lastMountAttempt = millis();
    Serial.printf("USB_MOUNT_LOST t=%lu losses=%lu mounts=%lu\n",
                  (unsigned long)millis(), (unsigned long)mountLossCount,
                  (unsigned long)mountCount);
    return;
  }

  if (mounted || millis() - lastMountAttempt < 2000) return;

  ++mountAttempts;
  bool beginOk = drive.begin(host, "/usb");
  // Measure the retry interval from completion; avoid tight retries if begin blocks.
  lastMountAttempt = millis();
  bool fsMounted = drive.mounted();

  // Do not continue file I/O or repeatedly call begin if the results disagree.
  if (beginOk != fsMounted) {
    mountFault = true;
    recording = false;
    ++mountMismatchCount;
    Serial.printf("USB_MOUNT_MISMATCH t=%lu begin=%d fs=%d mismatches=%lu; reset required\n",
                  (unsigned long)millis(), beginOk, fsMounted,
                  (unsigned long)mountMismatchCount);
    return;
  }

  if (beginOk && fsMounted) {
    mounted = true;
    ++mountCount;
    Serial.printf("USB_MOUNT_OK t=%lu mounts=%lu attempts=%lu begin=%d\n",
                  (unsigned long)millis(), (unsigned long)mountCount,
                  (unsigned long)mountAttempts, beginOk);
  }
}

void loop() {
  // Keep the console responsive even if the host failed or the drive is absent.
  serviceConsole();
  if (!hostReady) { delay(10); return; }

  serviceMount();
  sampleTask();
  delay(5);
}
