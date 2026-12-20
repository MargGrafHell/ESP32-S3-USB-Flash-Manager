#pragma once
#include <Arduino.h>
#include <FS.h>
#include <atomic>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>
#include "EspUsbHost.h"
#if USBFM_LM75
#include <Wire.h>
#endif

// v1.1.0. All API calls and service functions must run on the same task.
enum class OutputMode { Text, Json };
enum class CommandStatus { Success, Error, Pending };
enum class ErrorCode { None, InvalidCommand, InvalidArgument, InvalidPath,
  NotMounted, HostNotReady, MountFault, Busy, NotFound, IoError,
  SensorError, InvalidCsv, Limit };
struct CommandResult {
  CommandStatus status;
  ErrorCode code;
  const char *message;
  bool hasValue;
  uint64_t value;
  bool ok() const { return status == CommandStatus::Success; }
};
CommandResult success(const char *msg = "OK") {
  return {CommandStatus::Success, ErrorCode::None, msg, false, 0};
}
CommandResult number(uint64_t value, const char *msg = "") {
  return {CommandStatus::Success, ErrorCode::None, msg, true, value};
}
CommandResult error(ErrorCode code, const char *msg) {
  return {CommandStatus::Error, code, msg, false, 0};
}
CommandResult pending(const char *msg) {
  return {CommandStatus::Pending, ErrorCode::None, msg, false, 0};
}
const char *statusName(CommandStatus s) {
  switch(s) {
    case CommandStatus::Success: return "success";
    case CommandStatus::Pending: return "pending";
    default: return "error";
  }
}
const char *errorName(ErrorCode c) {
  switch(c) {
    case ErrorCode::None: return "NONE";
    case ErrorCode::InvalidCommand: return "INVALID_COMMAND";
    case ErrorCode::InvalidArgument: return "INVALID_ARGUMENT";
    case ErrorCode::InvalidPath: return "INVALID_PATH";
    case ErrorCode::NotMounted: return "NOT_MOUNTED";
    case ErrorCode::HostNotReady: return "HOST_NOT_READY";
    case ErrorCode::MountFault: return "MOUNT_FAULT";
    case ErrorCode::Busy: return "BUSY";
    case ErrorCode::NotFound: return "NOT_FOUND";
    case ErrorCode::IoError: return "IO_ERROR";
    case ErrorCode::SensorError: return "SENSOR_ERROR";
    case ErrorCode::InvalidCsv: return "INVALID_CSV";
    default: return "LIMIT";
  }
}

EspUsbHost host;
EspUsbHostMscFS drive;
bool hostReady = false, mounted = false, mountFault = false, ejected = false, recording = false;
std::atomic<uint32_t> usbAttachEvents{0}, usbDetachEvents{0};
uint32_t ejectDetachBaseline = 0, lastMountAttempt = 0, mountAttempts = 0;
uint32_t mountCount = 0, mountLossCount = 0, mountMismatchCount = 0;
uint32_t lastSampleTime = 0, sampleCount = 0;
#if USBFM_LM75
const char *CSV = "/temperature.csv";
const char *CSV_HEADER = "sample,uptime_ms,temperature_c";
constexpr int LM75_SDA = 8, LM75_SCL = 9;
constexpr uint8_t LM75_ADDRESS = 0x48, LM75_BITS = 9;
bool i2cReady = false;
#else
const char *CSV = "/measurements.csv";
const char *CSV_HEADER = "sample,time_ms,value";
#endif
OutputMode consoleMode = OutputMode::Text;
Print *eventOut = &Serial;
OutputMode eventMode = OutputMode::Text;

