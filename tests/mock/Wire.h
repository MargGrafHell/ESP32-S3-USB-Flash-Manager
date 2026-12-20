#pragma once
#include "Arduino.h"
class MockWire{
  uint8_t addr=0,index=0;
public:
  bool working=true;
  uint8_t high=28,low=128;
  bool begin(int,int,unsigned){return true;}
  void beginTransmission(uint8_t a){addr=a;}
  void write(uint8_t){}
  int endTransmission(bool=true){return working&&addr==0x48?0:1;}
  size_t requestFrom(uint8_t,size_t n){index=0;return working?n:0;}
  int read(){return index++?low:high;}
};
inline MockWire Wire;
