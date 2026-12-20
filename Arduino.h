#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <deque>
using std::size_t;
inline uint32_t clockMs=0;
inline uint32_t millis(){return clockMs;}
inline void delay(uint32_t n){clockMs+=n;}
inline void yield(){}
class String {
  std::string s;
public:
  String(const char *v):s(v){}
  const char *c_str() const{return s.c_str();}
  size_t length() const{return s.size();}
};
class Print {
public:
  virtual ~Print()=default;
  virtual size_t write(uint8_t)=0;
  virtual size_t write(const uint8_t *b,size_t n){size_t k=0;while(k<n && write(b[k]))++k;return k;}
  size_t print(const char *s){return write((const uint8_t*)s,strlen(s));}
  size_t print(char c){return write((uint8_t)c);}
  size_t println(const char *s=""){return print(s)+print("\r\n");}
};
class StubSerial:public Print{
public:
  std::string text; std::deque<uint8_t> rx;
  using Print::write;
  size_t write(uint8_t c) override{text+=char(c);return 1;}
  void begin(int){}
  int available(){return int(rx.size());}
  int read(){if(rx.empty())return -1;int c=rx.front();rx.pop_front();return c;}
  void feed(const std::string &s){for(unsigned char c:s)rx.push_back(c);}
};
inline StubSerial Serial;
