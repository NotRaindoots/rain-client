package dev.fabricbridge.agent;

import com.sun.tools.attach.VirtualMachine;
import dev.fabricbridge.settings.BridgeSettings;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.HexFormat;
import java.util.Locale;
import java.util.Properties;
import java.util.UUID;
import java.net.Socket;
import dev.fabricbridge.protocol.Protocol;

/** Runs in a separate Java 21 process. Never receives or prints the configuration secret. */
public final class AttachTool {
    private AttachTool() { }
    public static void main(String[] args) {
        int exit = 0;
        try { run(args); }
        catch (Exception | LinkageError exception) {
            String message = exception.getMessage();
            System.err.println("Attachment failed: " + (message == null ? exception.getClass().getSimpleName() : message));
            exit = 1;
        }
        if (exit != 0) { System.exit(exit); }
    }
    private static void run(String[] args) throws Exception {
        if (args.length != 5 || (!args[0].equals("start") && !args[0].equals("stop")) || !args[1].matches("[1-9][0-9]{0,9}")) {
            throw new IllegalArgumentException("Usage: AttachTool start|stop PID AGENT_JAR CONFIGURATION NATIVE_UI_DLL");
        }
        Path jar = Path.of(args[2]).toRealPath();
        Path config = Path.of(args[3]).toRealPath();
        Path library = Path.of(args[4]).toRealPath();
        if (!Files.isRegularFile(jar)) { throw new IllegalArgumentException("Agent JAR was not found."); }
        BridgeSettings.load(config);
        String digest = HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(Files.readAllBytes(jar)));
        String nonce = UUID.randomUUID().toString();
        VirtualMachine vm = VirtualMachine.attach(args[1]);
        try {
            Properties properties = vm.getSystemProperties();
            String previousBuild = properties.getProperty("fabricbridge.attach.agentSha256");
            if (previousBuild != null && !previousBuild.equals(digest)) {
                throw new IllegalStateException("This Minecraft process loaded another agent build. Restart Minecraft before loading the updated client.");
            }
            if (!properties.getProperty("java.specification.version", "").equals("21")) {
                throw new IllegalStateException("Select a Minecraft instance running Java 21.");
            }
            String command = properties.getProperty("sun.java.command", "").toLowerCase(Locale.ROOT);
            if (!command.contains("net.fabricmc.") && !command.contains("net.minecraft.") && !command.contains("fabric-loader")) {
                throw new IllegalStateException("The selected process is not a recognizable Minecraft/Fabric JVM.");
            }
            try { vm.loadAgent(jar.toString(), args[0] + "|" + nonce + "|" + config + "|" + library); }
            catch (Exception exception) {
                Properties failure = vm.getSystemProperties();
                String detail = failure.getProperty("fabricbridge.attach.error");
                if (detail != null && nonce.equals(failure.getProperty("fabricbridge.attach.nonce"))) {
                    throw new IllegalStateException(detail, exception);
                }
                throw new IllegalStateException("The JVM rejected agent loading. Check its log and JVM options; dynamic agents must be allowed.", exception);
            }
            Properties result = vm.getSystemProperties();
            if (!digest.equals(result.getProperty("fabricbridge.attach.agentSha256"))) {
                throw new IllegalStateException("The loaded agent differs from this launcher. Restart Minecraft and use matching components.");
            }
            String expected = args[0].equals("start") ? "ready" : "stopped";
            if (!nonce.equals(result.getProperty("fabricbridge.attach.nonce")) || !expected.equals(result.getProperty("fabricbridge.attach.state"))) {
                throw new IllegalStateException(result.getProperty("fabricbridge.attach.error", "Agent did not confirm the launcher request. Reconnect to check its state."));
            }
            if(args[0].equals("start"))verify(BridgeSettings.load(config),args[1]);
            System.out.println((args[0].equals("start") ? "READY" : "STOPPED") + "\t" + args[1]);
        } finally { vm.detach(); }
    }
    private static void verify(BridgeSettings settings,String pid) throws Exception {
        try(Socket peer=new Socket()){
            peer.connect(new java.net.InetSocketAddress("127.0.0.1",settings.port()),3000);
            String[] challenge=Protocol.readFrame(peer,5000).split("\t",-1);
            if(challenge.length!=3 || !challenge[0].equals("CHALLENGE") || !challenge[1].equals("1"))throw new IllegalStateException("Invalid UI bridge challenge.");
            String nonce=Protocol.nonce();
            Protocol.writeFrame(peer,"HELLO\t1\tfrontend\t"+nonce+"\t"+Protocol.proof(settings.key(),Protocol.clientTranscript(challenge[2],nonce)));
            String[] hello=Protocol.readFrame(peer,5000).split("\t",-1);
            if(hello.length!=5 || !hello[0].equals("HELLO") || !hello[3].equals("fabric-1.21.11-ui") || !Protocol.verifyProof(Protocol.proof(settings.key(),Protocol.serverTranscript(challenge[2],nonce,hello[3])),hello[4]))throw new IllegalStateException("UI bridge authentication failed.");
            Protocol.writeFrame(peer,"IDENTIFY\t1");String[] identity=Protocol.readFrame(peer,5000).split("\t",-1);
            if(identity.length!=4 || !identity[2].equals(pid) || !Protocol.verifyProof(Protocol.proof(settings.key(),"identity|1|"+challenge[2]+"|"+nonce+"|"+pid),identity[3]))throw new IllegalStateException("UI bridge belongs to another process or has an invalid identity proof.");
            Protocol.writeFrame(peer,"STATUS\t1");String[] state=Protocol.readFrame(peer,5000).split("\t",-1);
            if(state.length!=5 || !state[0].equals("UI") || !state[2].equals(pid) || !state[3].equals("3"))throw new IllegalStateException("The client did not confirm the three-module registry.");
            Protocol.writeFrame(peer,"BYE\t1");Protocol.readFrame(peer,2000);
        }
    }
}