void setEventOutput(Print &out, OutputMode mode = OutputMode::Text) {
  eventOut = &out;
  eventMode = mode;
}
void muteEvents() { eventOut = nullptr; }
void printNumber(Print &out, uint64_t n) {
  char b[24]; snprintf(b, sizeof(b), "%llu", (unsigned long long)n); out.print(b);
}
void jsonString(Print &out, const char *s) {
  out.print('"');
  for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
    if (*p == '"' || *p == '\\') { out.print('\\'); out.write(*p); }
    else if (*p < 32 || *p == 127) {
      char b[7]; snprintf(b, sizeof(b), "\\u%04x", unsigned(*p)); out.print(b);
    } else out.write(*p);
  }
  out.print('"');
}
void emitResult(Print &out, OutputMode mode, const char *cmd, const CommandResult &r) {
  if (mode == OutputMode::Text) {
    if (r.status == CommandStatus::Error) { out.print("ERR: "); out.println(r.message); }
    else if (*r.message) out.println(r.message);
    return;
  }
  out.print("{\"type\":\"result\",\"command\":"); jsonString(out,cmd);
  out.print(",\"status\":"); jsonString(out,statusName(r.status));
  out.print(",\"code\":"); jsonString(out,errorName(r.code));
  out.print(",\"message\":"); jsonString(out,r.message);
  if (r.hasValue) { out.print(",\"value\":"); printNumber(out,r.value); }
  out.println("}");
}
void emitEvent(const char *name, const char *message, const char *sampleFields = nullptr) {
  if (!eventOut) return;
  Print &out = *eventOut;
  if (eventMode == OutputMode::Text) { out.println(message); return; }
  out.print("{\"type\":\"event\",\"name\":"); jsonString(out,name);
  out.print(",\"time_ms\":"); printNumber(out,millis());
  out.print(",\"message\":"); jsonString(out,message);
  out.print(",\"samples\":"); printNumber(out,sampleCount);
  out.print(",\"mounts\":"); printNumber(out,mountCount);
  out.print(",\"mount_attempts\":"); printNumber(out,mountAttempts);
  if (sampleFields) out.print(sampleFields); // internal constant-format numeric fields only
  out.println("}");
}
struct UsbStatus {
  bool hostReady, localMounted, fsMounted, mounted, recording, ejected, mountFault;
  uint32_t samples, attempts, mounts, losses, mismatches, attachEvents, detachEvents;
};
UsbStatus usbGetStatus() {
  bool fs = hostReady && drive.mounted();
  return {hostReady,mounted,fs,hostReady && mounted && fs && !ejected && !mountFault,
    recording,ejected,mountFault,sampleCount,mountAttempts,mountCount,mountLossCount,
    mountMismatchCount,usbAttachEvents.load(std::memory_order_relaxed),
    usbDetachEvents.load(std::memory_order_relaxed)};
}
bool usbIsMounted() { return usbGetStatus().mounted; }
bool loggerIsRecording() { return recording; }
uint32_t loggerGetSampleCount() { return sampleCount; }
CommandResult ready(bool mutation = false) {
  if (!hostReady) return error(ErrorCode::HostNotReady,"USB host not initialized");
  if (mountFault) return error(ErrorCode::MountFault,"mount fault; reset required");
  if (!usbIsMounted()) return error(ErrorCode::NotMounted,"drive not mounted");
  if (mutation && recording) return error(ErrorCode::Busy,"stop logger before modifying files");
  return success();
}
bool validPath(const char *p, bool root = false) {
  if (!p || *p != '/' || strlen(p) > 255 || (!root && p[1] == 0)) return false;
  if (strstr(p,"..") || strchr(p,'\\')) return false;
  for (; *p; ++p) if ((unsigned char)*p <= 32 || *p == 127) return false;
  return true;
}
CommandResult pathReady(const char *path, bool mutation = false, bool root = false) {
  if (!validPath(path,root)) return error(ErrorCode::InvalidPath,"absolute path without spaces or .. required");
  return ready(mutation);
}
CommandResult usbFileExists(const char *path) {
  auto r = pathReady(path); if (!r.ok()) return r;
  return number(drive.exists(path) ? 1 : 0);
}
CommandResult usbCreateDirectory(const char *path) {
  auto r = pathReady(path,true); if (!r.ok()) return r;
  return drive.mkdir(path) ? success() : error(ErrorCode::IoError,"mkdir failed");
}
CommandResult usbRemoveDirectory(const char *path) {
  auto r = pathReady(path,true); if (!r.ok()) return r;
  return drive.rmdir(path) ? success() : error(ErrorCode::IoError,"rmdir failed (directory must be empty)");
}
CommandResult usbRemoveFile(const char *path) {
  auto r = pathReady(path,true); if (!r.ok()) return r;
  File f = drive.open(path,FILE_READ);
  if (!f) return error(ErrorCode::NotFound,"cannot open file");
  bool dir = f.isDirectory(); f.close();
  if (dir) return error(ErrorCode::InvalidPath,"use rmdir for directories");
  return drive.remove(path) ? success() : error(ErrorCode::IoError,"rm failed");
}
CommandResult usbRenameFile(const char *from, const char *to) {
  auto r = pathReady(from,true); if (!r.ok()) return r;
  if (!validPath(to)) return error(ErrorCode::InvalidPath,"invalid destination");
  return drive.rename(from,to) ? success() : error(ErrorCode::IoError,"mv failed");
}
CommandResult usbWriteText(const char *path, const char *text, bool append = false) {
  auto r = pathReady(path,true); if (!r.ok()) return r;
  if (!text) return error(ErrorCode::InvalidArgument,"null text");
  File f = drive.open(path,append ? FILE_APPEND : FILE_WRITE);
  if (!f || f.isDirectory()) { if(f) f.close(); return error(ErrorCode::IoError,"cannot open for writing"); }
  size_t len = strlen(text);
  size_t written = f.write((const uint8_t *)text,len);
  if (written == len) written += f.write((const uint8_t *)"\r\n",2);
  f.flush(); f.close();
  if (written != len + 2) return error(ErrorCode::IoError,"short write; inspect file");
  return number(written,"OK");
}
CommandResult usbAppendText(const char *path, const char *text) { return usbWriteText(path,text,true); }
CommandResult usbFileSize(const char *path) {
  auto r = pathReady(path); if (!r.ok()) return r;
  File f = drive.open(path,FILE_READ);
  if (!f || f.isDirectory()) { if(f) f.close(); return error(ErrorCode::NotFound,"file not found"); }
  uint64_t n = f.size(); f.close(); return number(n);
}
// Raw payload only in Text mode. JSON emits bounded hex records (binary safe).
CommandResult usbReadFile(const char *path, Print &out, OutputMode mode = OutputMode::Text) {
  auto r = pathReady(path); if (!r.ok()) return r;
  File f = drive.open(path,FILE_READ);
  if (!f || f.isDirectory()) { if(f) f.close(); return error(ErrorCode::NotFound,"cannot read file"); }
  size_t remaining = f.size(), total = 0;
  while (remaining) {
    uint8_t b[32]; size_t n = remaining < sizeof(b) ? remaining : sizeof(b);
    for (size_t i=0;i<n;++i) {
      int c = f.read();
      if(c < 0) { f.close(); return error(ErrorCode::IoError,"short read"); }
      b[i] = uint8_t(c);
    }
    if (mode == OutputMode::Text) {
      if (out.write(b,n) != n) { f.close(); return error(ErrorCode::IoError,"output short write"); }
    } else {
      char hex[65]; const char *digits = "0123456789abcdef";
      for(size_t i=0;i<n;++i) { hex[2*i]=digits[b[i]>>4]; hex[2*i+1]=digits[b[i]&15]; }
      hex[2*n]=0;
      out.print("{\"type\":\"data\",\"command\":\"cat\",\"encoding\":\"hex\",\"offset\":");
      printNumber(out,total); out.print(",\"data\":"); jsonString(out,hex); out.println("}");
    }
    total += n; remaining -= n; yield();
  }
  f.close(); return number(total);
}
CommandResult usbListDirectory(const char *path, Print &out, OutputMode mode = OutputMode::Text) {
  auto r = pathReady(path,false,true); if (!r.ok()) return r;
  File dir = drive.open(path,FILE_READ);
  if (!dir || !dir.isDirectory()) { if(dir) dir.close(); return error(ErrorCode::NotFound,"directory not found"); }
  uint64_t count=0;
  File entry = dir.openNextFile();
  while (entry) {
    bool isDir=entry.isDirectory();
    if (mode == OutputMode::Text) {
      out.print(isDir ? "DIR   " : "FILE  "); printNumber(out,entry.size());
      out.print("  "); out.println(entry.name());
    } else {
      out.print("{\"type\":\"data\",\"command\":\"ls\",\"directory\":");
      out.print(isDir ? "true" : "false"); out.print(",\"size\":"); printNumber(out,entry.size());
      out.print(",\"name\":"); jsonString(out,entry.name()); out.println("}");
    }
    ++count; entry.close(); entry=dir.openNextFile(); yield();
  }
  dir.close(); return number(count);
}

