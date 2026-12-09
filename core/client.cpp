#include "core/client.h"
#include "imgui.h"
#include <stdexcept>

namespace rain {
FriendList friends;
namespace {
fs::path profile(const std::string& name) {
    if(name.empty() || name.size()>64 || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-")!=std::string::npos)
        throw std::runtime_error("Profile names may contain letters, numbers, spaces, underscores and hyphens.");
    return dataDir()/L"profiles"/fs::u8path(name+".json");
}
}
Client& Client::get() { static Client value; return value; }
void Client::init() { modules_.modules.clear(); register_builtin_modules(modules_); keys_.fill(false); selfDestructRequested=false; menuOpen=true; friends.load(); loadConfig(currentConfig); }
void Client::shutdown() { saveConfig(currentConfig); friends.save(); menuOpen=false; keys_.fill(false); }
void Client::frame() {
    fps=static_cast<int>(ImGui::GetIO().Framerate);
    if(saveAt_ && nowMs()>=saveAt_) { saveAt_=0; saveConfig(currentConfig); }
}
void Client::handleKey(int key,bool down) {
    if(key<=0 || key>=static_cast<int>(keys_.size())) return;
    const bool fresh=down && !keys_[key]; keys_[key]=down;
    if(fresh) {
        lastKey=key; keySeq++;
        if(key==menuKey)menuOpen=!menuOpen.load();
        else if(!menuOpen.load())for(auto& m:modules_.modules)if(m->bindKey==key)setModuleEnabled(m.get(),!m->enabled.load());
    }
}
void Client::setModuleEnabled(Module* m,bool enabled){
    if(!m)return;std::lock_guard<std::recursive_mutex> lock(modules_.mtx);
    m->setEnabled(enabled);if(modules_.onToggled)modules_.onToggled(m);scheduleSave();
}
void Client::saveConfig(const std::string& name) {
    std::lock_guard<std::recursive_mutex> lock(modules_.mtx);
    nlohmann::json value={{"schemaVersion",2},{"menuKey",menuKey},{"moduleCount",modules_.modules.size()},{"modules",nlohmann::json::object()}};
    for(const auto& setting:preferences_.settings)value["ui"][setting.id]=setting.type==SettingType::Float?nlohmann::json(setting.f):nlohmann::json(setting.i);
    for(auto& m:modules_.modules){
        validateModuleSettings(*m);auto& saved=value["modules"][m->id];saved={{"enabled",m->enabled.load()},{"keybind",m->bindKey},{"favorite",m->favorite},{"settings",nlohmann::json::object()}};
        for(const auto& setting:m->settings){nlohmann::json j;setting.toJson(j);saved["settings"][setting.id]=j["value"];}
    }
    writeFile(profile(name),value.dump(2));
}
bool Client::loadConfig(const std::string& name) {
    std::lock_guard<std::recursive_mutex> lock(modules_.mtx);
    try {
        const auto text=readFile(profile(name)); if(text.empty()) return false;
        const auto value=nlohmann::json::parse(text);
        if(value.contains("menuKey") && value["menuKey"].is_number_integer()){
            const auto key=value["menuKey"].get<int64_t>();if(key>0 && key<512)menuKey=static_cast<int>(key);
        }
        if(value.contains("ui") && value["ui"].is_object())for(auto& setting:preferences_.settings){
            if(!value["ui"].contains(setting.id))continue;const auto& candidate=value["ui"][setting.id];
            if(setting.type==SettingType::Float && candidate.is_number()){float number=candidate.get<float>();if(std::isfinite(number))setting.f=std::clamp(number,setting.min,setting.max);}
            else if(setting.type==SettingType::Enum && candidate.is_number_integer()){int index=candidate.get<int>();if(index>=0 && index<static_cast<int>(setting.options.size()))setting.i=index;}
        }
        if(value.contains("modules") && value["modules"].is_object())for(auto& m:modules_.modules){
            const auto found=value["modules"].find(m->id);if(found==value["modules"].end() || !found->is_object())continue;
            const auto& saved=*found;
            if(saved.contains("enabled") && saved["enabled"].is_boolean())m->setEnabled(saved["enabled"].get<bool>());
            if(saved.contains("keybind") && saved["keybind"].is_number_integer()){auto k=saved["keybind"].get<int64_t>();if(k>=0 && k<512)m->bindKey=static_cast<int>(k);}
            if(saved.contains("favorite") && saved["favorite"].is_boolean())m->favorite=saved["favorite"].get<bool>();
            if(saved.contains("settings") && saved["settings"].is_object())for(auto& setting:m->settings){const auto v=saved["settings"].find(setting.id);if(v!=saved["settings"].end())setting.fromJson(*v);}
            validateModuleSettings(*m);
        }
        currentConfig=name; return true;
    } catch(const std::exception&) { return false; }
}
bool Client::deleteConfig(const std::string& name) { if(name==currentConfig) return false; std::error_code error; return fs::remove(profile(name),error); }
std::vector<std::string> Client::listConfigs() {
    std::vector<std::string> result; const auto path=dataDir()/L"profiles"; fs::create_directories(path);
    for(const auto& file:fs::directory_iterator(path)) if(file.is_regular_file() && file.path().extension()==L".json") result.push_back(file.path().stem().u8string());
    std::sort(result.begin(),result.end()); return result;
}
void FriendList::load() { std::lock_guard<std::mutex> lock(mtx); names.clear(); std::ifstream file(dataDir()/L"friends.txt"); std::string line; while(std::getline(file,line)) if(!trim(line).empty()) names.push_back(trim(line)); }
void FriendList::save() const { std::lock_guard<std::mutex> lock(mtx); std::string text; for(const auto& name:names) text+=name+"\n"; writeFile(dataDir()/L"friends.txt",text); }
}
