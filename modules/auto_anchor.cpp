#include "modules/definitions.h"
namespace drip {
void registerAutoAnchor(ModuleManager& mm){
  std::vector<Setting> s{
    amount("auto-anchor-target-range","Target Range",10,1,16,"blocks","Select enemies within this distance; interaction reach is checked separately."),
    amount("auto-anchor-min-damage","Minimum Target Damage",6,0,36,"HP","Minimum predicted damage after armor and effects."),
    amount("auto-anchor-max-self-damage","Maximum Self Damage",10,0,36,"HP","Maximum predicted self damage before absorption."),
    Setting::Bool("auto-anchor-anti-suicide","Prevent Lethal Self Damage",true,"Reject damage that reaches health plus absorption."),
    Setting::Bool("auto-anchor-safe-anchor","Safe Cover",true,"Require a confirmed cover block before charging and detonation."),
    Setting::Enum("auto-anchor-safe-block","Cover Block",{"Glowstone","Obsidian"},0,"Block placed between the anchor and the local player."),
    Setting::Bool("auto-anchor-swap-back","Swap Back",true,"Restore the selected hotbar slot after a sequence, unless you change it."),
    Setting::Bool("auto-anchor-only-existing","Only Existing Anchors",false,"Charge and detonate existing anchors without placing new ones."),
    Setting::Bool("auto-anchor-render","Render Preview",true,"Outline the selected anchor, cover and enemy in the native overlay."),
    Setting::Color("auto-anchor-anchor-color","Anchor Color",0xFFFF5A3C,"Anchor outline color."),
    Setting::Color("auto-anchor-safe-color","Cover Color",0xFFFFDC5A,"Cover outline color."),
    Setting::Color("auto-anchor-target-color","Target Color",0xFFFF5050,"Enemy outline color.")};
  delayPair(s,"auto-anchor-place-delay","Place Delay",0,40);delayPair(s,"auto-anchor-charge-delay","Charge Delay",20,60);delayPair(s,"auto-anchor-detonate-delay","Detonate Delay",20,60);
  mm.add(Module("auto-anchor","AutoAnchor","Places, covers, charges and detonates damage-checked anchors.",Category::Combat,std::make_unique<Behavior>(),std::move(s)));
}
}
