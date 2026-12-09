package dev.fabricbridge.ui;
import dev.fabricbridge.bootstrap.UiFrameBridge;
import dev.fabricbridge.protocol.Protocol;
import java.util.HexFormat;
import java.util.concurrent.atomic.AtomicInteger;
import dev.fabricbridge.settings.BridgeSettings;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.file.Files;

@SuppressWarnings("try")
public final class UiBridgeSelfTest {
    private UiBridgeSelfTest() { }
    public static void main(String[] args) throws Exception {
        AtomicInteger count=new AtomicInteger();Runnable callback=count::incrementAndGet;
        UiFrameBridge.render();UiFrameBridge.install(callback);UiFrameBridge.render();
        try{UiFrameBridge.install(callback);throw new AssertionError("Duplicate frame callback accepted");}catch(IllegalStateException expected){}
        UiFrameBridge.remove(()->{});UiFrameBridge.render();
        UiFrameBridge.remove(callback);UiFrameBridge.render();
        UiFrameBridge.install(callback);UiFrameBridge.render();UiFrameBridge.remove(callback);
        if(count.get()!=3)throw new AssertionError("Frame callback cleanup or reinstallation failed");
        byte[] key=HexFormat.of().parseHex("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");
        String server="1".repeat(64),client="2".repeat(64);
        if(!Protocol.proof(key,Protocol.clientTranscript(server,client)).equals("55d9c228b7af53da1d902d3635fe7fcff74a1366f15baea254731faca2d027ee"))throw new AssertionError("Protocol interoperability changed");
        int port;try(ServerSocket available=new ServerSocket(0)){port=available.getLocalPort();}
        var config=Files.createTempFile("drip-status-test-",".properties");
        try{
            Files.writeString(config,"port="+port+"\ntoken="+HexFormat.of().formatHex(key)+"\n");
            try(UiServer status=new UiServer(BridgeSettings.load(config),"test-three-modules",()->false,()->3);Socket peer=new Socket("127.0.0.1",port)){
                String nonce=Protocol.readFrame(peer,5000).split("\t")[2];
                Protocol.writeFrame(peer,"HELLO\t1\tfrontend\t"+client+"\t"+Protocol.proof(key,Protocol.clientTranscript(nonce,client)));Protocol.readFrame(peer,5000);
                Protocol.writeFrame(peer,"STATUS\t1");String[] fields=Protocol.readFrame(peer,5000).split("\t");
                if(!fields[0].equals("UI") || !fields[3].equals("3"))throw new AssertionError("Status did not expose the registered module count");
                Protocol.writeFrame(peer,"BYE\t1");Protocol.readFrame(peer,5000);
            }
        }finally{Files.deleteIfExists(config);}
        System.out.println("UI frame lifecycle, protocol interoperability and three-module status checks passed.");
    }
}
