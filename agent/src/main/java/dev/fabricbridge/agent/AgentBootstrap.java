package dev.fabricbridge.agent;
import dev.fabricbridge.adapter.fabric12111.AttachedFabricBootstrap;
import java.lang.instrument.Instrumentation;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.HexFormat;

/** Transparent JVM attachment; the native library uses the ordinary JVM loader. */
public final class AgentBootstrap {
    private AgentBootstrap() { }
    public static void agentmain(String arguments,Instrumentation instrumentation) {
        String[] fields=arguments==null?new String[0]:arguments.split("\\|",4);
        if(fields.length!=4 || !fields[1].matches("[0-9a-f-]{36}")) { System.err.println("[RAIN UI] Invalid launcher request."); return; }
        System.setProperty("fabricbridge.attach.nonce",fields[1]);
        System.setProperty("fabricbridge.attach.state","working");
        System.clearProperty("fabricbridge.attach.error");
        try {
            Path source=Path.of(AgentBootstrap.class.getProtectionDomain().getCodeSource().getLocation().toURI());
            String digest=HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(Files.readAllBytes(source)));
            System.setProperty("fabricbridge.attach.agentSha256",digest);
            if(!fields[0].equals("start") && !fields[0].equals("stop")) throw new IllegalArgumentException("Unknown launcher operation.");
            AttachedFabricBootstrap.perform(fields[0],Path.of(fields[2]).toRealPath(),Path.of(fields[3]).toRealPath(),instrumentation);
            System.setProperty("fabricbridge.attach.state",fields[0].equals("start")?"ready":"stopped");
        } catch(Exception | LinkageError exception) {
            Throwable cause=exception; while(cause.getCause()!=null)cause=cause.getCause();
            String message=cause.getMessage()==null?cause.getClass().getSimpleName():cause.getMessage();
            System.setProperty("fabricbridge.attach.error",message.replace('\n',' ').replace('\r',' '));
            System.setProperty("fabricbridge.attach.state","error");
            System.err.println("[RAIN UI] "+message);
        }
    }
}
