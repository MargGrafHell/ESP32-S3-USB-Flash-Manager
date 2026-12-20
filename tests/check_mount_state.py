"""Desktop state-machine test, not a firmware build or USB driver test."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = (root / "src/USB_File_Manager/USB_File_Manager.ino").read_text()
requests = src[src.index("void requestEject() {"):src.index("void command(String input) {")]
service = src[src.index("void serviceMount() {"):src.index("\nvoid loop() {")]
prefix = r'''
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>
#include <iostream>
uint32_t t=0,lastMountAttempt=0,mountAttempts=0,mountCount=0,mountLossCount=0,mountMismatchCount=0;
uint32_t millis(){return t;}
bool ejected=false,mounted=false,recording=false,mountFault=false,hostReady=true;
std::atomic<uint32_t> usbAttachEvents{0}, usbDetachEvents{0};
uint32_t ejectDetachBaseline=0;
int host=0;
struct TestDrive {
 bool m=false,result=false,nextMounted=false,endFails=false; uint32_t duration=0;
 int ends=0;
 bool mounted(){return m;}
 bool begin(int&,const char*) { t+=duration; m=nextMounted; return result; }
 void end(){ ++ends; if(!endFails) m=false; }
} drive;
struct TestSerial {
 std::string log;
 void println(const char* x){log+=x;log+="\n";}
 template<class... Ts> void printf(const char* fmt, Ts... ts) {
  char b[512]; std::snprintf(b,sizeof(b),fmt,ts...); log+=b;
 }
} Serial;
'''
suffix = r'''
int main(){
 serviceMount(); assert(mountAttempts==0);
 usbAttachEvents.fetch_add(1);
 t=2000; drive.result=true; drive.nextMounted=true; drive.duration=120; serviceMount();
 assert(mountCount==1 && mounted && lastMountAttempt==2120);
 auto log=Serial.log;
 for(int i=0;i<10000;i++){t+=5;serviceMount();}
 assert(mountCount==1 && mountAttempts==1 && Serial.log==log);

 // Normal safe eject; holding an attached device never reopens it.
 recording=true; requestEject();
 assert(!mounted && !drive.m && ejected && !recording && drive.ends==1);
 t+=20000; serviceMount(); assert(mountAttempts==1 && ejected);
 requestEject(); assert(drive.ends==1);
 // Physical disconnect followed by insertion rearms automatic mount.
 usbDetachEvents.fetch_add(1); serviceMount(); assert(!ejected && !mounted);
 usbAttachEvents.fetch_add(1); t+=1999; serviceMount(); assert(mountAttempts==1);
 t++; serviceMount(); assert(mountCount==2 && mounted && !recording);

 // Manual remount while device still attached.
 requestEject(); assert(ejected && !mounted);
 requestMount(); assert(!ejected); serviceMount();
 assert(mountCount==3 && mounted && !recording);
 requestMount(); serviceMount(); assert(mountCount==3);

 // Unexpected loss stops recording; reconnect after retry delay.
 recording=true; drive.m=false; serviceMount();
 assert(mountLossCount==1 && !recording && !mounted);
 t+=2000; serviceMount(); assert(mountCount==4 && mounted);

 // An unmount that reports itself still mounted must not be approved.
 drive.endFails=true; requestEject(); assert(mountFault && ejected && drive.m);
 assert(Serial.log.find("filesystem still mounted; do not remove")!=std::string::npos);
 requestMount(); t+=20000; serviceMount(); assert(mountCount==4);

 // Separate fresh scenario: inconsistent begin and mounted flags halt retries.
 mountFault=false; ejected=false; mounted=false; drive.m=false;
 drive.result=true; drive.nextMounted=false; serviceMount();
 assert(mountMismatchCount==1 && mountFault && !mounted);
 auto before=mountAttempts; requestMount(); t+=20000; serviceMount();
 assert(mountAttempts==before);
 std::cout<<"PASS: stable mount, eject hold, disconnect/reconnect, manual mount, unexpected loss, unmount failure, mismatch lockout\n";
}
'''
compiler = shutil.which("g++")
if not compiler:
    raise SystemExit("Install g++ to run the desktop state-machine test.")
with tempfile.TemporaryDirectory() as name:
    cpp = Path(name) / "check.cpp"
    exe = Path(name) / "check"
    cpp.write_text(prefix + requests + service + suffix)
    subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
