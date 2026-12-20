#include "USB_Flash_Manager.h"
#include <cassert>
#include <iostream>
using std::string;
int main(){
  StubSerial sink,events;
  auto cmd=[&](const char*s,OutputMode m=OutputMode::Json){sink.text.clear();return executeCommand(s,sink,m);};
  assert(cmd("ping").ok());assert(sink.text.find("PONG")!=string::npos);
  assert(cmd("ls /").code==ErrorCode::HostNotReady);
  setEventOutput(events,OutputMode::Json); assert(managerBegin());
  assert(cmd("ls /").code==ErrorCode::NotMounted);
  assert(cmd("mount").status==CommandStatus::Pending);
  managerService(); assert(!usbIsMounted());
  drive.attached=true; host.attach({});
  delay(2000); managerService(); assert(usbIsMounted());
  assert(cmd("mkdir /TEST").ok());
  assert(cmd("mkdir /TEST/DATA").ok());
  assert(cmd("write /TEST/DATA/t.txt Hello ESP32").value==13);
  assert(cmd("append /TEST/DATA/t.txt Second line").value==13);
  assert(usbFileSize("/TEST/DATA/t.txt").value==26);
  assert(cmd("cat /TEST/DATA/t.txt").value==26);
  std::cout<<sink.text;
  sink.text.clear();
  assert(usbReadFile("/TEST/DATA/t.txt",sink).ok());
  assert(sink.text=="Hello ESP32\r\nSecond line\r\n");
  std::string binary;
  for (int i=0;i<100;++i) binary+=char(i);
  drive.disk["/binary.dat"]=std::make_shared<Node>(Node{false,binary});
  assert(cmd("cat /binary.dat").value==100);std::cout<<sink.text;
  assert(cmd("ls /TEST/DATA").value==1); std::cout<<sink.text;
  assert(cmd("exists /TEST/DATA/t.txt").value==1);
  assert(usbRenameFile("/TEST/DATA/t.txt","/TEST/DATA/new.txt").ok());
  assert(cmd("rm /TEST/DATA/new.txt").ok());
  assert(cmd("rmdir /TEST/DATA").ok());
  assert(cmd("rm /TEST").code==ErrorCode::InvalidPath);
  assert(cmd("nonsense").code==ErrorCode::InvalidCommand);
  assert(cmd("rm /TEST /extra").code==ErrorCode::InvalidArgument);
  assert(cmd("rm /../x").code==ErrorCode::InvalidPath);
  assert(cmd("ping\nrm /TEST").code==ErrorCode::InvalidArgument);
  assert(cmd(string(256,'x').c_str()).code==ErrorCode::InvalidArgument);
  assert(usbWriteText("/quote.txt","abc\"\\").ok());
  shortRead=true;assert(usbReadFile("/quote.txt",sink).code==ErrorCode::IoError);shortRead=false;
  shortWrite=true;assert(usbAppendText("/quote.txt","x").code==ErrorCode::IoError);shortWrite=false;
#if USBFM_LM75
  assert(cmd("scan").value==1);std::cout<<sink.text;
  assert(cmd("temp").ok());std::cout<<sink.text;
  assert(decodeTemperature(0xFF,0x80)==-0.5f);
#endif
  assert(loggerStart().ok());
  assert(usbWriteText(CSV,"bad").code==ErrorCode::Busy);
  for(int i=0;i<3;i++){delay(1000);managerService();}
  assert(loggerGetSampleCount()==3);
  assert(loggerStop().ok());
  auto saved=drive.disk[CSV]->data;
  assert(usbEject().ok());assert(!usbIsMounted());
  delay(5000);managerService();assert(!usbIsMounted());
  drive.attached=false;host.detach({});managerService();assert(!ejected);
  drive.attached=true;host.attach({});delay(2000);managerService();assert(usbIsMounted());
  assert(drive.disk[CSV]->data==saved);
  assert(usbEject().ok());assert(usbRequestMount().status==CommandStatus::Pending);managerService();assert(usbIsMounted());
  assert(loggerStart().ok());delay(1000);managerService();assert(loggerGetSampleCount()==4);
  loggerStop();
#if USBFM_LM75
  // Simulate resetting the volatile counter with disk contents retained.
  sampleCount=0; assert(loggerStart().value==4);delay(1000);managerService();assert(sampleCount==5);
  Wire.working=false;delay(1000);managerService();assert(!recording && sampleCount==5);Wire.working=true;
  assert(usbAppendText(CSV,"invalid row").ok());
  assert(loggerStart().code==ErrorCode::InvalidCsv);
#endif
  assert(cmd("diag").ok());std::cout<<sink.text;
  auto oldAttempts=mountAttempts,oldMounts=mountCount;
  mountAttempts=mountCount=UINT32_MAX;
  assert(cmd("diag").ok());std::cout<<sink.text;
  mountAttempts=oldAttempts;mountCount=oldMounts;
  assert(cmd("status").ok());std::cout<<sink.text;
  // Switch the actual console to JSON; ensure no echo and valid frame.
  setEventOutput(Serial,OutputMode::Text);Serial.text.clear();
  Serial.feed("mode json\r\nping\n");serviceConsole();assert(consoleMode==OutputMode::Json);
  assert(Serial.text.find("> ")==string::npos);std::cout<<Serial.text;
  Serial.text.clear();Serial.feed("write /unsafe.txt partial");serviceConsole();
  delay(3000);serviceConsole();assert(!drive.exists("/unsafe.txt"));std::cout<<Serial.text;
  Serial.text.clear();Serial.feed(string(260,'x')+"\n");serviceConsole();serviceConsole();std::cout<<Serial.text;
  Serial.text.clear();Serial.feed("mode text\n");serviceConsole();assert(consoleMode==OutputMode::Text);
  assert(Serial.text.find("Text mode")!=string::npos);
  assert(events.text.find("USB_MOUNT_OK")!=string::npos);std::cout<<events.text;
  drive.on=false;managerService();assert(!usbIsMounted() && mountLossCount==1);
  drive.mismatch=true;delay(2000);managerService();
  assert(mountFault && usbRequestMount().code==ErrorCode::MountFault);
  assert(usbWriteText("/fault.txt","no").code==ErrorCode::MountFault);
  std::cerr<<"PASS "<<USBFM_LM75<<"\n";
}
