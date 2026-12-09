package dev.fabricbridge.ui;
import dev.fabricbridge.protocol.Protocol;
import dev.fabricbridge.protocol.ProtocolException;
import dev.fabricbridge.settings.BridgeSettings;
import java.io.IOException;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Semaphore;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;
import java.util.function.IntSupplier;

/** Authenticated loopback status only. No module commands or gameplay API. */
public final class UiServer implements AutoCloseable {
    private final BridgeSettings settings;
    private final String adapter;
    private final BooleanSupplier menu;
    private final IntSupplier moduleCount;
    private final ServerSocket listener;
    private final Set<Socket> sockets=ConcurrentHashMap.newKeySet();
    private final Semaphore slots=new Semaphore(8);
    private final ExecutorService workers=Executors.newFixedThreadPool(4,Thread.ofPlatform().daemon().name("RAIN-UI-session-",0).factory());
    private final Thread acceptor;
    private volatile boolean running=true;
    public UiServer(BridgeSettings settings,String adapter,BooleanSupplier menu) throws IOException {
        this(settings,adapter,menu,()->0);
    }
    public UiServer(BridgeSettings settings,String adapter,BooleanSupplier menu,IntSupplier moduleCount) throws IOException {
        this.settings=settings;this.adapter=adapter;this.menu=menu;this.moduleCount=moduleCount;
        listener=new ServerSocket();
        try{listener.bind(new InetSocketAddress(InetAddress.getByName("127.0.0.1"),settings.port()),8);}
        catch(IOException failure){listener.close();workers.shutdownNow();throw new IOException("The configured localhost port is occupied. Stop the other client or choose another configuration.",failure);}
        acceptor=Thread.ofPlatform().daemon().name("RAIN-UI-listener").start(this::accept);
    }
    private void accept(){
        while(running)try{
            Socket peer=listener.accept();
            if(!slots.tryAcquire()){peer.close();continue;}
            sockets.add(peer);workers.execute(()->serve(peer));
        }catch(IOException | RuntimeException failure){if(running)System.err.println("[RAIN UI] Listener: "+failure.getMessage());}
    }
    private void serve(Socket peer){
        try{
            String serverNonce=Protocol.nonce();Protocol.writeFrame(peer,"CHALLENGE\t1\t"+serverNonce);
            String hello=Protocol.readFrame(peer,Protocol.HANDSHAKE_TIMEOUT_MS);
            if(hello==null)return;
            String[] fields=hello.split("\t",-1);
            if(fields.length!=5 || !fields[0].equals("HELLO") || !fields[1].equals("1") || !fields[2].equals("frontend") || !Protocol.isHex32(fields[3]))throw new ProtocolException("PROTOCOL","Malformed hello; expected protocol 1.");
            String proof=Protocol.proof(settings.key(),Protocol.clientTranscript(serverNonce,fields[3]));
            if(!Protocol.verifyProof(proof,fields[4]))throw new ProtocolException("AUTH","Authentication failed. Select the same configuration.");
            Protocol.writeFrame(peer,"HELLO\t1\tagent\t"+adapter+"\t"+Protocol.proof(settings.key(),Protocol.serverTranscript(serverNonce,fields[3],adapter)));
            while(running){
                String line=Protocol.readFrame(peer,Protocol.IDLE_TIMEOUT_MS);if(line==null)return;
                String[] command=line.split("\t",-1);
                if(command.length!=2 || !command[1].equals("1"))throw new ProtocolException("PROTOCOL","Expected IDENTIFY, STATUS, PING or BYE with protocol 1.");
                String pid=Long.toString(ProcessHandle.current().pid());
                switch(command[0]){
                    case "IDENTIFY" -> Protocol.writeFrame(peer,"IDENTITY\t1\t"+pid+"\t"+Protocol.proof(settings.key(),"identity|1|"+serverNonce+"|"+fields[3]+"|"+pid));
                    case "STATUS" -> Protocol.writeFrame(peer,"UI\t1\t"+pid+"\t"+moduleCount.getAsInt()+"\t"+(menu.getAsBoolean()?"open":"closed"));
                    case "PING" -> Protocol.writeFrame(peer,"PONG\t1");
                    case "BYE" -> {Protocol.writeFrame(peer,"BYE\t1");return;}
                    default -> throw new ProtocolException("PROTOCOL","Module controls use the native menu; this connection provides status only.");
                }
            }
        }catch(IOException failure){
            if(failure instanceof ProtocolException protocol)try{Protocol.writeFrame(peer,"ERROR\t"+protocol.code()+"\t"+protocol.getMessage());}catch(IOException ignored){}
        }finally{sockets.remove(peer);try{peer.close();}catch(IOException ignored){}slots.release();}
    }
    @Override public void close(){
        running=false;try{listener.close();}catch(IOException ignored){}
        for(Socket peer:sockets)try{peer.close();}catch(IOException ignored){}
        workers.shutdownNow();
        try{acceptor.join(2000);workers.awaitTermination(2000,TimeUnit.MILLISECONDS);}catch(InterruptedException interrupted){Thread.currentThread().interrupt();}
    }
}
