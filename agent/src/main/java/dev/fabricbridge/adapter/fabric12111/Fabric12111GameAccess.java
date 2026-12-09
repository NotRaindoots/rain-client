package dev.fabricbridge.adapter.fabric12111;

import dev.fabricbridge.gameplay.GameAccess;
import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Optional;
import java.util.Set;
import java.util.function.BooleanSupplier;
import it.unimi.dsi.fastutil.longs.Long2ObjectMap;
import net.minecraft.block.Blocks;
import net.minecraft.block.BlockState;
import net.minecraft.block.RespawnAnchorBlock;
import net.minecraft.block.ShapeContext;
import net.minecraft.client.MinecraftClient;
import net.minecraft.client.network.PendingUpdateManager;
import net.minecraft.client.world.ClientWorld;
import net.minecraft.enchantment.EnchantmentHelper;
import net.minecraft.enchantment.Enchantments;
import net.minecraft.entity.Entity;
import net.minecraft.entity.EquipmentSlot;
import net.minecraft.entity.attribute.EntityAttributes;
import net.minecraft.entity.decoration.EndCrystalEntity;
import net.minecraft.entity.effect.StatusEffects;
import net.minecraft.entity.player.PlayerEntity;
import net.minecraft.item.BlockItem;
import net.minecraft.item.ItemPlacementContext;
import net.minecraft.item.ItemStack;
import net.minecraft.item.Items;
import net.minecraft.network.packet.c2s.play.UpdateSelectedSlotC2SPacket;
import net.minecraft.registry.Registries;
import net.minecraft.registry.RegistryKeys;
import net.minecraft.screen.slot.SlotActionType;
import net.minecraft.util.Hand;
import net.minecraft.util.Identifier;
import net.minecraft.util.hit.BlockHitResult;
import net.minecraft.util.hit.HitResult;
import net.minecraft.util.math.BlockPos;
import net.minecraft.util.math.Direction;
import net.minecraft.util.math.Vec3d;
import net.minecraft.world.BlockView;
import net.minecraft.world.RaycastContext;
import net.minecraft.world.attribute.EnvironmentAttributes;

