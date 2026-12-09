package dev.fabricbridge.adapter.fabric12111;
import java.io.InputStream;
import java.lang.instrument.ClassFileTransformer;
import java.lang.instrument.Instrumentation;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.ProtectionDomain;
import java.util.Arrays;
import java.util.jar.JarFile;
import net.minecraft.client.util.Window;
import net.minecraft.client.util.tracy.TracyFrameCapturer;
import org.objectweb.asm.ClassReader;
import org.objectweb.asm.ClassVisitor;
import org.objectweb.asm.ClassWriter;
import org.objectweb.asm.MethodVisitor;
import org.objectweb.asm.Opcodes;
import org.objectweb.asm.Type;

@SuppressWarnings("try")
final class FrameHook implements AutoCloseable {
    private static Class<?> bridge;
    private static JarFile archive;
    private final Instrumentation instrumentation;
    private final Runnable callback;
    private final ClassFileTransformer transformer;
    private boolean registered,restore;
    private volatile boolean patched;
    private FrameHook(Instrumentation instrumentation,Runnable callback) {
        this.instrumentation=instrumentation;this.callback=callback;
        Method method=Arrays.stream(Window.class.getDeclaredMethods()).filter(candidate->candidate.getReturnType()==void.class && candidate.getParameterCount()==1 && candidate.getParameterTypes()[0]==TracyFrameCapturer.class).findFirst().orElseThrow(()->new IllegalStateException("Minecraft 1.21.11's swap method did not match."));
        String target=Window.class.getName().replace('.','/'),descriptor=Type.getMethodDescriptor(method);
        transformer=new ClassFileTransformer(){
            @Override public byte[] transform(ClassLoader loader,String name,Class<?> type,ProtectionDomain domain,byte[] bytes){
                if(!target.equals(name))return null;
                ClassReader reader=new ClassReader(bytes);ClassWriter writer=new ClassWriter(reader,ClassWriter.COMPUTE_MAXS);
                reader.accept(new ClassVisitor(Opcodes.ASM9,writer){
                    @Override public MethodVisitor visitMethod(int access,String name,String desc,String signature,String[] exceptions){
                        MethodVisitor original=super.visitMethod(access,name,desc,signature,exceptions);
                        if(!name.equals(method.getName()) || !desc.equals(descriptor))return original;
                        patched=true;
                        return new MethodVisitor(Opcodes.ASM9,original){@Override public void visitCode(){super.visitCode();super.visitMethodInsn(Opcodes.INVOKESTATIC,"dev/fabricbridge/bootstrap/UiFrameBridge","render","()V",false);}};
                    }
                },0);return writer.toByteArray();
            }
        };
    }
    static FrameHook install(Instrumentation instrumentation,Runnable callback) throws Exception {
        if(!instrumentation.isRetransformClassesSupported() || !instrumentation.isModifiableClass(Window.class))throw new IllegalStateException("This Java 21 runtime does not allow the GUI frame hook.");
        loadBridge(instrumentation);
        FrameHook hook=new FrameHook(instrumentation,callback);
        try {
            bridge.getMethod("install",Runnable.class).invoke(null,callback);
            instrumentation.addTransformer(hook.transformer,true);hook.registered=true;hook.restore=true;
            instrumentation.retransformClasses(Window.class);
            if(!hook.patched)throw new IllegalStateException("The GUI frame hook was not installed.");
            return hook;
        }catch(Exception | LinkageError error){try{hook.close();}catch(Exception cleanup){error.addSuppressed(cleanup);}throw error;}
    }
    private static void loadBridge(Instrumentation instrumentation) throws Exception {
        if(bridge!=null)return;
        try{bridge=Class.forName("dev.fabricbridge.bootstrap.UiFrameBridge",true,null);}
        catch(ClassNotFoundException missing){
            Path path=Files.createTempFile("drip-ui-frame-",".jar");path.toFile().deleteOnExit();
            try(InputStream resource=FrameHook.class.getResourceAsStream("/META-INF/fabricbridge/ui-frame-bridge.jar")){
                if(resource==null)throw new IllegalStateException("The GUI frame dispatcher is missing. Rebuild the agent.");
                Files.copy(resource,path,java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            }
            archive=new JarFile(path.toFile());instrumentation.appendToBootstrapClassLoaderSearch(archive);
            bridge=Class.forName("dev.fabricbridge.bootstrap.UiFrameBridge",true,null);
        }
    }
    @Override public void close() throws Exception {
        bridge.getMethod("remove",Runnable.class).invoke(null,callback);
        if(registered){instrumentation.removeTransformer(transformer);registered=false;}
        if(restore){instrumentation.retransformClasses(Window.class);restore=false;}
    }
}