#if USBFM_LM75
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

#endif

CommandResult prepareCsv(uint32_t &last) {
  last = 0;
  if (!drive.exists(CSV)) {
    File f = drive.open(CSV,FILE_APPEND);
    if (!f || f.isDirectory()) { if(f) f.close(); return error(ErrorCode::IoError,"create CSV failed"); }
    if (f.size() != 0) { f.close(); return error(ErrorCode::IoError,"inconsistent CSV existence"); }
    size_t n = f.println(CSV_HEADER); f.flush(); f.close();
    if (n != strlen(CSV_HEADER)+2) return error(ErrorCode::IoError,"CSV header write failed");
  }
#if USBFM_LM75
  File f = drive.open(CSV,FILE_READ);
  if (!f || f.isDirectory()) { if(f) f.close(); return error(ErrorCode::IoError,"cannot read CSV"); }
  size_t remaining = f.size(); char line[96];
  bool ok = readCsvLine(f,remaining,line,sizeof(line)) && strcmp(line,CSV_HEADER)==0;
  while (ok && remaining) {
    uint32_t current;
    ok = readCsvLine(f,remaining,line,sizeof(line)) && parseCsvRow(line,current)
      && last < UINT32_MAX && current == last+1U;
    if(ok) last=current;
    yield();
  }
  f.close();
  if(!ok) return error(ErrorCode::InvalidCsv,"invalid/incomplete CSV; inspect file; not overwritten");
  if(last==UINT32_MAX) return error(ErrorCode::Limit,"sample counter exhausted");
#else
  // Main sketch retains its per-boot synthetic counter. Reject directories.
  File f = drive.open(CSV,FILE_READ);
  if(!f || f.isDirectory()) { if(f) f.close(); return error(ErrorCode::IoError,"cannot read CSV"); }
  f.close(); last=sampleCount;
#endif
  return success();
}
CommandResult loggerStart() {
  if (recording) return success("Logger already running");
  auto r=ready(); if(!r.ok()) return r;
#if USBFM_LM75
  float t;
  if(!readTemperature(t)) return error(ErrorCode::SensorError,"LM75 read failed; use scan and temp");
#endif
  uint32_t last;
  r=prepareCsv(last); if(!r.ok()) return r;
  sampleCount=last; lastSampleTime=millis(); recording=true;
  return number(sampleCount,"Logger started");
}
CommandResult loggerStop() { recording=false; return success("Logger stopped"); }
void loggerFail(const char *msg) { recording=false; emitEvent("LOGGER_ERROR",msg); }
void sampleTask() {
  if(!recording) return;
  if(!usbIsMounted()) { loggerFail("Logger stopped: USB unavailable"); return; }
  uint32_t now=millis();
  if(now-lastSampleTime<1000U) return;
  lastSampleTime=now;
  if(sampleCount==UINT32_MAX) { loggerFail("ERR: sample counter exhausted; logger stopped"); return; }
  uint32_t next=sampleCount+1U; char row[96], msg[96], fields[96];
#if USBFM_LM75
  float t;
  if(!readTemperature(t)) { loggerFail("ERR: LM75 read failed; logger stopped"); return; }
  int n=snprintf(row,sizeof(row),"%lu,%lu,%.3f\n",(unsigned long)next,(unsigned long)now,double(t));
  snprintf(msg,sizeof(msg),"Saved sample %lu: %.3f C",(unsigned long)next,double(t));
  snprintf(fields,sizeof(fields),",\"sample\":%lu,\"uptime_ms\":%lu,\"temperature_c\":%.3f",(unsigned long)next,(unsigned long)now,double(t));
#else
  int n=snprintf(row,sizeof(row),"%lu,%lu,%lu\n",(unsigned long)next,(unsigned long)now,(unsigned long)next);
  snprintf(msg,sizeof(msg),"Saved sample %lu",(unsigned long)next);
  snprintf(fields,sizeof(fields),",\"sample\":%lu,\"uptime_ms\":%lu,\"value\":%lu",(unsigned long)next,(unsigned long)now,(unsigned long)next);
#endif
  if(n<=0 || size_t(n)>=sizeof(row)) { loggerFail("ERR: CSV format; logger stopped"); return; }
  File f=drive.open(CSV,FILE_APPEND);
  if(!f || f.isDirectory()) { if(f) f.close(); loggerFail("ERR: logger open; stopped"); return; }
  size_t written=f.write((const uint8_t*)row,size_t(n)); f.flush(); f.close();
  if(written!=size_t(n)) { loggerFail("ERR: logger write; stopped; inspect CSV"); return; }
  sampleCount=next; emitEvent("SAMPLE_SAVED",msg,fields);
}
CommandResult usbEject() {
  recording=false;
  if(!hostReady) return error(ErrorCode::HostNotReady,"USB host not initialized");
  if(ejected && !drive.mounted()) return success("Already unmounted; waiting for removal or mount command");
  if(!drive.mounted()) return error(ErrorCode::NotMounted,"No mounted drive");
  ejectDetachBaseline=usbDetachEvents.load(std::memory_order_relaxed);
  ejected=true; drive.end(); mounted=false;
  if(drive.mounted()) { mountFault=true; return error(ErrorCode::MountFault,"filesystem still mounted; do not remove; reset required"); }
  return success(mountFault ? "USB_EJECTED: remove USB drive; mount fault still requires reset" :
    "USB_EJECTED: remove USB drive; reconnect to mount again, or type mount");
}
CommandResult usbRequestMount() {
  if(!hostReady) return error(ErrorCode::HostNotReady,"USB host not initialized");
  if(mountFault) return error(ErrorCode::MountFault,"mount fault; reset required");
  if(drive.mounted()) {
    if(mounted) return success("USB already mounted");
    mountFault=true; recording=false;
    return error(ErrorCode::MountFault,"inconsistent mount state; reset required");
  }
  ejected=false; lastMountAttempt=millis()-2000U;
  return pending("USB mount requested");
}
void serviceMount() {
  if (!hostReady || mountFault) return;
  char msg[180];
  // Direct single-drive setup: the next USB disconnect event ends the
  // safe-eject hold. Do not mount while the ejected device stays attached.
  if (ejected) {
    if (usbDetachEvents.load(std::memory_order_relaxed) == ejectDetachBaseline) return;
    if (drive.mounted()) return;
    ejected = false;
    lastMountAttempt = millis();
    snprintf(msg,sizeof(msg),"USB_REMOVED t=%lu; waiting for USB drive", (unsigned long)millis());
    emitEvent("USB_REMOVED",msg);
    return;
  }

  if (mounted && !drive.mounted()) {
    mounted = false;
    recording = false;
    ++mountLossCount;
    lastMountAttempt = millis();
    snprintf(msg,sizeof(msg),"USB_MOUNT_LOST t=%lu losses=%lu mounts=%lu", (unsigned long)millis(), (unsigned long)mountLossCount,
                  (unsigned long)mountCount);
    emitEvent("USB_MOUNT_LOST",msg);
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
    snprintf(msg,sizeof(msg),"USB_MOUNT_MISMATCH t=%lu begin=%d fs=%d mismatches=%lu; reset required", (unsigned long)millis(), beginOk, fsMounted,
                  (unsigned long)mountMismatchCount);
    emitEvent("USB_MOUNT_MISMATCH",msg);
    return;
  }

  if (beginOk && fsMounted) {
    mounted = true;
    ++mountCount;
    snprintf(msg,sizeof(msg),"USB_MOUNT_OK t=%lu mounts=%lu attempts=%lu begin=%d", (unsigned long)millis(), (unsigned long)mountCount,
                  (unsigned long)mountAttempts, beginOk);
    emitEvent("USB_MOUNT_OK",msg);
  }
}

