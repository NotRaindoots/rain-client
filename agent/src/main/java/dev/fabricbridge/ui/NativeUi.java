package dev.fabricbridge.ui;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.HexFormat;

public final class NativeUi {
    private static String loadedDigest;
    private NativeUi() { }
    public static void load(Path library) throws Exception {
        String digest=HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(Files.readAllBytes(library)));
        if(loadedDigest!=null && !loadedDigest.equals(digest)) throw new IllegalStateException("Another native UI build is already loaded. Restart Minecraft before updating it.");
        if(loadedDigest==null) { System.load(library.toRealPath().toString()); loadedDigest=digest; }
    }
    public static native void start();
    public static native int render();
    public static native void stop();
    public static native void tick(dev.fabricbridge.gameplay.ModuleRuntime runtime);
    public static native void cleanup(dev.fabricbridge.gameplay.ModuleRuntime runtime);
    public static native int moduleCount();
    public static native String friends();
    public static native void preview(float[] lines,int[] colors);
}
