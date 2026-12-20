#include <Arduino.h>
#include <FS.h>
#include <Wire.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include "EspUsbHost.h"

// LM75 temperature logging example based on USB Flash Manager v1.0.0.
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
const char *CSV = "/temperature.csv";
const char *CSV_HEADER = "sample,uptime_ms,temperature_c";
constexpr int LM75_SDA = 8;                 // GPIO8
constexpr int LM75_SCL = 9;                 // GPIO9
constexpr uint8_t LM75_ADDRESS = 0x48;       // A2=A1=A0=0
constexpr uint8_t LM75_BITS = 9;             // 9: classic LM75; 11: NXP LM75A
static_assert(LM75_BITS == 9 || LM75_BITS == 11, "Choose 9 or 11 bits");
bool i2cReady = false;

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
  Serial.println("  temp (read LM75), scan (find LM75 address 0x48..0x4F)");
  Serial.println("Logger: /temperature.csv; stop before eject or power off.");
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

// The LM75 temperature register is a signed, left-justified two-byte value.
// Mask unused bits for the selected sensor model, including negative values.
float decodeTemperature(uint8_t msb, uint8_t lsb) {
  uint16_t bits = (uint16_t(msb) << 8) | uint16_t(lsb);
  bits &= LM75_BITS == 9 ? 0xFF80U : 0xFFE0U;
  int32_t signedValue = bits >= 0x8000U ? int32_t(bits) - 65536 : int32_t(bits);
  return float(signedValue) / 256.0f;
}

bool readTemperature(float &celsius) {
  if (!i2cReady) return false;
  Wire.beginTransmission(LM75_ADDRESS);
  Wire.write(uint8_t(0x00));  // Temperature register
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(LM75_ADDRESS, size_t(2)) != 2) return false;
  int msb = Wire.read();
  int lsb = Wire.read();
  if (msb < 0 || lsb < 0) return false;
  celsius = decodeTemperature(uint8_t(msb), uint8_t(lsb));
  return celsius >= -55.0f && celsius <= 125.0f;
}

void scanLM75() {
  if (!i2cReady) { Serial.println("ERR: I2C not initialized"); return; }
  unsigned count = 0;
  for (uint8_t address = 0x48; address <= 0x4F; ++address) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf("I2C device at 0x%02X%s\n", unsigned(address),
                    address == LM75_ADDRESS ? " (configured)" : "");
      ++count;
    }
  }
  if (!count) Serial.println("ERR: no device at 0x48..0x4F");
}

// Read exactly one bounded CSV line; accept LF or CRLF, reject incomplete
// last lines and overlong lines. Track the expected byte count for read errors.
bool readCsvLine(File &f, size_t &remaining, char *out, size_t capacity) {
  size_t n = 0;
  while (remaining > 0) {
    int c = f.read();
    if (c < 0 || c == 0) return false;
    --remaining;
    if (c == '\n') {
      if (n && out[n - 1] == '\r') --n;
      out[n] = '\0';
      return true;
    }
    if (n >= capacity - 1) return false;
    out[n++] = char(c);
  }
  return false;
}

// Strict unsigned decimal parser (avoid wraparound on damaged CSV).
bool parseU32(const char *&p, uint32_t &value) {
  if (*p < '0' || *p > '9') return false;
  value = 0;
  do {
    uint32_t digit = uint32_t(*p - '0');
    if (value > (UINT32_MAX - digit) / 10U) return false;
    value = value * 10U + digit;
    ++p;
  } while (*p >= '0' && *p <= '9');
  return true;
}

bool parseCsvRow(const char *line, uint32_t &sample) {
  const char *p = line;
  uint32_t uptime;
  if (!parseU32(p, sample) || *p != ',' || sample == 0) return false;
  ++p;
  if (!parseU32(p, uptime) || *p != ',') return false;
  ++p;
  if (*p != '-' && (*p < '0' || *p > '9')) return false;
  char *end = nullptr;
  float value = strtof(p, &end);
  return end != p && *end == '\0' && isfinite(value) &&
         value >= -55.0f && value <= 125.0f;
}

