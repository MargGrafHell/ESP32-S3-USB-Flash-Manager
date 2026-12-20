#pragma once
#include "Arduino.h"
#include <map>
#include <vector>
#include <memory>
#define FILE_READ "r"
#define FILE_WRITE "w"
#define FILE_APPEND "a"
struct Node{bool dir=false;std::string data;};
using Disk=std::map<std::string,std::shared_ptr<Node>>;
inline bool shortWrite=false;
inline bool shortRead=false;
class File:public Print{
  std::shared_ptr<Node> n;
  Disk *disk=nullptr; std::string path; bool writable=false; size_t pos=0,iter=0;
public:
  File()=default;
  File(Disk *d,std::string p,bool w):n(d->at(p)),disk(d),path(p),writable(w){}
  explicit operator bool() const{return bool(n);}
  bool isDirectory(){return n && n->dir;}
  size_t size(){return n?n->data.size():0;}
  const char *name(){return path.c_str();}
  void close(){n.reset();}
  void flush(){}
  int read(){return !n || shortRead || pos>=n->data.size()?-1:(unsigned char)n->data[pos++];}
  using Print::write;
  size_t write(uint8_t c) override{if(!n||!writable||n->dir||shortWrite)return 0;n->data+=char(c);return 1;}
  File openNextFile(){
    if(!isDirectory())return {};
    std::string prefix=path=="/"?"/":path+"/";size_t i=0;
    for(auto &kv:*disk){
      if(kv.first.rfind(prefix,0)!=0 || kv.first==path)continue;
      if(kv.first.substr(prefix.size()).find('/')!=std::string::npos)continue;
      if(i++==iter){++iter;return File(disk,kv.first,false);}
    }
    return {};
  }
};
