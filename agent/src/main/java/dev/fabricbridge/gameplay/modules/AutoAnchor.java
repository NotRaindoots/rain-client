package dev.fabricbridge.gameplay.modules;
import dev.fabricbridge.gameplay.*;
import java.util.ArrayList;
import java.util.List;
import java.util.Optional;
import java.util.random.RandomGenerator;
import static dev.fabricbridge.gameplay.GameAccess.*;

public final class AutoAnchor extends GameModule {
    private enum Phase { FIND_TARGET, SELECT_POSITION, PLACE_ANCHOR, OPTIONAL_COVER, CHARGE, DETONATE, RESET }
    private Phase phase=Phase.FIND_TARGET;
    private final Deadline delay=new Deadline();
    private String targetId;
    private Cell anchor,cover;
    private String coverItem;
    private boolean requireCover,waiting;
    private int attempts;
    private long sentAt,attemptStarted,retryAt;
    public AutoAnchor(GameAccess g,InventoryCoordinator i,RandomGenerator r){super("auto-anchor",g,i,r);}
    @Override public void cleanup(){super.cleanup();phase=Phase.FIND_TARGET;targetId=null;anchor=null;cover=null;waiting=false;attempts=0;delay.clear();retryAt=0;}
    @Override public void interrupted(){
        // The world action ledger survives interruption; abandon the stale sequence and rescan.
        cleanup();retryAt=game.now()+250;
    }
    private void reset(){inventory.release(id,settings.bool("auto-anchor-swap-back"));phase=Phase.RESET;waiting=false;retryAt=game.now()+250;}
    private void enter(Phase next,String timing){phase=next;waiting=false;attempts=0;delay.clear();if(timing!=null)delay.range(game.now(),settings,timing,random);}
    private boolean safe(Player target){return ExplosionDamage.evaluate(game,settings,id,target,anchor.center(),5,anchor)!=null;}
    private boolean confirmedAnchor(){Block b=game.block(anchor);return b.confirmed() && b.is("respawn_anchor");}
    private boolean confirmedCover(){Block b=game.block(cover);return b.confirmed() && b.is(coverItem);}
    private Cell coverFor(Cell cell){
        Cell self=Cell.at(game.self().position());int dx=Integer.compare(self.x(),cell.x()),dz=Integer.compare(self.z(),cell.z());
        Cell[] choices={cell.offset(dx,0,0),cell.offset(0,0,dz),cell.offset(dx,0,dz),cell.offset(0,1,0)};
        for(Cell c:choices){
            if(c.equals(cell))continue;
            Block b=game.block(c);
            if(b.confirmed() && b.is(coverItem))return c;
            if(game.placement(c,coverItem,cell,game.blockReach()).isPresent())return c;
        }
        return null;
    }
    private boolean send(String item,Optional<Hit> hit,String key){
        if(hit.isEmpty() || attempts>=2 || !inventory.available(key)){return false;}
        int slot=inventory.hotbar(item);if(slot<0 || !inventory.select(id,slot) || !game.stack(game.selectedSlot()).is(item))return false;
        if(!inventory.action(id))return false;
        if(game.use(hit.get())){waiting=true;sentAt=game.now();attempts++;inventory.sent(key,1500);return true;}
        attempts++;return false;
    }
    private boolean await(){
        if(!waiting)return false;
        if(game.now()-sentAt<1500)return true;
        waiting=false;if(attempts>=2)reset();return true;
    }
    @Override public void update(){
        if(!game.anchorsExplode() || !game.inventorySafe()){cleanup();return;}
        if(phase==Phase.RESET){if(game.now()<retryAt)return;enter(Phase.FIND_TARGET,null);anchor=null;cover=null;}
        if(phase==Phase.FIND_TARGET){
            if(game.now()<retryAt)return;
            Player target=Targeting.select(game,settings.number("auto-anchor-target-range"));if(target==null)return;
            targetId=target.id();attemptStarted=game.now();enter(Phase.SELECT_POSITION,null);return;
        }
        Player target=Targeting.byId(game,targetId);
        if(!Targeting.valid(game,target,settings.number("auto-anchor-target-range")) || game.now()-attemptStarted>7000){reset();return;}
        if(phase==Phase.SELECT_POSITION){
            requireCover=settings.bool("auto-anchor-safe-anchor");coverItem=settings.index("auto-anchor-safe-block")==0?"glowstone":"obsidian";
            double best=-Double.MAX_VALUE;Cell bestAnchor=null,bestCover=null;
            for(Cell c:Targeting.candidates(target)){
                if(!game.anchorsExplode(c))continue;
                if(!inventory.available("anchor:"+c))continue;
                Block b=game.block(c);boolean existing=b.confirmed() && b.is("respawn_anchor");
                if(settings.bool("auto-anchor-only-existing") && !existing)continue;
                if(existing?game.blockInteraction(c,game.blockReach()).isEmpty():game.placement(c,"respawn_anchor",null,game.blockReach()).isEmpty())continue;
                ExplosionDamage.Evaluation damage=ExplosionDamage.evaluate(game,settings,id,target,c.center(),5,c);if(damage==null)continue;
                Cell candidateCover=requireCover?coverFor(c):null;if(requireCover && candidateCover==null)continue;
                if(damage.score()>best){best=damage.score();bestAnchor=c;bestCover=candidateCover;}
            }
            if(bestAnchor==null){reset();return;}anchor=bestAnchor;cover=bestCover;
            enter(confirmedAnchor()?Phase.OPTIONAL_COVER:Phase.PLACE_ANCHOR,"auto-anchor-place-delay");return;
        }
        if(!game.anchorsExplode(anchor) || requireCover!=settings.bool("auto-anchor-safe-anchor") || !coverItem.equals(settings.index("auto-anchor-safe-block")==0?"glowstone":"obsidian")){reset();return;}
        if(!inventory.acquire(id,10))return;
        if(!delay.ready(game.now()))return;
        switch(phase){
            case PLACE_ANCHOR -> {
                if(confirmedAnchor()){enter(Phase.OPTIONAL_COVER,"auto-anchor-place-delay");return;}
                if(await())return;
                if(settings.bool("auto-anchor-only-existing") || !safe(target)){reset();return;}
                Optional<Hit> hit=game.placement(anchor,"respawn_anchor",null,game.blockReach());
                if(hit.isEmpty() || inventory.hotbar("respawn_anchor")<0){reset();return;}
                send("respawn_anchor",hit,"anchor:"+anchor);
            }
            case OPTIONAL_COVER -> {
                if(!confirmedAnchor()){reset();return;}
                if(!requireCover || confirmedCover()){enter(Phase.CHARGE,"auto-anchor-charge-delay");return;}
                if(await())return;
                Optional<Hit> hit=game.placement(cover,coverItem,anchor,game.blockReach());
                if(hit.isEmpty() || inventory.hotbar(coverItem)<0){reset();return;}
                send(coverItem,hit,"cover:"+cover);
            }
            case CHARGE -> {
                if(waiting && !game.block(anchor).confirmed()){await();return;}
                if(!confirmedAnchor() || (requireCover && !confirmedCover())){reset();return;}
                if(game.block(anchor).charges()>0){enter(Phase.DETONATE,"auto-anchor-detonate-delay");return;}
                if(await())return;
                if(!safe(target) || inventory.hotbar("glowstone")<0){reset();return;}
                send("glowstone",game.blockInteraction(anchor,game.blockReach()),"charge:"+anchor);
            }
            case DETONATE -> {
                Block b=game.block(anchor);
                if(waiting){if(b.confirmed() && !b.is("respawn_anchor")){reset();return;}if(await())return;}
                if(!confirmedAnchor() || b.charges()==0 || (requireCover && !confirmedCover()) || !safe(target)){reset();return;}
                // A sword has no block-use action; unlike glowstone it cannot recharge the anchor.
                int slot=-1;for(int i=0;i<9;i++)if(game.stack(i).empty() || game.stack(i).item().endsWith("_sword") || game.stack(i).is("totem_of_undying")){slot=i;break;}
                if(slot<0 || game.stack(40).is("glowstone") || !inventory.select(id,slot)){reset();return;}
                Optional<Hit> hit=game.blockInteraction(anchor,game.blockReach());
                if(hit.isEmpty()){reset();return;}
                if(inventory.available("detonate:"+anchor) && inventory.action(id) && game.use(hit.get())){
                    waiting=true;sentAt=game.now();attempts++;inventory.sent("detonate:"+anchor,1500);inventory.sent("anchor:"+anchor,2000);
                }
            }
            default -> {}
        }
    }
    @Override public List<Mark> preview(){
        if(settings==null || !settings.bool("auto-anchor-render") || anchor==null || phase==Phase.RESET)return List.of();
        List<Mark> marks=new ArrayList<>();marks.add(new Mark(Box.block(anchor),settings.color("auto-anchor-anchor-color")));
        if(requireCover && cover!=null)marks.add(new Mark(Box.block(cover),settings.color("auto-anchor-safe-color")));
        Player target=Targeting.byId(game,targetId);if(target!=null)marks.add(new Mark(target.box(),settings.color("auto-anchor-target-color")));return marks;
    }
}
