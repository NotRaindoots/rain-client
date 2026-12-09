#pragma once
#include "core/module.h"
#include "core/friends.h"
#include "core/keys.h"
#include <atomic>

namespace drip {
struct UiSnapshot { bool obsRecording = false; std::vector<std::string> playerNames; };
// Native metadata/configuration authority; gameplay dispatch runs only on client ticks.
class Client {
public:
    static Client& get();
    void init();
    void shutdown();
    void frame();
    ModuleManager& mm() { return modules_; }
    // Presentation-only values for the original settings widgets; never registered as a module.
    Module& preferences() { return preferences_; }
    const UiSnapshot& snap() const { return snapshot_; }
    std::atomic<bool> menuOpen{true}, hudEditing{false}, menuBackdropControl{false};
    std::atomic<bool> selfDestructAvailable{true}, selfDestructRequested{false};
    std::atomic<uint64_t> keySeq{0};
    std::atomic<int> lastKey{0};
    int menuKey=keys::K_RIGHT_SHIFT, fps=0;
    std::string currentConfig="default";
    void setMenuOpen(bool open) { menuOpen=open; }
    void requestSelfDestruct() { selfDestructRequested=true; }
    void handleKey(int key,bool down);
    void clearKeys() { keys_.fill(false); }
    void setModuleEnabled(Module* module,bool enabled);
    void saveConfig(const std::string& name);
    bool loadConfig(const std::string& name);
    bool deleteConfig(const std::string& name);
    std::vector<std::string> listConfigs();
    void scheduleSave() { saveAt_=nowMs()+500; }
private:
    ModuleManager modules_;
    Module preferences_{"ui-preferences","GUI preferences","Presentation only",Category::Options,nullptr,{
        Setting::Enum("options-menu-layout","Menu Layout",{"Sidebar","ClickGUI","Panel"},0),
        Setting::Float("options-gui-hue","GUI Theme",292,0,360,1,0),
        Setting::Enum("options-menu-background","Background",{"Black","Blur","See Through"},0),
        Setting::Float("options-menu-blur","Blur Strength",6,1,20,1,0)}};
    UiSnapshot snapshot_;
    std::array<bool,512> keys_{};
    uint64_t saveAt_=0;
};
inline Client& client() { return Client::get(); }
}
