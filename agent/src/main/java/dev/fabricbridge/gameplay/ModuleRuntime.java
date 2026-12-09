package dev.fabricbridge.gameplay;
import dev.fabricbridge.gameplay.modules.AutoTotem;
import dev.fabricbridge.gameplay.modules.AutoAnchor;
import dev.fabricbridge.gameplay.modules.AutoCrystal;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.random.RandomGenerator;

/** Native ModuleManager drives lifecycle and dispatch in priority order, once per client tick. */
public final class ModuleRuntime implements AutoCloseable {
    private final GameAccess game;
    private final InventoryCoordinator inventory;
    private final Map<String,GameModule> modules=new LinkedHashMap<>();
    private Object session;
    private boolean allowed;
    public ModuleRuntime(GameAccess game){this(game,RandomGenerator.getDefault());}
    public ModuleRuntime(GameAccess game,RandomGenerator random){
        this.game=game;inventory=new InventoryCoordinator(game,id->{GameModule m=modules.get(id);if(m!=null)m.interrupted();});
        modules.put("auto-totem",new AutoTotem(game,inventory,random));
        modules.put("auto-anchor",new AutoAnchor(game,inventory,random));
        modules.put("auto-crystal",new AutoCrystal(game,inventory,random));
    }
    public void beginTick(){
        boolean available=game.ready();Object next=game.session();
        if(!available || next!=session){for(GameModule m:modules.values())m.suspend();inventory.reset();}
        session=next;allowed=available && !game.paused();inventory.beginTick();
    }
    public void dispatch(String id,int phase,String json){
        GameModule module=modules.get(id);if(module==null)throw new IllegalArgumentException("No gameplay implementation for "+id);
        module.dispatch(phase,new Settings(json),allowed);
    }
    public List<GameAccess.Mark> preview(){
        if(!allowed)return List.of();List<GameAccess.Mark> result=new ArrayList<>();for(GameModule m:modules.values())result.addAll(m.preview());return result;
    }
    @Override public void close(){for(GameModule m:modules.values())m.suspend();inventory.reset();allowed=false;session=null;}
}
