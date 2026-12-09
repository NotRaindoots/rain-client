package dev.fabricbridge.adapter.fabric12111;
import dev.fabricbridge.adapter.GameAdapter;
import dev.fabricbridge.ui.NativeUi;
import java.nio.file.Path;
import net.minecraft.client.MinecraftClient;
import net.minecraft.client.option.KeyBinding;
import com.google.gson.JsonParser;
import dev.fabricbridge.gameplay.ModuleRuntime;
import java.util.HashSet;
import java.util.Locale;

/** All Minecraft access, including cursor ownership, stays on the render thread. */
final class Fabric12111GameAdapter implements GameAdapter {
    private final MinecraftClient client=MinecraftClient.getInstance();
    private boolean menuOpen,previousLocked,ready;
    private final Fabric12111GameAccess access=new Fabric12111GameAccess(client,()->menuOpen);
    private final ModuleRuntime runtime=new ModuleRuntime(access);
    private void requireThread(){if(!client.isOnThread())throw new IllegalStateException("The GUI lifecycle requires Minecraft's render thread.");}
    @Override public void open(Path library) throws Exception {
        requireThread(); NativeUi.load(library); NativeUi.start();ready=true;
        previousLocked=client.mouse.isCursorLocked(); setMenu(true);
    }
    private void setMenu(boolean open) {
        if(menuOpen==open)return;
        menuOpen=open;
        if(open){previousLocked=client.mouse.isCursorLocked();KeyBinding.unpressAll();client.mouse.unlockCursor();}
        else if(previousLocked && client.world!=null && client.currentScreen==null && client.isWindowFocused())client.mouse.lockCursor();
    }
    @Override public int render(){requireThread();GameplayPreview.render(client,runtime.preview());int flags=NativeUi.render();setMenu((flags&1)!=0);return flags;}
    @Override public void tick(){
        requireThread();if(!ready)return;
        HashSet<String> names=new HashSet<>();for(var name:JsonParser.parseString(NativeUi.friends()).getAsJsonArray())names.add(name.getAsString().toLowerCase(Locale.ROOT));access.friends(names);
        runtime.beginTick();NativeUi.tick(runtime);
    }
    @Override public int moduleCount(){return NativeUi.moduleCount();}
    @Override public void close(){requireThread();try{if(ready){try{NativeUi.cleanup(runtime);}finally{runtime.close();NativeUi.stop();}}}finally{ready=false;setMenu(false);}}
}
