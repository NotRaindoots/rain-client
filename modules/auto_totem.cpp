#include "modules/definitions.h"
namespace rain {
void registerAutoTotem(ModuleManager& mm){
  std::vector<Setting> settings{
    Setting::Enum("auto-totem-mode","Mode",{"Always","Low Health"},0,"Always keeps a totem equipped; Low Health equips at the health threshold."),
    amount("auto-totem-health","Health Threshold",5,1,19,"HP","Equip at or below this health, excluding absorption."),
    amount("auto-totem-delay","Equip Delay",78,0,500,"ms","Wait before equipping or restoring. Client ticks quantize this delay."),
    Setting::Bool("auto-totem-wait-when-shielding","Wait While Shielding",true,"Wait for actual shield blocking to end."),
    Setting::Bool("auto-totem-switch-back","Switch Back",false,"Restore the saved offhand stack after health recovers, if still available."),
    amount("auto-totem-recovery-health","Recovery Threshold",16,2,20,"HP","Must exceed the equip threshold. Prevents repeated equip/restore cycles.")};
  for(auto& s:settings)if(s.id=="auto-totem-health" || s.id=="auto-totem-switch-back" || s.id=="auto-totem-recovery-health"){
    s.requiresId="auto-totem-mode";s.requiresValue=1;
  }
  mm.add(Module("auto-totem","AutoTotem","Equips an offhand totem with inventory revalidation and recovery hysteresis.",Category::Utility,std::make_unique<Behavior>(),std::move(settings)));
}
}
