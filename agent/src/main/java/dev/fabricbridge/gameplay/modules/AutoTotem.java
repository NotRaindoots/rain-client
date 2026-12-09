package dev.fabricbridge.gameplay.modules;
import dev.fabricbridge.gameplay.*;
import java.util.random.RandomGenerator;
import static dev.fabricbridge.gameplay.GameAccess.*;

public final class AutoTotem extends GameModule {
    private enum Phase { IDLE, EQUIP_DELAY, RESTORE_DELAY, VERIFY }
    private Phase phase=Phase.IDLE;
    private final Deadline delay=new Deadline();
    private Stack previousOffhand,sourceBefore,offhandBefore;
    private int sourceSlot=-1,mode=-1;
    private boolean equippedByUs,lowHealthEpisode,restoring;
    private long sentAt;
    public AutoTotem(GameAccess g,InventoryCoordinator i,RandomGenerator r){super("auto-totem",g,i,r);}
    @Override public void cleanup(){
        super.cleanup();phase=Phase.IDLE;delay.clear();previousOffhand=null;sourceBefore=null;offhandBefore=null;
        sourceSlot=-1;equippedByUs=false;lowHealthEpisode=false;restoring=false;mode=-1;
    }
    private void cancelAction(){phase=Phase.IDLE;delay.clear();sourceSlot=-1;inventory.release(id,true);}
    @Override public void update(){
        if(mode!=settings.index("auto-totem-mode")){cleanup();mode=settings.index("auto-totem-mode");}
        if(!game.inventorySafe()){cancelAction();return;}
        if(phase==Phase.VERIFY){
            if(game.now()==sentAt)return;
            if(game.stack(40).equals(sourceBefore) && game.stack(sourceSlot).equals(offhandBefore)){
                if(restoring){equippedByUs=false;previousOffhand=null;}else{if(!equippedByUs)previousOffhand=offhandBefore;equippedByUs=true;}
                cancelAction();
            }else if(game.now()-sentAt>=1000)cancelAction();
            return;
        }
        if(settings.bool("auto-totem-wait-when-shielding") && game.blockingShield()){cancelAction();return;}
        if(equippedByUs && !game.stack(40).is("totem_of_undying") && !game.stack(40).empty()){
            // A manual replacement starts a new ownership episode. A consumed totem does not.
            equippedByUs=false;previousOffhand=null;
        }
        double health=game.self().health();
        if(health<=settings.number("auto-totem-health"))lowHealthEpisode=true;
        if(health>=settings.number("auto-totem-recovery-health"))lowHealthEpisode=false;
        boolean needTotem=mode==0 || lowHealthEpisode;
        boolean wantRestore=mode==1 && !lowHealthEpisode && health>=settings.number("auto-totem-recovery-health")
            && equippedByUs && settings.bool("auto-totem-switch-back") && (game.stack(40).is("totem_of_undying") || game.stack(40).empty());
        if(!needTotem && !wantRestore){cancelAction();return;}
        if(needTotem && game.stack(40).is("totem_of_undying")){cancelAction();return;}
        int slot=needTotem?inventory.find("totem_of_undying"):previousOffhand==null?-1:inventory.findStack(previousOffhand);
        if(slot<0){cancelAction();return;}
        Phase next=needTotem?Phase.EQUIP_DELAY:Phase.RESTORE_DELAY;
        if(phase!=next || sourceSlot!=slot || !game.stack(slot).equals(sourceBefore) || !game.stack(40).equals(offhandBefore)){
            cancelAction();phase=next;sourceSlot=slot;sourceBefore=game.stack(slot);offhandBefore=game.stack(40);
            restoring=!needTotem;delay.set(game.now(),settings.number("auto-totem-delay"));
        }
        if(!inventory.acquire(id,100) || !delay.ready(game.now()) || !inventory.action(id))return;
        if(game.swapOffhand(sourceSlot,sourceBefore,offhandBefore)){phase=Phase.VERIFY;sentAt=game.now();}
        else cancelAction();
    }
}
