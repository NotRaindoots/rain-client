package dev.fabricbridge.gameplay;
import java.util.HashMap;
import java.util.Map;
import java.util.function.Consumer;

/** A single ownership lease. Only AutoTotem may preempt; all actions are synchronous on a tick. */
public final class InventoryCoordinator {
    private final GameAccess game;
    private final Consumer<String> interrupted;
    private String owner;
    private int priority,original=-1,selected=-1;
    private long leaseAt;
    private boolean acted;
    private final Map<String,Long> worldActions=new HashMap<>();
    public InventoryCoordinator(GameAccess game,Consumer<String> interrupted){this.game=game;this.interrupted=interrupted;}
    public void beginTick(){
        acted=false;worldActions.entrySet().removeIf(e->e.getValue()<=game.now());
        if(owner!=null && selected>=0 && game.selectedSlot()!=selected){String previous=owner;forget();interrupted.accept(previous);}
        if(owner!=null && game.now()-leaseAt>1500){String previous=owner;release(previous,true);interrupted.accept(previous);}
    }
    public boolean acquire(String id,int rank){
        if(!game.inventorySafe())return false;
        if(id.equals(owner)){leaseAt=game.now();return true;}
        if(owner!=null){
            if(rank<=priority)return false;
            String previous=owner;release(previous,true);interrupted.accept(previous);
        }
        owner=id;priority=rank;leaseAt=game.now();return true;
    }
    public boolean owns(String id){return id.equals(owner);}
    public boolean select(String id,int slot){
        if(!owns(id) || !game.inventorySafe() || slot<0 || slot>8)return false;
        if(original<0){original=game.selectedSlot();selected=original;}
        if(game.selectedSlot()!=selected)return false;
        if(selected!=slot){game.selectSlot(slot);selected=slot;}
        return game.selectedSlot()==slot;
    }
    public boolean action(String id){if(!owns(id) || acted || !game.inventorySafe())return false;acted=true;return true;}
    public void release(String id,boolean restore){
        if(!owns(id))return;
        if(restore && original>=0 && game.ready() && game.inventorySafe() && game.selectedSlot()==selected && selected!=original)game.selectSlot(original);
        forget();
    }
    private void forget(){owner=null;priority=0;original=-1;selected=-1;}
    public void reset(){if(owner!=null)release(owner,true);worldActions.clear();acted=false;}
    public int find(String item){for(int i=0;i<36;i++)if(game.stack(i).is(item))return i;return -1;}
    public int hotbar(String item){for(int i=0;i<9;i++)if(game.stack(i).is(item))return i;return -1;}
    public int findStack(GameAccess.Stack expected){for(int i=0;i<36;i++)if(game.stack(i).equals(expected))return i;return -1;}
    public boolean available(String key){return !worldActions.containsKey(key);}
    public void sent(String key,long timeout){worldActions.put(key,game.now()+timeout);}
}