/** The only gameplay class with Minecraft dependencies. Checked against Yarn 1.21.11 build 6. */
final class Fabric12111GameAccess implements GameAccess {
    private final MinecraftClient client;
    private final BooleanSupplier menu;
    private Set<String> friendNames=Set.of();
    private final Field predictionManager,predictedPositions;
    Fabric12111GameAccess(MinecraftClient client,BooleanSupplier menu){
        this.client=client;this.menu=menu;
        // Package-private API: read prediction membership without calling hasPendingUpdate,
        // which mutates the server-state record. Field types survive production remapping.
        predictionManager=field(ClientWorld.class,PendingUpdateManager.class);
        predictedPositions=Arrays.stream(PendingUpdateManager.class.getDeclaredFields()).filter(f->Long2ObjectMap.class.isAssignableFrom(f.getType())).findFirst().orElseThrow();
        predictedPositions.setAccessible(true);
    }
    private static Field field(Class<?> type,Class<?> member){Field f=Arrays.stream(type.getDeclaredFields()).filter(candidate->candidate.getType()==member).findFirst().orElseThrow();f.setAccessible(true);return f;}
    private boolean confirmed(BlockPos position){
        try{return !((Long2ObjectMap<?>)predictedPositions.get(predictionManager.get(client.world))).containsKey(position.asLong());}
        catch(IllegalAccessException failure){throw new IllegalStateException("Cannot read 1.21.11 block confirmations.",failure);}
    }
    private static BlockPos pos(Cell c){return new BlockPos(c.x(),c.y(),c.z());}
    private static Cell cell(BlockPos p){return new Cell(p.getX(),p.getY(),p.getZ());}
    private static Vec vec(Vec3d v){return new Vec(v.x,v.y,v.z);}
    private static Vec3d vector(Vec v){return new Vec3d(v.x(),v.y(),v.z());}
    private static Box box(net.minecraft.util.math.Box b){return new Box(b.minX,b.minY,b.minZ,b.maxX,b.maxY,b.maxZ);}
    private static BlockHitResult hit(Hit h){return new BlockHitResult(vector(h.point()),Direction.byIndex(h.face()),pos(h.block()),false);}
    private void thread(){if(!client.isOnThread())throw new IllegalStateException("Gameplay requires the client thread.");}
    @Override public long now(){return System.nanoTime()/1_000_000;}
    @Override public Object session(){return client.world;}
    @Override public boolean ready(){return client.world!=null && client.player!=null && client.interactionManager!=null && client.player.isAlive() && !client.player.isSpectator();}
    @Override public boolean paused(){return client.isPaused() || menu.getAsBoolean() || client.currentScreen!=null || !client.isWindowFocused();}
    @Override public boolean inventorySafe(){return ready() && client.currentScreen==null && client.player.currentScreenHandler==client.player.playerScreenHandler && client.player.currentScreenHandler.getCursorStack().isEmpty();}
    @Override public boolean blockingShield(){return client.player.isBlocking() && client.player.getActiveItem().isOf(Items.SHIELD);}
    @Override public boolean onGround(){return client.player.isOnGround();}
    @Override public boolean anchorsExplode(){return !client.world.getEnvironmentAttributes().getAttributeValue(EnvironmentAttributes.RESPAWN_ANCHOR_WORKS_GAMEPLAY,client.player.getBlockPos());}
    @Override public boolean anchorsExplode(Cell cell){return !client.world.getEnvironmentAttributes().getAttributeValue(EnvironmentAttributes.RESPAWN_ANCHOR_WORKS_GAMEPLAY,pos(cell));}
    @Override public int difficulty(){return client.world.getDifficulty().getId();}
    private Player player(PlayerEntity p){
        int protection=0;
        var registry=client.world.getRegistryManager().getOrThrow(RegistryKeys.ENCHANTMENT);
        var general=registry.getOrThrow(Enchantments.PROTECTION);var blast=registry.getOrThrow(Enchantments.BLAST_PROTECTION);
        for(EquipmentSlot slot:new EquipmentSlot[]{EquipmentSlot.HEAD,EquipmentSlot.CHEST,EquipmentSlot.LEGS,EquipmentSlot.FEET}){
            ItemStack stack=p.getEquippedStack(slot);protection+=EnchantmentHelper.getLevel(general,stack)+2*EnchantmentHelper.getLevel(blast,stack);
        }
        var resistance=p.getStatusEffect(StatusEffects.RESISTANCE);
        return new Player(p.getUuidAsString(),p.getName().getString(),vec(p.getEntityPos()),box(p.getBoundingBox()),p.isAlive(),p.isSpectator(),p.isCreative(),
            p.getHealth(),p.getAbsorptionAmount(),p.getArmor(),p.getAttributeValue(EntityAttributes.ARMOR_TOUGHNESS),resistance==null?0:resistance.getAmplifier()+1,protection,Math.max(p.hurtTime,Math.max(0,p.timeUntilRegen-10)));
    }
    @Override public Player self(){return player(client.player);}
    @Override public List<Player> players(){List<Player> result=new ArrayList<>();for(PlayerEntity p:client.world.getPlayers())result.add(player(p));return result;}
    @Override public List<Crystal> crystals(){
        List<Crystal> result=new ArrayList<>();for(Entity e:client.world.getEntities())if(e instanceof EndCrystalEntity && e.isAlive())result.add(new Crystal(e.getUuidAsString(),e.getId(),vec(e.getEntityPos()),box(e.getBoundingBox())));return result;
    }
    @Override public Vec eye(){return vec(client.player.getEyePos());}
    private static Stack snapshot(ItemStack s){return s.isEmpty()?Stack.EMPTY:new Stack(Registries.ITEM.getId(s.getItem()).toString(),s.getCount(),s.getComponents().toString());}
    @Override public Stack stack(int slot){return snapshot(slot==40?client.player.getOffHandStack():client.player.getInventory().getStack(slot));}
    @Override public int selectedSlot(){return client.player.getInventory().getSelectedSlot();}
    @Override public void selectSlot(int slot){thread();if(!inventorySafe() || slot<0 || slot>8)return;client.player.getInventory().setSelectedSlot(slot);client.player.networkHandler.sendPacket(new UpdateSelectedSlotC2SPacket(slot));}
    @Override public boolean swapOffhand(int slot,Stack source,Stack offhand){
        thread();if(!inventorySafe() || slot<0 || slot>35 || !stack(slot).equals(source) || !stack(40).equals(offhand))return false;
        // Vanilla supports button 40 directly. No cursor pickup, dropped items or scratch hotbar slot.
        client.interactionManager.clickSlot(client.player.playerScreenHandler.syncId,slot<9?36+slot:slot,40,SlotActionType.SWAP,client.player);return true;
    }
    @Override public double blockReach(){return Math.min(4.5,client.player.getBlockInteractionRange());}
    @Override public double entityReach(){return Math.min(3,client.player.getEntityInteractionRange());}
    @Override public Block block(Cell c){
        BlockPos p=pos(c);if(!client.world.getChunkManager().isChunkLoaded(p.getX() >> 4,p.getZ() >> 4))return new Block("unknown",0,false);
        BlockState state=client.world.getBlockState(p);return new Block(Registries.BLOCK.getId(state.getBlock()).toString(),state.isOf(Blocks.RESPAWN_ANCHOR)?state.get(RespawnAnchorBlock.CHARGES):0,confirmed(p));
    }
    private boolean entityBlocks(Vec3d start,Vec3d end){
        for(Entity e:client.world.getOtherEntities(client.player,new net.minecraft.util.math.Box(start,end).expand(.01)))
            if(!e.isSpectator() && e.canHit() && e.getBoundingBox().raycast(start,end).isPresent())return true;
        return false;
    }
    private Optional<Hit> face(BlockPos p,Direction side,double range){
        Vec3d start=client.player.getEyePos();
        for(double[] offset:new double[][]{{0,0},{-.35,-.35},{-.35,.35},{.35,-.35},{.35,.35}}){
            double x=p.getX()+.5+side.getOffsetX()*.5,y=p.getY()+.5+side.getOffsetY()*.5,z=p.getZ()+.5+side.getOffsetZ()*.5;
            switch(side.getAxis()){case X->{y+=offset[0];z+=offset[1];}case Y->{x+=offset[0];z+=offset[1];}case Z->{x+=offset[0];y+=offset[1];}}
            Vec3d end=new Vec3d(x,y,z);
            if(start.squaredDistanceTo(end)>range*range || entityBlocks(start,end))continue;
            Vec3d inner=end.add(-side.getOffsetX()*.001,-side.getOffsetY()*.001,-side.getOffsetZ()*.001);
            BlockHitResult ray=client.world.raycast(new RaycastContext(start,inner,RaycastContext.ShapeType.OUTLINE,RaycastContext.FluidHandling.NONE,client.player));
            if(ray.getType()==HitResult.Type.BLOCK && ray.getBlockPos().equals(p) && ray.getSide()==side)return Optional.of(new Hit(cell(p),side.getIndex(),vec(ray.getPos())));
        }
        return Optional.empty();
    }
    @Override public Optional<Hit> blockInteraction(Cell c,double range){
        BlockPos p=pos(c);if(!client.world.getChunkManager().isChunkLoaded(p.getX() >> 4,p.getZ() >> 4) || !confirmed(p))return Optional.empty();
        for(Direction side:Direction.values()){Optional<Hit> h=face(p,side,Math.min(range,blockReach()));if(h.isPresent())return h;}return Optional.empty();
    }
    @Override public Optional<Hit> placement(Cell c,String item,Cell excludedSupport,double range){
        BlockPos p=pos(c);if(!client.world.getChunkManager().isChunkLoaded(p.getX() >> 4,p.getZ() >> 4) || !client.world.isInBuildLimit(p) || !client.world.getWorldBorder().contains(p) || !confirmed(p))return Optional.empty();
        BlockState current=client.world.getBlockState(p);if(!current.isReplaceable())return Optional.empty();
        var candidate=Registries.ITEM.get(Identifier.of("minecraft",item));if(!(candidate instanceof BlockItem blockItem))return Optional.empty();
        for(Direction side:Direction.values()){
            BlockPos support=p.offset(side.getOpposite());if(excludedSupport!=null && support.equals(pos(excludedSupport)))continue;
            BlockState supportState=client.world.getBlockState(support);
            // Conservative supports: full ordinary blocks have no right-click behavior to steal a placement.
            if(!confirmed(support) || !supportState.isFullCube(client.world,support) || supportState.getBlock().getClass()!=net.minecraft.block.Block.class)continue;
            Optional<Hit> h=face(support,side,Math.min(range,blockReach()));if(h.isEmpty())continue;
            ItemPlacementContext context=new ItemPlacementContext(client.player,Hand.MAIN_HAND,new ItemStack(candidate),hit(h.get()));
            BlockState placed=blockItem.getBlock().getPlacementState(context);
            if(!context.canPlace() || !context.getBlockPos().equals(p) || placed==null || !placed.canPlaceAt(client.world,p) || !client.world.canPlace(placed,p,ShapeContext.absent()))continue;
            return h;
        }
        return Optional.empty();
    }
    @Override public Optional<Hit> crystalPlacement(Cell base,double range){
        BlockPos p=pos(base),above=p.up();if(!client.world.getChunkManager().isChunkLoaded(p.getX() >> 4,p.getZ() >> 4) || !client.world.isInBuildLimit(above) || !client.world.getWorldBorder().contains(p) || !confirmed(p) || !confirmed(above))return Optional.empty();
        BlockState state=client.world.getBlockState(p);
        // 1.21.11 EndCrystalItem checks one air block and an entity-free 1x2x1 volume.
        if((!state.isOf(Blocks.OBSIDIAN) && !state.isOf(Blocks.BEDROCK)) || !client.world.isAir(above) || !client.world.getOtherEntities(null,new net.minecraft.util.math.Box(above.getX(),above.getY(),above.getZ(),above.getX()+1,above.getY()+2,above.getZ()+1)).isEmpty())return Optional.empty();
        return face(p,Direction.UP,Math.min(range,blockReach()));
    }
    @Override public boolean canAttack(Crystal c,double range){
        Entity entity=client.world.getEntityById(c.networkId());if(!(entity instanceof EndCrystalEntity) || !entity.getUuidAsString().equals(c.id()) || !entity.isAlive())return false;
        Vec3d eye=client.player.getEyePos();var b=entity.getBoundingBox();
        Vec3d nearest=new Vec3d(Math.clamp(eye.x,b.minX+.001,b.maxX-.001),Math.clamp(eye.y,b.minY+.001,b.maxY-.001),Math.clamp(eye.z,b.minZ+.001,b.maxZ-.001));
        double reach=Math.min(range,entityReach());if(eye.squaredDistanceTo(nearest)>reach*reach || !client.player.canInteractWithEntity(entity,0))return false;
        return client.world.raycast(new RaycastContext(eye,nearest,RaycastContext.ShapeType.COLLIDER,RaycastContext.FluidHandling.NONE,client.player)).getType()==HitResult.Type.MISS;
    }
    @Override public boolean use(Hit h){thread();if(!inventorySafe() || paused())return false;return client.interactionManager.interactBlock(client.player,Hand.MAIN_HAND,hit(h)).isAccepted();}
    @Override public boolean attack(Crystal c){thread();if(!inventorySafe() || paused() || !canAttack(c,entityReach()))return false;Entity entity=client.world.getEntityById(c.networkId());client.interactionManager.attackEntity(client.player,entity);client.player.swingHand(Hand.MAIN_HAND);return true;}
    private boolean clear(Vec3d a,Vec3d b,Cell removed){
        BlockHitResult hit=BlockView.raycast(a,b,new RaycastContext(a,b,RaycastContext.ShapeType.COLLIDER,RaycastContext.FluidHandling.NONE,client.player),(context,p)->{
            if(removed!=null && p.equals(pos(removed)))return null;
            BlockState state=client.world.getBlockState(p);return state.getCollisionShape(client.world,p,ShapeContext.absent()).raycast(a,b,p);
        },context->null);
        return hit==null;
    }
    @Override public double exposure(Vec blast,Box b,Cell removed){
        double sx=1/((b.maxX()-b.minX())*2+1),sy=1/((b.maxY()-b.minY())*2+1),sz=1/((b.maxZ()-b.minZ())*2+1);
        double ox=(1-Math.floor(1/sx)*sx)/2,oz=(1-Math.floor(1/sz)*sz)/2;int seen=0,total=0;Vec3d end=vector(blast);
        for(double x=0;x<=1;x+=sx)for(double y=0;y<=1;y+=sy)for(double z=0;z<=1;z+=sz){
            Vec3d start=new Vec3d(b.minX()+(b.maxX()-b.minX())*x+ox,b.minY()+(b.maxY()-b.minY())*y,b.minZ()+(b.maxZ()-b.minZ())*z+oz);
            if(clear(start,end,removed))seen++;total++;
        }
        return total==0?0:(double)seen/total;
    }
    @Override public void friends(Set<String> names){friendNames=Set.copyOf(names);}
    @Override public Set<String> friends(){return friendNames;}
}