void printStatus(Print &out, OutputMode mode, bool diag) {
  UsbStatus s=usbGetStatus(); char b[460];
  if(mode==OutputMode::Text) {
    if(diag) snprintf(b,sizeof(b),"DIAG t=%lu host=%d local=%d fs=%d attempts=%lu mounts=%lu losses=%lu mismatches=%lu fault=%d ejected=%d attach_events=%lu detach_events=%lu",
      (unsigned long)millis(),s.hostReady,s.localMounted,s.fsMounted,(unsigned long)s.attempts,(unsigned long)s.mounts,
      (unsigned long)s.losses,(unsigned long)s.mismatches,s.mountFault,s.ejected,(unsigned long)s.attachEvents,(unsigned long)s.detachEvents);
    else snprintf(b,sizeof(b),"mounted=%d recording=%d ejected=%d samples=%lu",s.mounted,s.recording,s.ejected,(unsigned long)s.samples);
  } else {
    snprintf(b,sizeof(b),"{\"type\":\"data\",\"command\":\"%s\",\"mounted\":%d,\"recording\":%d,\"ejected\":%d,\"samples\":%lu,\"host\":%d,\"local\":%d,\"fs\":%d,\"attempts\":%lu,\"mounts\":%lu,\"losses\":%lu,\"mismatches\":%lu,\"fault\":%d,\"attach_events\":%lu,\"detach_events\":%lu,\"time_ms\":%lu}",
      diag?"diag":"status",s.mounted,s.recording,s.ejected,(unsigned long)s.samples,s.hostReady,s.localMounted,s.fsMounted,
      (unsigned long)s.attempts,(unsigned long)s.mounts,(unsigned long)s.losses,(unsigned long)s.mismatches,s.mountFault,
      (unsigned long)s.attachEvents,(unsigned long)s.detachEvents,(unsigned long)millis());
  }
  out.println(b);
}
void printHelp(Print &out, OutputMode mode) {
  const char *help =
    "Commands: help, ping, status, diag, ls [dir], cat /file, size /file, exists /file\n"
    "  mkdir /dir, rmdir /dir, rm /file, mv /old /new\n"
    "  write /file text, append /file text, start, stop, eject, mount\n"
#if USBFM_LM75
    "  temp, scan; logger: /temperature.csv\n"
#else
    "  logger: /measurements.csv\n"
#endif
    "  mode json, mode text (Serial only)\n"
    "WARNING: rm and write are destructive. Stop before eject. Serial 115200, Newline.";
  if(mode==OutputMode::Text) out.println(help);
  else { out.print("{\"type\":\"data\",\"command\":\"help\",\"text\":"); jsonString(out,help); out.println("}"); }
}
char *skipSpace(char *p) { while(*p==' ' || *p=='\t') ++p; return p; }
char *takeArg(char *&p) {
  char *start=skipSpace(p); p=start;
  while(*p && *p!=' ' && *p!='\t') ++p;
  if(*p) *p++=0;
  p=skipSpace(p); return start;
}
CommandResult dispatchCommand(const char *cmd, char *tail, Print &out, OutputMode mode) {
  const char *noargs[]={"help","ping","status","diag","start","stop","mount","eject","temp","scan"};
  for(auto name:noargs) if(!strcmp(cmd,name) && *tail) return error(ErrorCode::InvalidArgument,"unexpected arguments");
  if(!strcmp(cmd,"help")) { printHelp(out,mode); return success(""); }
  if(!strcmp(cmd,"ping")) return success("PONG");
  if(!strcmp(cmd,"status") || !strcmp(cmd,"diag")) { printStatus(out,mode,!strcmp(cmd,"diag")); return success(""); }
  if(!strcmp(cmd,"start")) return loggerStart();
  if(!strcmp(cmd,"stop")) return loggerStop();
  if(!strcmp(cmd,"mount")) return usbRequestMount();
  if(!strcmp(cmd,"eject")) return usbEject();
#if USBFM_LM75
  if(!strcmp(cmd,"temp")) {
    float t;
    if(!readTemperature(t)) return error(ErrorCode::SensorError,"LM75 read failed; use scan");
    char b[96];
    if(mode==OutputMode::Text) snprintf(b,sizeof(b),"Temperature: %.3f C",double(t));
    else snprintf(b,sizeof(b),"{\"type\":\"data\",\"command\":\"temp\",\"temperature_c\":%.3f}",double(t));
    out.println(b); return success("");
  }
  if(!strcmp(cmd,"scan")) {
    if(!i2cReady) return error(ErrorCode::SensorError,"I2C not initialized");
    unsigned n=0;
    for(uint8_t a=0x48;a<=0x4F;++a) {
      Wire.beginTransmission(a);
      if(Wire.endTransmission()==0) {
        char b[96];
        if(mode==OutputMode::Text) snprintf(b,sizeof(b),"I2C device at 0x%02X%s",unsigned(a),a==LM75_ADDRESS?" (configured)":"");
        else snprintf(b,sizeof(b),"{\"type\":\"data\",\"command\":\"scan\",\"address\":%u,\"configured\":%s}",unsigned(a),a==LM75_ADDRESS?"true":"false");
        out.println(b); ++n;
      }
    }
    return n?number(n):error(ErrorCode::SensorError,"no device at 0x48..0x4F");
  }
#endif
  if(!strcmp(cmd,"mode")) return error(ErrorCode::InvalidArgument,"mode is a Serial console command; use OutputMode in API");
  const char *filecmds[]={"ls","cat","size","exists","mkdir","rmdir","rm","mv","write","append"};
  bool known=false;
  for(auto name:filecmds) if(!strcmp(cmd,name)) known=true;
  if(!known) return error(ErrorCode::InvalidCommand,"unknown command; type help");
  char *path=takeArg(tail);
  if(!strcmp(cmd,"ls")) {
    if(*tail) return error(ErrorCode::InvalidArgument,"ls takes one path");
    return usbListDirectory(*path?path:"/",out,mode);
  }
  if(!strcmp(cmd,"write")) return usbWriteText(path,tail);
  if(!strcmp(cmd,"append")) return usbAppendText(path,tail);
  if(!strcmp(cmd,"mv")) {
    char *to=takeArg(tail);
    if(*tail || !*to) return error(ErrorCode::InvalidArgument,"mv requires two paths");
    return usbRenameFile(path,to);
  }
  if(*tail) return error(ErrorCode::InvalidArgument,"unexpected arguments");
  if(!strcmp(cmd,"cat")) {
    // Preserve legacy console framing, without adding it to typed usbReadFile().
    auto r=pathReady(path); if(!r.ok()) return r;
    if(mode==OutputMode::Text) {
      r=usbFileSize(path); if(!r.ok()) return r;
      out.println("--- BEGIN ---");
    }
    r=usbReadFile(path,out,mode);
    if(mode==OutputMode::Text) out.println("\n--- END ---");
    return r;
  }
  if(!strcmp(cmd,"size")) {
    auto r=usbFileSize(path);
    if(r.ok() && mode==OutputMode::Text) { printNumber(out,r.value); out.println(" bytes"); }
    return r;
  }
  if(!strcmp(cmd,"exists")) {
    auto r=usbFileExists(path);
    if(r.ok() && mode==OutputMode::Text) out.println(r.value?"1":"0");
    return r;
  }
  if(!strcmp(cmd,"mkdir")) return usbCreateDirectory(path);
  if(!strcmp(cmd,"rmdir")) return usbRemoveDirectory(path);
  return usbRemoveFile(path);
}
CommandResult executeCommand(const char *input, Print &out, OutputMode mode = OutputMode::Text) {
  if(!input || strlen(input)>255 || strchr(input,'\r') || strchr(input,'\n')) {
    auto r=error(ErrorCode::InvalidArgument,"expected one command, maximum 255 bytes, no CR/LF");
    emitResult(out,mode,"",r); return r;
  }
  char line[256]; strcpy(line,input);
  char *end=line+strlen(line);
  while(end>line && (end[-1]==' ' || end[-1]=='\t')) *--end=0;
  char *p=line; char *cmd=takeArg(p);
  for(char *s=cmd;*s;++s) *s=char(tolower((unsigned char)*s));
  auto r=dispatchCommand(cmd,p,out,mode);
  emitResult(out,mode,cmd,r); return r;
}
CommandResult executeCommand(const String &input, Print &out, OutputMode mode = OutputMode::Text) {
  if(input.length()!=strlen(input.c_str())) {
    auto r=error(ErrorCode::InvalidArgument,"embedded NUL");
    emitResult(out,mode,"",r); return r;
  }
  return executeCommand(input.c_str(),out,mode);
}
void command(const char *input) { executeCommand(input,Serial,consoleMode); }
void command(const String &input) { executeCommand(input,Serial,consoleMode); }

