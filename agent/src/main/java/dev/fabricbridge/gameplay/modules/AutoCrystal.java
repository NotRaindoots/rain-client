package dev.fabricbridge.gameplay.modules;
import dev.fabricbridge.gameplay.*;
import java.util.HashSet;
import java.util.List;
import java.util.Optional;
import java.util.Set;
import java.util.random.RandomGenerator;
import static dev.fabricbridge.gameplay.GameAccess.*;

public final class AutoCrystal extends GameModule {
    private final Deadline delay=new Deadline();
    private final Set<String> attacked=new HashSet<>();
    private String targetId,pendingAttack;
    private Cell pendingBase;
    private long sentAt,pauseUntil;
    private Mark mark;
    public AutoCrystal(GameAccess g,InventoryCoordinator i,RandomGenerator r){super("auto-crystal",g,i,r);}
    @Override public void cleanup(){super.cleanup();delay.clear();attacked.clear();targetId=null;pendingAttack=null;pendingBase=null;mark=null;pauseUntil=0;}
    @Override public void interrupted(){inventory.release(id,true);mark=null;/* Preserve sent requests until confirmed or timed out. */}
    private void finished(){inventory.release(id,settings.bool("auto-crystal-swap-back"));delay.range(game.now(),settings,"auto-crystal-delay",random);}
    @Override public void update(){
        mark=null;
        Set<String> present=new HashSet<>();for(Crystal c:game.crystals())present.add(c.id());attacked.retainAll(present);
        Player previous=targetId==null?null:Targeting.byId(game,targetId);
        if(previous!=null && !previous.alive()){
            if(settings.bool("auto-crystal-pause-on-kill"))pauseUntil=game.now()+750;
            targetId=null;
        }
        // Do not let finding another target retrigger a pause for a persistent corpse.
        if(game.now()<pauseUntil){inventory.release(id,true);return;}
        if(pendingAttack!=null){
            for(Crystal c:game.crystals())if(c.id().equals(pendingAttack))mark=new Mark(c.box(),settings.color("auto-crystal-color"));
            if(present.contains(pendingAttack) && game.now()-sentAt<1500)return;
            pendingAttack=null;finished();return;
        }
        if(pendingBase!=null){
            mark=new Mark(new Box(pendingBase.x(),pendingBase.y()+1,pendingBase.z(),pendingBase.x()+1,pendingBase.y()+3,pendingBase.z()+1),settings.color("auto-crystal-color"));
            Cell expected=pendingBase.offset(0,1,0);
            boolean confirmed=game.crystals().stream().anyMatch(c->Cell.at(c.position()).equals(expected));
            if(!confirmed && game.now()-sentAt<1500)return;
            pendingBase=null;finished();return;
        }
        if(!game.inventorySafe() || (!settings.bool("auto-crystal-in-air") && !game.onGround())){inventory.release(id,true);return;}
        Player target=Targeting.select(game,settings.number("auto-crystal-target-range"));if(target==null){targetId=null;inventory.release(id,true);return;}targetId=target.id();
        if(settings.bool("auto-crystal-damage-tick") && target.immunityTicks()>0)return;
        if(!delay.armed())delay.range(game.now(),settings,"auto-crystal-delay",random);
        if(!delay.ready(game.now()) || !inventory.acquire(id,10))return;
        double breakRange=Math.min(game.entityReach(),settings.number("auto-crystal-break-range"));
        Crystal bestCrystal=null;double best=-Double.MAX_VALUE;
        if(settings.bool("auto-crystal-break"))for(Crystal c:game.crystals()){
            if(attacked.contains(c.id()) || !game.canAttack(c,breakRange))continue;
            ExplosionDamage.Evaluation d=ExplosionDamage.evaluate(game,settings,id,target,c.position(),6,null);
            if(d!=null && d.score()>best){best=d.score();bestCrystal=c;}
        }
        if(bestCrystal!=null){
            mark=new Mark(bestCrystal.box(),settings.color("auto-crystal-color"));
            if(ExplosionDamage.evaluate(game,settings,id,target,bestCrystal.position(),6,null)==null || !game.canAttack(bestCrystal,breakRange))return;
            if(inventory.action(id) && game.attack(bestCrystal)){attacked.add(bestCrystal.id());pendingAttack=bestCrystal.id();sentAt=game.now();inventory.release(id,settings.bool("auto-crystal-swap-back"));}return;
        }
        if(!settings.bool("auto-crystal-place")){inventory.release(id,true);return;}
        int slot=game.selectedSlot();
        if(!game.stack(slot).is("end_crystal")){
            if(!settings.bool("auto-crystal-switch")){inventory.release(id,true);return;}
            slot=inventory.hotbar("end_crystal");if(slot<0){inventory.release(id,true);return;}
        }
        double range=Math.min(game.blockReach(),settings.number("auto-crystal-place-range"));Cell chosen=null;best=-Double.MAX_VALUE;
        for(Cell c:Targeting.candidates(target)){
            if(!inventory.available("crystal:"+c) || game.crystalPlacement(c,range).isEmpty())continue;
            Vec center=new Vec(c.x()+.5,c.y()+1,c.z()+.5);
            ExplosionDamage.Evaluation d=ExplosionDamage.evaluate(game,settings,id,target,center,6,null);
            if(d!=null && d.score()>best){chosen=c;best=d.score();}
        }
        if(chosen==null){inventory.release(id,true);return;}
        mark=new Mark(new Box(chosen.x(),chosen.y()+1,chosen.z(),chosen.x()+1,chosen.y()+3,chosen.z()+1),settings.color("auto-crystal-color"));
        Optional<Hit> hit=game.crystalPlacement(chosen,range);
        if(hit.isEmpty() || ExplosionDamage.evaluate(game,settings,id,target,new Vec(chosen.x()+.5,chosen.y()+1,chosen.z()+.5),6,null)==null)return;
        if(!inventory.select(id,slot) || !game.stack(slot).is("end_crystal"))return;
        if(inventory.action(id) && game.use(hit.get())){
            pendingBase=chosen;sentAt=game.now();inventory.sent("crystal:"+chosen,1800);inventory.release(id,settings.bool("auto-crystal-swap-back"));
        }
    }
    @Override public List<Mark> preview(){return settings!=null && settings.bool("auto-crystal-render") && mark!=null?List.of(mark):List.of();}
}
