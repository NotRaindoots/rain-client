#include "modules/definitions.h"
namespace drip {
void registerAutoCrystal(ModuleManager& mm){
  std::vector<Setting> s{
    Setting::Bool("auto-crystal-place","Place",true,"Place crystals on valid bases."),Setting::Bool("auto-crystal-break","Break",true,"Attack suitable existing crystals once per confirmed entity."),
    amount("auto-crystal-target-range","Target Range",10,1,16,"blocks","Enemy selection distance, independent of interaction reach."),
    amount("auto-crystal-place-range","Place Range",4.5f,1,4.5f,"blocks","Also capped by the player's current block interaction attribute."),
    amount("auto-crystal-break-range","Break Range",3,1,3,"blocks","Also capped by the player's current entity interaction attribute."),
    amount("auto-crystal-min-damage","Minimum Target Damage",6,0,36,"HP","Minimum predicted damage after armor and effects."),
    amount("auto-crystal-max-self-damage","Maximum Self Damage",10,0,36,"HP","Maximum predicted damage to the local player before absorption."),
    Setting::Bool("auto-crystal-anti-suicide","Prevent Lethal Self Damage",true,"Reject damage that reaches health plus absorption."),
    Setting::Bool("auto-crystal-in-air","Allow While Airborne",false,"Allow both placement and breaking while off the ground."),
    Setting::Bool("auto-crystal-damage-tick","Respect Damage Timing",false,"Wait while the target is in its damage immunity window."),
    Setting::Bool("auto-crystal-pause-on-kill","Pause On Target Death",false,"Pause for 750 ms once after the selected target dies."),
    Setting::Bool("auto-crystal-switch","Auto Switch to Crystals",false,"Allow selecting crystals from the hotbar for placement."),
    Setting::Bool("auto-crystal-swap-back","Swap Back",true,"Restore the selected slot after a placement unless you change it."),
    Setting::Bool("auto-crystal-render","Render Targeted Crystal",true,"Outline only the crystal or placement currently selected."),
    Setting::Color("auto-crystal-color","Outline Color",0xFF8376FC,"Selected crystal outline color.")};
  for(auto& v:s)if(v.id=="auto-crystal-place-range" || v.id=="auto-crystal-break-range"){v.decimals=1;v.step=.1f;}
  delayPair(s,"auto-crystal-delay","Action Delay",30,130);
  mm.add(Module("auto-crystal","AutoCrystal","Places and attacks crystals using shared damage and inventory services.",Category::Combat,std::make_unique<Behavior>(),std::move(s)));
}
}
