#include "core/module.h"

namespace drip {
namespace {
nlohmann::json values(const Module& m) {
  nlohmann::json result=nlohmann::json::object();
  for(const auto& s:m.settings){nlohmann::json j;s.toJson(j);result[s.id]=j["value"];}
  return result;
}
}
void Setting::toJson(nlohmann::json& j) const {
  nlohmann::json value;
  switch(type){
    case SettingType::Bool:value=b;break;case SettingType::Float:value=f;break;
    case SettingType::Enum:value=i;break;case SettingType::Key:value=key;break;
    case SettingType::Color:value=color;break;case SettingType::Str:value=s;break;
  }
  j={{"id",id},{"label",label},{"tooltip",tooltip},{"type",static_cast<int>(type)},
     {"value",value},{"default",defaultValue},{"min",min},{"max",max},{"step",step},{"unit",unit},{"options",options}};
}
void Setting::fromJson(const nlohmann::json& input) {
  const auto& v=input.is_object() && input.contains("value")?input["value"]:input;
  try {
    switch(type){
      case SettingType::Bool:if(v.is_boolean())b=v.get<bool>();break;
      case SettingType::Float:if(v.is_number()){double n=v.get<double>();if(std::isfinite(n))f=static_cast<float>(std::clamp(n,static_cast<double>(min),static_cast<double>(max)));}break;
      case SettingType::Enum:if(v.is_number_integer()){auto n=v.get<int64_t>();if(n>=0 && n<static_cast<int64_t>(options.size()))i=static_cast<int>(n);}break;
      case SettingType::Key:if(v.is_number_integer()){auto n=v.get<int64_t>();if(n>=0 && n<512)key=static_cast<int>(n);}break;
      case SettingType::Color:if(v.is_number_integer()){auto n=v.get<int64_t>();if(n>=0 && n<=0xFFFFFFFFLL)color=static_cast<uint32_t>(n);}break;
      case SettingType::Str:if(v.is_string() && v.get_ref<const std::string&>().size()<=1024)s=v.get<std::string>();break;
    }
  }catch(const nlohmann::json::exception&){} // malformed individual values preserve the previous value
}
void validateModuleSettings(Module& m){
  for(auto& s:m.settings){nlohmann::json j;s.toJson(j);s.fromJson(j["value"]);}
  for(auto& s:m.settings)if(s.id.size()>4 && s.id.compare(s.id.size()-4,4,"-min")==0){
    auto* high=m.find((s.id.substr(0,s.id.size()-4)+"-max").c_str());if(high && s.f>high->f)std::swap(s.f,high->f);
  }
  if(m.id=="auto-totem"){
    auto* low=m.find("auto-totem-health");auto* high=m.find("auto-totem-recovery-health");
    low->f=std::clamp(low->f,1.f,19.f);high->f=std::clamp(high->f,low->f+1.f,20.f);
  }
}
void Module::setEnabled(bool on){enabled=on;}
void Behavior::onEnable(Module& m,RuntimeSink& r){r.dispatch(m.id,0,values(m));}
void Behavior::onDisable(Module& m,RuntimeSink& r){r.dispatch(m.id,1,values(m));}
void Behavior::update(Module& m,RuntimeSink& r){r.dispatch(m.id,2,values(m));}
void Behavior::cleanup(Module& m,RuntimeSink& r){r.dispatch(m.id,3,values(m));}
void ModuleManager::update(RuntimeSink& runtime){
  std::lock_guard<std::recursive_mutex> lock(mtx);
  for(auto& m:modules){
    validateModuleSettings(*m);
    if(!m->behavior)continue;
    if(m->active!=m->enabled.load()){
      if(m->enabled){m->behavior->onEnable(*m,runtime);m->active=true;}
      else {m->behavior->onDisable(*m,runtime);m->active=false;}
    }
    if(m->active)m->behavior->update(*m,runtime);
  }
}
void ModuleManager::cleanup(RuntimeSink& runtime){
  std::lock_guard<std::recursive_mutex> lock(mtx);
  for(auto& m:modules){if(m->behavior)m->behavior->cleanup(*m,runtime);m->active=false;}
}
void register_builtin_modules(ModuleManager& mm){registerAutoTotem(mm);registerAutoAnchor(mm);registerAutoCrystal(mm);}
void register_port_modules(ModuleManager&){}
}