// New file: write the header once. Existing file: never open for overwrite.
// On every START, scan rows and recover the last sequence number from disk.
bool prepareCsv(uint32_t &lastSample) {
  lastSample = 0;
  if (!drive.exists(CSV)) {
    File f = drive.open(CSV, FILE_APPEND);
    if (!f || f.isDirectory()) { Serial.println("ERR: create CSV"); return false; }
    // Append mode never truncates an existing file, even if exists() failed.
    if (f.size() != 0) {
      f.close();
      Serial.println("ERR: inconsistent CSV existence; retry after checking drive");
      return false;
    }
    size_t written = f.println(CSV_HEADER);
    f.flush();
    f.close();
    if (written != strlen(CSV_HEADER) + 2) {
      Serial.println("ERR: CSV header write");
      return false;
    }
    Serial.println("CSV created: /temperature.csv");
  }

  File f = drive.open(CSV, FILE_READ);
  if (!f || f.isDirectory()) { Serial.println("ERR: cannot read CSV"); return false; }
  size_t remaining = f.size();
  char line[96];
  bool ok = readCsvLine(f, remaining, line, sizeof(line)) &&
            strcmp(line, CSV_HEADER) == 0;
  while (ok && remaining > 0) {
    uint32_t current;
    ok = readCsvLine(f, remaining, line, sizeof(line)) &&
         parseCsvRow(line, current) &&
         lastSample < UINT32_MAX && current == lastSample + 1U;
    if (ok) lastSample = current;
    yield();
  }
  f.close();
  if (!ok) {
    Serial.println("ERR: invalid/incomplete CSV; back up and inspect file; not overwritten");
    return false;
  }
  if (lastSample == UINT32_MAX) {
    Serial.println("ERR: sample counter exhausted");
    return false;
  }
  Serial.printf("CSV ready: last_sample=%lu; next=%lu\n",
                (unsigned long)lastSample, (unsigned long)(lastSample + 1U));
  return true;
}

void startLogger() {
  if (recording) { Serial.println("Logger already running"); return; }
  if (!ready()) return;
  float t;
  if (!readTemperature(t)) {
    Serial.println("ERR: LM75 read failed; use scan and temp");
    return;
  }
  uint32_t last;
  if (!prepareCsv(last)) return;
  sampleCount = last;
  lastSampleTime = millis();
  recording = true;
  Serial.println("Logger started");
}

void sampleTask() {
  if (!recording) return;
  if (!mounted || !drive.mounted() || ejected || mountFault) {
    recording = false;
    Serial.println("Logger stopped: USB unavailable");
    return;
  }
  uint32_t now = millis();
  if (now - lastSampleTime < 1000U) return;
  lastSampleTime = now;

  float t;
  if (!readTemperature(t)) {
    Serial.println("ERR: LM75 read failed; logger stopped");
    recording = false;
    return;
  }
  if (sampleCount == UINT32_MAX) {
    Serial.println("ERR: sample counter exhausted; logger stopped");
    recording = false;
    return;
  }
  const uint32_t next = sampleCount + 1U;
  char row[96];
  int length = snprintf(row, sizeof(row), "%lu,%lu,%.3f\n",
                        (unsigned long)next, (unsigned long)now, double(t));
  if (length <= 0 || size_t(length) >= sizeof(row)) {
    Serial.println("ERR: CSV format; logger stopped");
    recording = false;
    return;
  }
  File f = drive.open(CSV, FILE_APPEND);
  if (!f || f.isDirectory()) {
    Serial.println("ERR: logger open; stopped");
    recording = false;
    return;
  }
  size_t written = f.print(row);
  f.flush();
  f.close();
  if (written != size_t(length)) {
    Serial.println("ERR: logger write; stopped; inspect CSV");
    recording = false;
    return;
  }
  sampleCount = next;
  Serial.printf("Saved sample %lu: %.3f C\n", (unsigned long)sampleCount, double(t));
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
  if (cmd == "scan") { scanLM75(); return; }
  if (cmd == "temp") {
    float t;
    if (readTemperature(t)) Serial.printf("Temperature: %.3f C\n", double(t));
    else Serial.println("ERR: LM75 read failed; use scan");
    return;
  }
  if (cmd == "start") { startLogger(); return; }
  // Prevent a console mutation from invalidating the active logger file.
  if (recording && (cmd == "write" || cmd == "append" || cmd == "rm" ||
                    cmd == "mv" || cmd == "rmdir" || cmd == "mkdir")) {
    Serial.println("ERR: stop logger before modifying files");
    return;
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
  Serial.println("ESP32-S3 USB Flash Manager - LM75 example");
  i2cReady = Wire.begin(LM75_SDA, LM75_SCL, 100000U);
  if (i2cReady) {
    Serial.printf("I2C ready: SDA=%d SCL=%d LM75=0x%02X bits=%u\n",
                  LM75_SDA, LM75_SCL, unsigned(LM75_ADDRESS), unsigned(LM75_BITS));
  } else {
    Serial.println("ERR: I2C initialization failed");
  }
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
