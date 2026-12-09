package dev.fabricbridge.gameplay;

import java.util.List;
import java.util.Optional;
import java.util.Set;

/** Version-neutral, client-thread-only boundary. All Minecraft imports belong in the adapter. */
public interface GameAccess {
    record Vec(double x,double y,double z){
        public double distance(Vec v){return Math.sqrt((x-v.x)*(x-v.x)+(y-v.y)*(y-v.y)+(z-v.z)*(z-v.z));}
    }
    record Cell(int x,int y,int z){
        public Vec center(){return new Vec(x+.5,y+.5,z+.5);}
        public Cell offset(int dx,int dy,int dz){return new Cell(x+dx,y+dy,z+dz);}
        public static Cell at(Vec v){return new Cell((int)Math.floor(v.x),(int)Math.floor(v.y),(int)Math.floor(v.z));}
    }
    record Box(double minX,double minY,double minZ,double maxX,double maxY,double maxZ){
        public static Box block(Cell c){return new Box(c.x,c.y,c.z,c.x+1,c.y+1,c.z+1);}
    }
    record Stack(String item,int count,String components){
        public static final Stack EMPTY=new Stack("minecraft:air",0,"");
        public boolean is(String id){return count>0 && item.equals("minecraft:"+id);}
        public boolean empty(){return count==0;}
    }
    record Player(String id,String name,Vec position,Box box,boolean alive,boolean spectator,boolean creative,
                  double health,double absorption,double armor,double toughness,int resistance,int protection,int immunityTicks){
        public double effectiveHealth(){return health+absorption;}
    }
    record Crystal(String id,int networkId,Vec position,Box box){}
    record Block(String item,int charges,boolean confirmed){public boolean is(String id){return item.equals("minecraft:"+id);}}
    record Hit(Cell block,int face,Vec point){}
    record Mark(Box box,int color){}

    long now();
    Object session();
    boolean ready();
    boolean paused();
    boolean inventorySafe();
    boolean blockingShield();
    boolean onGround();
    boolean anchorsExplode();
    default boolean anchorsExplode(Cell cell){return anchorsExplode();}
    int difficulty();
    Player self();
    List<Player> players();
    List<Crystal> crystals();
    Vec eye();
    Stack stack(int slot); // 0..35 inventory, 40 offhand
    int selectedSlot();
    void selectSlot(int slot);
    boolean swapOffhand(int slot,Stack expectedSource,Stack expectedOffhand);
    double blockReach();
    double entityReach();
    Block block(Cell cell);
    Optional<Hit> placement(Cell cell,String item,Cell excludedSupport,double range);
    Optional<Hit> blockInteraction(Cell cell,double range);
    Optional<Hit> crystalPlacement(Cell base,double range);
    boolean canAttack(Crystal crystal,double range);
    boolean use(Hit hit);
    boolean attack(Crystal crystal);
    double exposure(Vec explosion,Box box,Cell removedBlock);
    void friends(Set<String> names);
    Set<String> friends();
}
