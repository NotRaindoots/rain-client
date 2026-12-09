package dev.fabricbridge.adapter.fabric12111;
import dev.fabricbridge.adapter.GameAdapter;
import dev.fabricbridge.settings.BridgeSettings;
import dev.fabricbridge.ui.UiServer;
import java.lang.instrument.Instrumentation;
import java.nio.file.Path;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import java.util.concurrent.atomic.AtomicBoolean;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientLifecycleEvents;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.MinecraftClient;

public final class UiClient {
    private static GameAdapter game;
    private static UiServer server;
    private static FrameHook hook;
    private static Path configuration,libraryPath;
    private static boolean stoppingRegistered;
    private static volatile boolean menuOpen;
    private UiClient() { }
    public static void attach(Path config,Path library,Instrumentation instrumentation) throws Exception {
        onClient(()->{
            if(server!=null){if(!configuration.equals(config) || !libraryPath.equals(library))throw new IllegalStateException("The UI is already running with another build or configuration.");return;}
            if(hook!=null)stop();
            FabricLoader loader=FabricLoader.getInstance();
            if(!loader.getModContainer("minecraft").orElseThrow().getMetadata().getVersion().getFriendlyString().equals("1.21.11") || !loader.isModLoaded("fabric-api"))throw new IllegalStateException("This UI build requires Fabric Minecraft 1.21.11 with Fabric API.");
            BridgeSettings settings=BridgeSettings.load(config);
            game=new Fabric12111GameAdapter();
            try{
                game.open(library);menuOpen=true;
                hook=FrameHook.install(instrumentation,UiClient::frame);
                int moduleCount=game.moduleCount();
                server=new UiServer(settings,"fabric-1.21.11-ui",()->menuOpen,()->moduleCount);
                configuration=config;libraryPath=library;
                if(!stoppingRegistered){
                    ClientLifecycleEvents.CLIENT_STOPPING.register(client->{try{stop();}catch(Exception failure){System.err.println("[DRIP UI] Shutdown: "+failure.getMessage());}});
                    ClientTickEvents.END_CLIENT_TICK.register(client->tick());stoppingRegistered=true;
                }
                System.out.println("[DRIP UI] Internal ClickGUI ready; module count: "+moduleCount+". Gameplay updates use END_CLIENT_TICK.");
            }catch(Exception | LinkageError failure){try{stop();}catch(Exception cleanup){failure.addSuppressed(cleanup);}throw failure;}
        });
    }
    public static void detach(Path config,Path library,Instrumentation instrumentation) throws Exception {
        onClient(()->{if(configuration!=null && !configuration.equals(config))throw new IllegalStateException("Select the configuration that loaded this UI.");stop();});
    }
    private static void frame(){
        if(game==null)return;
        try{int flags=game.render();menuOpen=(flags&1)!=0;if((flags&2)!=0)stop();}
        catch(Exception | LinkageError failure){System.err.println("[DRIP UI] Rendering stopped: "+failure.getMessage());try{stop();}catch(Exception cleanup){System.err.println("[DRIP UI] Cleanup: "+cleanup.getMessage());}}
    }
    private static void tick(){
        if(game==null)return;
        try{game.tick();}catch(Exception | LinkageError failure){System.err.println("[DRIP] Gameplay stopped: "+failure.getMessage());try{stop();}catch(Exception cleanup){System.err.println("[DRIP] Cleanup: "+cleanup.getMessage());}}
    }
    private static void stop() throws Exception {
        Exception failed=null;
        if(hook!=null)try{hook.close();hook=null;}catch(Exception failure){failed=failure;}
        if(game!=null)try{game.close();}catch(RuntimeException failure){if(failed==null)failed=failure;else failed.addSuppressed(failure);}finally{game=null;}
        if(server!=null){server.close();server=null;}
        menuOpen=false;configuration=null;libraryPath=null;
        if(failed!=null)throw failed;
        System.out.println("[DRIP UI] GUI stopped cleanly; render callback removed and game input restored.");
    }
    @FunctionalInterface private interface Action {void run() throws Exception;}
    private static void onClient(Action action) throws Exception {
        MinecraftClient client=MinecraftClient.getInstance();
        if(client==null)throw new IllegalStateException("Wait for Minecraft's title screen before loading the UI.");
        if(client.isOnThread()){action.run();return;}
        AtomicBoolean cancelled=new AtomicBoolean(),started=new AtomicBoolean();CompletableFuture<Void> result=new CompletableFuture<>();
        client.execute(()->{synchronized(cancelled){if(cancelled.get())return;started.set(true);}try{action.run();result.complete(null);}catch(Exception | LinkageError failure){result.completeExceptionally(failure);}});
        try{result.get(8,TimeUnit.SECONDS);}catch(TimeoutException timeout){synchronized(cancelled){cancelled.set(true);}throw new IllegalStateException(started.get()?"The UI request is still executing; outcome unknown. Check the game before retrying.":"The game thread did not respond. Return to its title screen and retry.",timeout);}
    }
}
