"""Desktop tests of the actual logger functions with simulated Wire, FS and time."""
from pathlib import Path
import tempfile, subprocess

src=Path(__file__).with_name('LM75_USB_Logger.ino').read_text()
settings=src[src.index('const char *CSV ='):src.index('\nbool ready()')]
logic=src[src.index('float decodeTemperature('):src.index('// Only the Arduino loop')]
prefix=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <string>
#include <iostream>
using std::isfinite;
uint32_t t=0,lastSampleTime=0,sampleCount=0;
bool recording=false,mounted=true,ejected=false,mountFault=false;
uint32_t millis(){return t;}
void yield(){}
bool ready(){return mounted&&!ejected&&!mountFault;}
struct WireStub {
  bool ok=true; uint8_t bytes[2]={0x19,0x80}; int pos=0;
  void beginTransmission(uint8_t){}
  size_t write(uint8_t){return 1;}
  int endTransmission(bool=true){return ok?0:4;}
  size_t requestFrom(uint8_t,size_t n){pos=0;return ok?n:0;}
  int read(){return pos<2?bytes[pos++]:-1;}
} Wire;
struct SerialStub {
  std::string log;
  void println(const char *v){log+=v;log+='\n';}
  template<typename ...A> void printf(const char *fmt,A...a){
    char b[256]; std::snprintf(b,sizeof(b),fmt,a...);log+=b;
  }
} Serial;
#define FILE_WRITE "w"
#define FILE_READ "r"
#define FILE_APPEND "a"
struct File {
  std::string *data=nullptr; size_t pos=0; bool partial=false;
  explicit operator bool() const { return data!=nullptr; }
  bool isDirectory(){return false;}
  size_t size(){return data->size();}
  int read(){return pos < data->size() ? uint8_t((*data)[pos++]) : -1;}
  size_t print(const char *value){
    size_t n=strlen(value); if(partial && n) --n;
    data->append(value,n); return n;
  }
  size_t println(const char *value){
    std::string line(value);line+="\r\n";return print(line.c_str());
  }
  void flush(){}
  void close(){}
};
struct DriveStub {
  bool present=false,m=true,partial=false;
  std::string data;
  bool exists(const char*){return present;}
  bool mounted(){return m;}
  File open(const char*,const char *mode) {
    if(!m) return {};
    if(*mode=='w'){present=true;data.clear();}
    if(*mode=='a'){present=true;}
    if(!present)return {};
    return File{&data,0,partial&&*mode!='r'};
  }
} drive;
'''
suffix=r'''
int main(){
 i2cReady=true;
 assert(decodeTemperature(0x19,0x80)==25.5f);
 assert(decodeTemperature(0xFF,0x80)==-0.5f);
 assert(decodeTemperature(0xE7,0x00)==-25.0f);
 assert(decodeTemperature(0x19,0x7F)==(LM75_BITS==9?25.0f:25.375f));
 startLogger(); assert(recording&&sampleCount==0);
 assert(drive.data=="sample,uptime_ms,temperature_c\r\n");
 t=999; sampleTask(); assert(sampleCount==0);
 t=1000; sampleTask(); assert(sampleCount==1);
 t=2000; sampleTask(); assert(sampleCount==2);
 recording=false; t=3000; sampleTask();assert(sampleCount==2);
 std::string old=drive.data;
 // Simulated complete power cycle: volatile state lost, file preserved.
 t=0; sampleCount=0; lastSampleTime=0;
 startLogger();assert(recording&&sampleCount==2);
 t=1000;sampleTask();assert(sampleCount==3);
 assert(drive.data==old+"3,1000,25.500\n");
 // START while recording must not erase or duplicate header.
 old=drive.data; startLogger(); assert(drive.data==old && sampleCount==3);
 // Sensor failure: logger stops without writing a fabricated sample.
 Wire.ok=false;t=2000;sampleTask();assert(!recording&&drive.data==old);
 startLogger();assert(!recording);Wire.ok=true;
 startLogger();assert(recording&&sampleCount==3);
 drive.m=false;t=3000;sampleTask();assert(!recording&&drive.data==old);
 drive.m=true;
 // Reject damaged CSV without truncating it.
 drive.data=old+"4,1000,25.500";startLogger();assert(!recording);
 assert(drive.data==old+"4,1000,25.500");
 drive.data=old+"8,1000,25.500\n";startLogger();assert(!recording);
 drive.data=old+"4,1000,NaN\n";startLogger();assert(!recording);
 drive.data="wrong header\n";startLogger();assert(!recording);
 drive.data=old;startLogger();assert(recording&&sampleCount==3);
 drive.partial=true;t+=1000;sampleTask();assert(!recording&&sampleCount==3);
 assert(drive.data==old+"4,4000,25.500");
 drive.partial=false;startLogger();assert(!recording);
 std::cout<<"PASS: temperature decoding, start/stop, reboot/resume, single CSV header, sensor/USB loss, damaged CSV rejection, partial write detection\n";
}
'''
for bits in (9,11):
    with tempfile.TemporaryDirectory() as d:
        cpp=Path(d)/'check.cpp'; exe=Path(d)/'check'
        cpp.write_text(prefix+settings.replace('LM75_BITS = 9;',f'LM75_BITS = {bits};')+logic+suffix)
        subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',str(cpp),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
