#pragma once
#include "FS.h"
#include <functional>
struct EspUsbHostDeviceInfo{};
class EspUsbHost{
public:
  std::function<void(const EspUsbHostDeviceInfo&)> attach,detach;
  void onDeviceConnected(decltype(attach) f){attach=f;}
  void onDeviceDisconnected(decltype(detach) f){detach=f;}
  bool begin(){return true;}
  const char *lastErrorName(){return "error";}
};
class EspUsbHostMscFS{
public:
  Disk disk{{"/",std::make_shared<Node>(Node{true,""})}};
  bool attached=false,on=false,mismatch=false,stuckEnd=false;
  bool begin(EspUsbHost&,const char*){on=attached;return mismatch?!on:on;}
  bool mounted(){return on;}
  void end(){if(!stuckEnd)on=false;}
  bool exists(const char *p){return on && disk.count(p);}
  std::string parent(const std::string&p){auto i=p.rfind('/');return i==0?"/":p.substr(0,i);}
  File open(const char *p,const char *mode){
    if(!on)return {};
    bool write=strcmp(mode,FILE_READ)!=0;
    if(!disk.count(p)){
      if(!write||!disk.count(parent(p))||!disk[parent(p)]->dir)return {};
      disk[p]=std::make_shared<Node>();
    }
    if(!strcmp(mode,FILE_WRITE)&&!disk[p]->dir)disk[p]->data.clear();
    return File(&disk,p,write);
  }
  bool mkdir(const char*p){if(!on||disk.count(p)||!disk.count(parent(p))||!disk[parent(p)]->dir)return false;disk[p]=std::make_shared<Node>(Node{true,""});return true;}
  bool rmdir(const char*p){if(!exists(p)||!disk[p]->dir)return false;for(auto&kv:disk)if(parent(kv.first)==p)return false;return disk.erase(p);}
  bool remove(const char*p){return exists(p)&&!disk[p]->dir&&disk.erase(p);}
  bool rename(const char*a,const char*b){if(!exists(a)||exists(b)||!exists(parent(b).c_str()))return false;disk[b]=disk[a];disk.erase(a);return true;}
};
