package dev.fabricbridge.agent;
import dev.fabricbridge.settings.BridgeSettings;
import dev.fabricbridge.ui.UiServer;
import java.nio.file.Path;

/** Dependency-free protocol harness. It contains no game modules. */
@SuppressWarnings("try")
public final class AgentMain {
    private AgentMain() { }
    public static void main(String[] args) throws Exception {
        Path config=BridgeSettings.defaultPath();
        for(int i=0;i<args.length;i++){if(args[i].equals("--config") && i+1<args.length)config=Path.of(args[++i]);else if(!args[i].equals("--standalone"))throw new IllegalArgumentException("Use --standalone [--config PATH].");}
        try(UiServer server=new UiServer(BridgeSettings.load(config),"standalone-ui",()->false)){
            System.out.println("DRIP UI protocol harness ready; modules: 0. Press ENTER to stop.");
            System.in.read();
        }
    }
}
