#pragma once
#include "core/module.h"
namespace drip {
inline Setting amount(const char* id,const char* label,float value,float low,float high,const char* unit,const char* tooltip){
  auto s=Setting::Float(id,label,value,low,high,1,0,tooltip);s.unit=unit;return s;
}
inline void delayPair(std::vector<Setting>& settings,const std::string& id,const char* label,float low,float high){
  settings.push_back(amount((id+"-min").c_str(),(std::string(label)+" Min").c_str(),low,0,500,"ms","Minimum delay; sampled once per action."));
  settings.push_back(amount((id+"-max").c_str(),(std::string(label)+" Max").c_str(),high,0,500,"ms","Maximum delay; sampled once per action."));
}
}