char consoleLine[256]; size_t consoleLength=0;
bool invalidLine=false;
uint32_t lastRxTime=0;
void consoleError(const char *message) { emitResult(Serial,consoleMode,"",error(ErrorCode::InvalidArgument,message)); }
void consoleCommand(char *input) {
  char work[256]; strcpy(work,input);
  char *p=work; char *cmd=takeArg(p);
  for(char *s=cmd;*s;++s) *s=char(tolower((unsigned char)*s));
  if(!*cmd) return;
  if(!strcmp(cmd,"mode")) {
    char *arg=takeArg(p);
    if(!*p && (!strcmp(arg,"json") || !strcmp(arg,"text"))) {
      consoleMode=!strcmp(arg,"json")?OutputMode::Json:OutputMode::Text;
      if(eventOut==&Serial) eventMode=consoleMode;
      emitResult(Serial,consoleMode,"mode",success(consoleMode==OutputMode::Json?"JSON mode":"Text mode"));
    } else consoleError("use mode json or mode text");
    return;
  }
  if(consoleMode==OutputMode::Text) { Serial.print("> "); Serial.println(input); }
  command(input);
}
void serviceConsole() {
  // Cap bytes per loop to avoid starving mount/logger on sustained input.
  for(unsigned budget=0;budget<256 && Serial.available();++budget) {
    int c=Serial.read(); if(c<0) break;
    lastRxTime=millis();
    if(c=='\r' || c=='\n') {
      if(invalidLine) consoleError("invalid or overlong command");
      else if(consoleLength) { consoleLine[consoleLength]=0; consoleCommand(consoleLine); }
      consoleLength=0; invalidLine=false;
    } else if(c==0 || consoleLength>=255) invalidLine=true;
    else if(!invalidLine) consoleLine[consoleLength++]=char(c);
  }
  if((consoleLength || invalidLine) && millis()-lastRxTime>=3000U) {
    consoleLength=0; invalidLine=false;
    consoleError("incomplete command discarded; select Newline or Both NL & CR and resend");
  }
}
// For custom touchscreen/UART applications, call managerBegin() once and
// managerService() frequently from the same task as the typed API.
bool managerBegin() {
  if(hostReady) return true;
#if USBFM_LM75
  i2cReady=Wire.begin(LM75_SDA,LM75_SCL,100000U);
  if(!i2cReady) emitEvent("I2C_ERROR","ERR: I2C initialization failed");
#endif
  host.onDeviceConnected([](const EspUsbHostDeviceInfo &) { usbAttachEvents.fetch_add(1,std::memory_order_relaxed); });
  host.onDeviceDisconnected([](const EspUsbHostDeviceInfo &) { usbDetachEvents.fetch_add(1,std::memory_order_relaxed); });
  if(!host.begin()) { emitEvent("HOST_ERROR",host.lastErrorName()); return false; }
  hostReady=true; emitEvent("HOST_STARTED","USB host started"); return true;
}
void managerService() { serviceMount(); sampleTask(); }
#ifndef USBFM_CUSTOM_SKETCH
void setup() {
  Serial.begin(115200); delay(1200);
  Serial.println("ESP32-S3 USB Flash Manager v1.1.0");
  managerBegin(); printHelp(Serial,consoleMode);
}
void loop() { serviceConsole(); managerService(); delay(5); }
#endif
