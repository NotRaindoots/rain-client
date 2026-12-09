#include "core/client.h"
#include <iostream>
#include <set>
using namespace drip;
namespace {
void check(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
struct Sink:RuntimeSink {
    std::vector<std::pair<std::string,int>> calls;
    nlohmann::json config;
    void dispatch(const std::string& id,int phase,const nlohmann::json& values)override{calls.push_back({id,phase});config=values;}
};
}
int main(){
 try{
    auto& c=client();c.init();auto& mm=c.mm();
    check(mm.modules.size()==3,"Expected exactly three modules.");
    std::set<std::string> allIds;
    for(const auto& m:mm.modules){check(!m->enabled,"Modules must default to disabled.");check(!m->desc.empty() && m->behavior && !m->bindKey,"Module metadata or behavior missing.");
        for(const auto& s:m->settings){check(allIds.insert(s.id).second,"Setting IDs must be globally unique.");check(!s.tooltip.empty() && !s.defaultValue.is_null(),"Missing setting documentation/default.");}}
    auto* totem=mm.byId("auto-totem");auto* anchor=mm.byId("auto-anchor");auto* crystal=mm.byId("auto-crystal");
    check(totem && anchor && crystal,"Stable module IDs missing.");check(totem->category==Category::Utility && anchor->category==Category::Combat && crystal->category==Category::Combat,"Incorrect categories.");
    check(totem->fval("auto-totem-delay")==78 && totem->fval("auto-totem-health")==5 && totem->fval("auto-totem-recovery-health")==16,"Totem defaults differ.");
    check(keys::vkToGlfw(VK_SHIFT,0x36LL<<16)==keys::K_RIGHT_SHIFT,"Right shift translation failed.");
    c.handleKey(c.menuKey,true);c.handleKey(c.menuKey,true);check(!c.menuOpen,"Key repeat toggled menu.");c.handleKey(c.menuKey,false);
    totem->bindKey=keys::K_A;c.handleKey(keys::K_A,true);c.handleKey(keys::K_A,true);check(totem->enabled,"Keybind did not target AutoTotem.");check(!anchor->enabled && !crystal->enabled,"Keybind toggled a different module.");c.handleKey(keys::K_A,false);
    Sink sink;mm.update(sink);check(sink.calls.size()==2 && sink.calls[0]==std::make_pair(std::string("auto-totem"),0) && sink.calls[1].second==2,"Enable/update lifecycle failed.");
    c.setModuleEnabled(totem,false);mm.update(sink);check(sink.calls.back().second==1,"Disable lifecycle failed.");
    c.setModuleEnabled(anchor,true);c.setModuleEnabled(crystal,true);c.setModuleEnabled(totem,true);sink.calls.clear();mm.update(sink);check(sink.calls[0].first=="auto-totem","Totem must dispatch first.");
    totem->find("auto-totem-delay")->fromJson(9999);check(totem->fval("auto-totem-delay")==500,"Delay clamp failed.");
    totem->find("auto-totem-health")->fromJson(19);totem->find("auto-totem-recovery-health")->fromJson(3);validateModuleSettings(*totem);check(totem->fval("auto-totem-recovery-health")==20,"Recovery hysteresis validation failed.");
    totem->find("auto-totem-mode")->fromJson(1);totem->find("auto-totem-mode")->fromJson(100);check(totem->ival("auto-totem-mode")==1,"Invalid enum accepted.");
    totem->find("auto-totem-wait-when-shielding")->fromJson("false");check(totem->bval("auto-totem-wait-when-shielding"),"String accepted as bool.");
    crystal->find("auto-crystal-color")->fromJson(0xFFAABBCCu);check(crystal->cval("auto-crystal-color")==0xFFAABBCCu,"Color conversion failed.");
    anchor->find("auto-anchor-place-delay-min")->f=400;anchor->find("auto-anchor-place-delay-max")->f=10;validateModuleSettings(*anchor);check(anchor->fval("auto-anchor-place-delay-min")==10 && anchor->fval("auto-anchor-place-delay-max")==400,"Range ordering failed.");
    c.saveConfig("module-runtime-test");totem->find("auto-totem-delay")->f=0;totem->bindKey=0;c.setModuleEnabled(totem,false);check(c.loadConfig("module-runtime-test"),"Profile reload failed.");check(totem->enabled && totem->fval("auto-totem-delay")==500 && totem->bindKey==keys::K_A,"Module profile round trip failed.");
    nlohmann::json schema=nlohmann::json::object();for(auto& m:mm.modules)for(auto& s:m->settings){nlohmann::json j;s.toJson(j);schema[m->id][s.id]=s.defaultValue;}
    writeFile(dataDir()/L"module-defaults.json",schema.dump(2));
    writeFile(dataDir()/L"profiles"/L"legacy.json",R"({"moduleCount":0,"menuKey":344,"ui":{"options-gui-hue":140}})");check(c.loadConfig("legacy") && mm.modules.size()==3 && c.preferences().fval("options-gui-hue")==140,"Legacy UI profile failed.");
    mm.cleanup(sink);check(!totem->active && !anchor->active && !crystal->active && sink.calls.back().second==3,"Unload cleanup failed.");
    c.shutdown();std::cout<<"Three-module registry, lifecycle, ID routing, typed validation, profiles and legacy loading passed.\n";return 0;
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
