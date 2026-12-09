package dev.fabricbridge.gameplay;
import java.util.List;
import java.util.random.RandomGenerator;
import static dev.fabricbridge.gameplay.GameAccess.*;

public abstract class GameModule {
    protected final String id;
    protected final GameAccess game;
    protected final InventoryCoordinator inventory;
    protected final RandomGenerator random;
    protected Settings settings;
    private boolean running;
    protected GameModule(String id,GameAccess game,InventoryCoordinator inventory,RandomGenerator random){this.id=id;this.game=game;this.inventory=inventory;this.random=random;}
    public final void dispatch(int phase,Settings config,boolean allowed){
        settings=config;
        if(phase==1 || phase==3 || !allowed){if(running)cleanup();running=false;return;}
        if(!running){onEnable();running=true;}
        if(phase==2)update();
    }
    protected void onEnable(){cleanup();}
    public final void suspend(){if(running)cleanup();running=false;}
    public void cleanup(){inventory.release(id,true);}
    public void interrupted(){cleanup();}
    public abstract void update();
    public List<Mark> preview(){return List.of();}
}
