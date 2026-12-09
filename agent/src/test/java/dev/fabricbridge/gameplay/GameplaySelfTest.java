package dev.fabricbridge.gameplay;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Optional;
import java.util.Random;
import java.util.Set;
import static dev.fabricbridge.gameplay.GameAccess.*;

/** Deterministic simulations of the real behavior classes; no Minecraft process is started. */
public final class GameplaySelfTest {
    private GameplaySelfTest(){}
    private static int checks;
    private static void check(boolean condition,String message){checks++;if(!condition)throw new AssertionError(message);}
    private static Stack item(String name){return new Stack("minecraft:"+name,1,"component data");}
    private static Player player(String id,double x,double health,double absorption,boolean alive,int immunity){
        return new Player(id,id,new Vec(x,64,0),new Box(x-.3,64,-.3,x+.3,65.8,.3),alive,false,false,health,absorption,0,0,0,0,immunity);
    }
    private static JsonObject config(String id){
        JsonObject s=new JsonObject();
        switch(id){
            case "auto-totem" -> {
                s.addProperty(id+"-mode",0);s.addProperty(id+"-health",5);s.addProperty(id+"-recovery-health",16);s.addProperty(id+"-delay",78);
                s.addProperty(id+"-wait-when-shielding",true);s.addProperty(id+"-switch-back",false);
            }
            case "auto-anchor" -> {
                s.addProperty(id+"-target-range",10);s.addProperty(id+"-min-damage",6);s.addProperty(id+"-max-self-damage",10);
                s.addProperty(id+"-anti-suicide",true);s.addProperty(id+"-safe-anchor",true);s.addProperty(id+"-safe-block",0);
                s.addProperty(id+"-swap-back",true);s.addProperty(id+"-only-existing",false);s.addProperty(id+"-render",true);
                s.addProperty(id+"-anchor-color",0xFFFF5A3CL);s.addProperty(id+"-safe-color",0xFFFFDC5AL);s.addProperty(id+"-target-color",0xFFFF5050L);
                for(String phase:List.of("place","charge","detonate")){s.addProperty(id+"-"+phase+"-delay-min",0);s.addProperty(id+"-"+phase+"-delay-max",0);}
            }
            case "auto-crystal" -> {
                for(String key:List.of("place","break","anti-suicide","swap-back","render"))s.addProperty(id+"-"+key,true);
                for(String key:List.of("in-air","damage-tick","pause-on-kill","switch"))s.addProperty(id+"-"+key,false);
                s.addProperty(id+"-target-range",10);s.addProperty(id+"-place-range",4.5);s.addProperty(id+"-break-range",3);
                s.addProperty(id+"-min-damage",6);s.addProperty(id+"-max-self-damage",10);s.addProperty(id+"-delay-min",0);s.addProperty(id+"-delay-max",0);s.addProperty(id+"-color",0xFF8376FCL);
            }
            default -> throw new AssertionError(id);
        }
        return s;
    }
    private static final class FakeGame implements GameAccess {
        long time=1000;Object world=new Object();boolean ready=true,paused,safe=true,shield,ground=true,explodes=true,allowCover=true,rejectCover,confirm=true,spawnCrystals=true;
        int selected,swaps,uses,attacks,maxPerTick,actionsThisTick;long confirmDelay=100;
        Player self=player("self",0,20,0,true,0),enemy=player("enemy",3,20,0,true,0);
        Stack[] inventory=new Stack[41];Set<String> friends=Set.of();List<Crystal> crystals=new ArrayList<>();
        Map<Cell,Block> blocks=new HashMap<>();Map<Cell,Long> confirmations=new HashMap<>();
        List<String> events=new ArrayList<>();Cell anchor=new Cell(3,64,1),cover=new Cell(2,64,1),base=new Cell(3,63,1);
        double selfExposure=.02,enemyExposure=1,blockReach=4.5,entityReach=3;
        FakeGame(){Arrays.fill(inventory,Stack.EMPTY);inventory[0]=item("diamond_sword");inventory[1]=item("respawn_anchor");inventory[2]=item("glowstone");inventory[3]=item("obsidian");inventory[4]=item("end_crystal");}
        void advance(){
            maxPerTick=Math.max(maxPerTick,actionsThisTick);actionsThisTick=0;time+=50;
            if(confirm)for(var e:new ArrayList<>(confirmations.entrySet()))if(time>=e.getValue()){
                Block b=blocks.get(e.getKey());blocks.put(e.getKey(),new Block(b.item(),b.charges(),true));confirmations.remove(e.getKey());
            }
        }
        void action(String event){actionsThisTick++;events.add(event);}
        void change(Cell c,String type,int charges){blocks.put(c,new Block("minecraft:"+type,charges,false));confirmations.put(c,time+confirmDelay);}
        @Override public long now(){return time;}@Override public Object session(){return world;}@Override public boolean ready(){return ready && self.alive();}
        @Override public boolean paused(){return paused;}@Override public boolean inventorySafe(){return safe && ready();}@Override public boolean blockingShield(){return shield;}
        @Override public boolean onGround(){return ground;}@Override public boolean anchorsExplode(){return explodes;}@Override public int difficulty(){return 2;}
        @Override public Player self(){return self;}@Override public List<Player> players(){return List.of(self,enemy);}@Override public List<Crystal> crystals(){return List.copyOf(crystals);}
        @Override public Vec eye(){return new Vec(0,65.62,0);}@Override public Stack stack(int slot){return inventory[slot];}@Override public int selectedSlot(){return selected;}
        @Override public void selectSlot(int slot){selected=slot;events.add("select:"+slot);}
        @Override public boolean swapOffhand(int slot,Stack source,Stack offhand){
            if(!safe || !inventory[slot].equals(source) || !inventory[40].equals(offhand))return false;
            inventory[slot]=offhand;inventory[40]=source;swaps++;action("totem");return true;
        }
        @Override public double blockReach(){return blockReach;}@Override public double entityReach(){return entityReach;}
        @Override public Block block(Cell c){return blocks.getOrDefault(c,new Block("minecraft:air",0,true));}
        @Override public Optional<Hit> placement(Cell c,String item,Cell excluded,double range){
            if((c.equals(anchor) && item.equals("respawn_anchor") && block(c).is("air")) || (c.equals(cover) && allowCover && (item.equals("glowstone") || item.equals("obsidian")) && block(c).is("air") && anchor.equals(excluded)))return Optional.of(new Hit(c,1,c.center()));return Optional.empty();
        }
        @Override public Optional<Hit> blockInteraction(Cell c,double range){return block(c).confirmed() && block(c).is("respawn_anchor")?Optional.of(new Hit(c,1,c.center())):Optional.empty();}
        @Override public Optional<Hit> crystalPlacement(Cell c,double range){return c.equals(base) && crystals.isEmpty() && range>=2?Optional.of(new Hit(c,1,c.center())):Optional.empty();}
        @Override public boolean canAttack(Crystal c,double range){return range>=2 && crystals.contains(c);}
        @Override public boolean use(Hit h){
            uses++;Stack held=inventory[selected];
            if(h.block().equals(cover)){
                action("cover");if(rejectCover)return false;change(cover,held.is("obsidian")?"obsidian":"glowstone",0);return true;
            }
            if(h.block().equals(base) && held.is("end_crystal")){
                action("crystal-place");if(spawnCrystals)crystals.add(new Crystal("crystal"+uses,100+uses,new Vec(3.5,64,1.5),new Box(3,64,1,4,66,2)));return true;
            }
            if(h.block().equals(anchor)){
                if(block(anchor).is("air") && held.is("respawn_anchor")){action("anchor-place");change(anchor,"respawn_anchor",0);return true;}
                if(block(anchor).is("respawn_anchor") && held.is("glowstone")){action("charge");change(anchor,"respawn_anchor",1);return true;}
                if(block(anchor).is("respawn_anchor") && !held.is("glowstone")){action("detonate");change(anchor,"air",0);return true;}
            }
            return false;
        }
        @Override public boolean attack(Crystal c){attacks++;action("crystal-break");return true;/* wait for simulated server removal */}
        @Override public double exposure(Vec v,Box b,Cell removed){return b.minX()<0?selfExposure:enemyExposure;}
        @Override public void friends(Set<String> names){friends=Set.copyOf(names);}@Override public Set<String> friends(){return friends;}
    }
    private static final class Driver implements AutoCloseable {
        final FakeGame game=new FakeGame();final ModuleRuntime runtime=new ModuleRuntime(game,new Random(12));final Map<String,JsonObject> active=new LinkedHashMap<>();
        JsonObject enable(String id){JsonObject s=config(id);active.put(id,s);return s;}
        void tick(){
            game.advance();runtime.beginTick();for(String id:List.of("auto-totem","auto-anchor","auto-crystal"))if(active.containsKey(id))runtime.dispatch(id,2,active.get(id).toString());
        }
        void ticks(int n){for(int i=0;i<n;i++)tick();}
        void disable(String id){runtime.dispatch(id,1,active.get(id).toString());active.remove(id);}
        @Override public void close(){runtime.close();}
    }
    private static void totems(){
        try(Driver d=new Driver()){
            d.enable("auto-totem");d.game.inventory[20]=item("totem_of_undying");d.game.inventory[40]=item("shield");
            d.tick();d.tick();check(d.game.swaps==0,"78 ms delay bypassed");d.tick();check(d.game.swaps==1 && d.game.inventory[40].is("totem_of_undying") && d.game.inventory[20].is("shield"),"Main-inventory atomic offhand swap failed");
            d.ticks(20);check(d.game.swaps==1,"Duplicate totem swap");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-totem");s.addProperty("auto-totem-mode",1);s.addProperty("auto-totem-switch-back",true);s.addProperty("auto-totem-delay",0);
            d.game.inventory[8]=item("totem_of_undying");d.game.inventory[40]=item("shield");d.ticks(5);check(d.game.swaps==0,"Low Health equipped at high health");
            d.game.self=player("self",0,4,20,true,0);d.ticks(3);check(d.game.swaps==1,"Low Health threshold incorrectly includes absorption");
            d.game.self=player("self",0,12,0,true,0);d.ticks(6);check(d.game.swaps==1,"Restored before recovery threshold");
            d.game.self=player("self",0,16,0,true,0);d.ticks(4);check(d.game.swaps==2 && d.game.inventory[40].is("shield"),"Switch Back failed");d.ticks(25);check(d.game.swaps==2,"Repeated equip/restore loop");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-totem");s.addProperty("auto-totem-delay",0);d.game.inventory[1]=item("totem_of_undying");d.game.shield=true;d.ticks(5);check(d.game.swaps==0,"Swapped while actually blocking");
            d.game.shield=false;d.game.safe=false;d.ticks(4);check(d.game.swaps==0,"Swapped in an unsafe container/cursor state");d.game.safe=true;d.ticks(3);check(d.game.swaps==1,"Failed to resume after shielding/container");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-totem");s.addProperty("auto-totem-mode",1);s.addProperty("auto-totem-switch-back",true);s.addProperty("auto-totem-delay",0);d.game.self=player("self",0,4,0,true,0);d.game.inventory[7]=item("totem_of_undying");d.game.inventory[40]=item("shield");d.ticks(3);
            d.game.inventory[7]=item("apple");d.game.self=player("self",0,20,0,true,0);d.ticks(8);check(d.game.swaps==1 && d.game.inventory[40].is("totem_of_undying"),"Restored a missing previous stack");
        }
        try(Driver d=new Driver()){
            d.enable("auto-totem");d.game.inventory[2]=item("totem_of_undying");d.tick();d.game.inventory[2]=item("apple");d.ticks(6);check(d.game.swaps==0,"Used a stale inventory source after the delay");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-totem");s.addProperty("auto-totem-mode",1);s.addProperty("auto-totem-switch-back",true);s.addProperty("auto-totem-delay",0);
            d.game.self=player("self",0,4,0,true,0);d.game.inventory[8]=item("totem_of_undying");d.game.inventory[20]=item("totem_of_undying");d.game.inventory[40]=item("shield");d.ticks(3);
            d.game.inventory[40]=Stack.EMPTY;d.ticks(3);d.game.inventory[40]=Stack.EMPTY;d.game.self=player("self",0,20,0,true,0);d.ticks(4);
            check(d.game.inventory[40].is("shield"),"Totem pops lost the original saved offhand item");
        }
    }
    private static void anchors(){
        try(Driver d=new Driver()){
            d.enable("auto-anchor");d.ticks(22);List<String> e=d.game.events;int place=e.indexOf("anchor-place"),cover=e.indexOf("cover"),charge=e.indexOf("charge"),boom=e.indexOf("detonate");
            check(place>=0 && cover>place && charge>cover && boom>charge,"Anchor state machine order failed: "+e);check(d.game.selected==0,"Anchor Swap Back failed");
        }
        try(Driver d=new Driver()){
            d.enable("auto-anchor");d.game.confirm=false;d.ticks(100);check(!d.game.events.contains("charge") && !d.game.events.contains("detonate"),"Advanced an unconfirmed anchor");check(d.game.events.stream().filter("anchor-place"::equals).count()<=2,"Unbounded anchor placement retries");
        }
        try(Driver d=new Driver()){
            d.enable("auto-anchor");d.game.rejectCover=true;d.ticks(110);check(!d.game.events.contains("charge") && !d.game.events.contains("detonate"),"Charged/detonated after cover failure");check(d.game.events.stream().filter("cover"::equals).count()<=2,"Unbounded cover retries");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-anchor");s.addProperty("auto-anchor-only-existing",true);d.ticks(8);check(d.game.uses==0,"Only Existing placed a new anchor");d.game.blocks.put(d.game.anchor,new Block("minecraft:respawn_anchor",0,true));d.ticks(25);check(!d.game.events.contains("anchor-place") && d.game.events.contains("detonate"),"Only Existing did not charge and detonate");
        }
        try(Driver d=new Driver()){
            d.enable("auto-anchor");d.game.explodes=false;d.ticks(30);check(d.game.uses==0,"Anchor used in a nonexploding dimension");
        }
        try(Driver d=new Driver()){
            d.enable("auto-anchor");d.game.friends(Set.of("enemy"));d.ticks(15);check(d.game.uses==0,"Friend selected as anchor target");
        }
        try(Driver d=new Driver()){
            d.enable("auto-anchor");for(int i=0;i<40 && !d.game.events.contains("charge");i++)d.tick();check(d.game.events.contains("charge"),"Anchor charge precondition failed");d.game.selfExposure=1;d.ticks(12);check(!d.game.events.contains("detonate"),"Anchor failed to recheck damage after charge");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-anchor");s.addProperty("auto-anchor-safe-block",1);s.addProperty("auto-anchor-swap-back",false);d.game.inventory[0]=item("apple");d.ticks(12);check(d.game.block(d.game.cover).is("obsidian"),"Cover Block selection ignored");check(d.game.selected!=0,"Swap Back disabled but selection restored");
        }
    }
    private static void crystals(){
        try(Driver d=new Driver()){
            d.enable("auto-crystal");d.ticks(8);check(d.game.uses==0,"Auto Switch disabled but switched to crystals");
            d.active.get("auto-crystal").addProperty("auto-crystal-switch",true);d.ticks(5);check(d.game.events.contains("crystal-place") && d.game.attacks==1 && d.game.selected==0,"Crystal placement/break/swap-back failed");d.ticks(40);check(d.game.attacks==1,"Attacked the same confirmed crystal twice");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-crystal");s.addProperty("auto-crystal-switch",true);s.addProperty("auto-crystal-break",false);d.ticks(10);check(d.game.events.contains("crystal-place") && d.game.attacks==0,"Break toggle ignored");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-crystal");s.addProperty("auto-crystal-switch",true);d.game.ground=false;d.ticks(10);check(d.game.uses==0,"Airborne gate ignored");s.addProperty("auto-crystal-in-air",true);s.addProperty("auto-crystal-damage-tick",true);d.game.enemy=player("enemy",3,20,0,true,5);d.ticks(8);check(d.game.uses==0,"Damage timing ignored");d.game.enemy=player("enemy",3,20,0,true,0);d.ticks(5);check(d.game.uses>0,"Did not resume after damage immunity");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-crystal");s.addProperty("auto-crystal-switch",true);d.game.selfExposure=1;d.ticks(10);check(d.game.uses==0,"Unsafe self damage accepted");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-crystal");s.addProperty("auto-crystal-switch",true);s.addProperty("auto-crystal-place",false);d.ticks(10);check(d.game.uses==0,"Place toggle ignored");
        }
        try(Driver d=new Driver()){
            JsonObject s=d.enable("auto-crystal");s.addProperty("auto-crystal-switch",true);s.addProperty("auto-crystal-pause-on-kill",true);s.addProperty("auto-crystal-delay-min",100);s.addProperty("auto-crystal-delay-max",100);d.tick();d.game.enemy=player("enemy",3,0,0,false,0);d.tick();d.game.enemy=player("next-enemy",3,20,0,true,0);d.ticks(10);check(d.game.uses==0,"Target death pause missing");d.ticks(10);check(d.game.uses>0,"Target death pause did not expire");
        }
    }
    private static void coordinationAndLifecycle(){
        try(Driver d=new Driver()){
            d.enable("auto-anchor");JsonObject crystal=d.enable("auto-crystal");crystal.addProperty("auto-crystal-switch",true);d.ticks(4);
            JsonObject totem=d.enable("auto-totem");totem.addProperty("auto-totem-delay",0);d.game.inventory[25]=item("totem_of_undying");d.tick();
            check(d.game.events.get(d.game.events.size()-1).equals("totem"),"AutoTotem failed to preempt combat inventory ownership");d.ticks(28);check(d.game.swaps==1 && d.game.maxPerTick<=1,"Combined modules issued conflicting actions in one tick");
            d.disable("auto-anchor");d.disable("auto-crystal");d.disable("auto-totem");int before=d.game.uses+d.game.attacks+d.game.swaps;d.ticks(12);check(before==d.game.uses+d.game.attacks+d.game.swaps,"Disable left pending gameplay actions");
        }
        for(String stop:List.of("death","disconnect","world-change","unload"))try(Driver d=new Driver()){
            d.enable("auto-totem");d.game.inventory[15]=item("totem_of_undying");d.tick();
            switch(stop){
                case "death" -> d.game.self=player("self",0,0,0,false,0);
                case "disconnect" -> {d.game.ready=false;d.game.world=null;}
                case "world-change" -> {d.game.world=new Object();d.game.inventory[15]=Stack.EMPTY;}
                case "unload" -> {d.runtime.close();d.active.clear();}
                default -> throw new AssertionError(stop);
            }
            d.ticks(8);check(d.game.swaps==0,"Stale action survived "+stop);
        }
        for(String id:List.of("auto-totem","auto-anchor","auto-crystal"))for(String stop:List.of("disable","death","disconnect","world-change","unload"))try(Driver d=new Driver()){
            JsonObject s=d.enable(id);
            if(id.equals("auto-totem")){s.addProperty(id+"-delay",250);d.game.inventory[15]=item("totem_of_undying");}
            if(id.equals("auto-crystal"))s.addProperty(id+"-switch",true);
            d.ticks(id.equals("auto-anchor")?3:1);int before=d.game.uses+d.game.attacks+d.game.swaps;
            switch(stop){
                case "disable" -> d.disable(id);
                case "death" -> d.game.self=player("self",0,0,0,false,0);
                case "disconnect" -> {d.game.ready=false;d.game.world=null;}
                case "world-change" -> {d.game.world=new Object();d.game.enemy=player("enemy",3,0,0,false,0);d.game.inventory[15]=Stack.EMPTY;d.game.blocks.clear();d.game.confirmations.clear();d.game.crystals.clear();}
                case "unload" -> {d.runtime.close();d.active.clear();}
                default -> throw new AssertionError(stop);
            }
            d.ticks(20);check(before==d.game.uses+d.game.attacks+d.game.swaps,id+" retained pending actions after "+stop);check(d.runtime.preview().isEmpty(),id+" retained previews after "+stop);
        }
        FakeGame g=new FakeGame();List<String> interrupted=new ArrayList<>();InventoryCoordinator inventory=new InventoryCoordinator(g,interrupted::add);
        inventory.beginTick();check(inventory.acquire("auto-anchor",10) && inventory.select("auto-anchor",1),"Combat lease acquisition failed");check(inventory.acquire("auto-totem",100) && g.selected==0 && interrupted.equals(List.of("auto-anchor")),"Priority preemption did not restore and release the combat lease");
        inventory.release("auto-totem",true);inventory.acquire("auto-anchor",10);inventory.select("auto-anchor",2);g.selected=5;inventory.beginTick();check(!inventory.owns("auto-anchor") && g.selected==5,"Manual hotbar selection was overwritten");
    }
    private static void damageAndTimers(){
        FakeGame g=new FakeGame();Vec blast=new Vec(3.5,64,1.5);double bare=ExplosionDamage.estimate(g,blast,6,g.enemy,null);
        Player armored=new Player("armored","armored",g.enemy.position(),g.enemy.box(),true,false,false,20,10,20,12,1,20,0);
        check(ExplosionDamage.estimate(g,blast,6,armored,null)<bare,"Armor/effects/protection did not reduce damage");g.enemyExposure=0;check(ExplosionDamage.estimate(g,blast,6,g.enemy,null)<bare,"Exposure did not reduce damage");
        Deadline timer=new Deadline();JsonObject s=config("auto-crystal");s.addProperty("auto-crystal-delay-min",100);s.addProperty("auto-crystal-delay-max",100);timer.range(1000,new Settings(s.toString()),"auto-crystal-delay",new Random(1));check(!timer.ready(1099) && timer.ready(1100),"Deadline precision failed");
    }
    public static void main(String[] arguments) throws Exception {
        totems();anchors();crystals();coordinationAndLifecycle();damageAndTimers();
        if(arguments.length>0){
            JsonObject nativeDefaults=JsonParser.parseString(Files.readString(Path.of(arguments[0]))).getAsJsonObject();
            check(nativeDefaults.keySet().equals(Set.of("auto-totem","auto-anchor","auto-crystal")),"Native/Java module IDs differ");
            try(Driver d=new Driver()){
                for(String id:nativeDefaults.keySet())d.active.put(id,nativeDefaults.getAsJsonObject(id));
                d.game.inventory[25]=item("totem_of_undying");d.ticks(140);
                check(d.game.swaps==1 && d.game.events.contains("detonate"),"Native setting IDs/defaults failed Java behavior dispatch");
            }
        }
        System.out.println("Gameplay simulations passed: "+checks+" assertions (inventory, confirmations, damage, settings, preemption and lifecycle). These are not in-game checks.");
    }
}
