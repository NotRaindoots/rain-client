package dev.fabricbridge.adapter.fabric12111;

import java.lang.instrument.Instrumentation;
import java.lang.reflect.InvocationTargetException;
import java.net.URL;
import java.net.URLClassLoader;
import java.nio.file.Path;

/** JDK-only entry on the system loader; game-linked classes are loaded beside Knot. */
public final class AttachedFabricBootstrap {
    private static Class<?> clientEntry;
    private AttachedFabricBootstrap() { }
    public static synchronized void perform(String operation, Path configuration, Path library, Instrumentation instrumentation) throws Exception {
        if (clientEntry == null) {
            ClassLoader gameLoader = null;
            for (Class<?> loaded : instrumentation.getAllLoadedClasses()) {
                if (loaded.getName().equals("net.minecraft.class_310") || loaded.getName().equals("net.minecraft.client.MinecraftClient")) {
                    gameLoader = loaded.getClassLoader(); break;
                }
            }
            if (gameLoader == null) { throw new IllegalStateException("Minecraft is not initialized. Wait for its title screen and retry."); }
            String entry = "dev.fabricbridge.adapter.fabric12111.UiClient";
            for (Class<?> loaded : instrumentation.getAllLoadedClasses()) {
                if (loaded.getName().equals(entry) && loaded.getClassLoader() == gameLoader) { clientEntry = loaded; break; }
            }
            if (clientEntry == null) {
                URL location = AttachedFabricBootstrap.class.getProtectionDomain().getCodeSource().getLocation();
                // Parent-first loading would resolve this JAR from the system agent search path,
                // whose loader cannot resolve Minecraft classes. Keep our implementation together.
                ClassLoader isolated = new URLClassLoader(new URL[]{location}, gameLoader) {
                    @Override protected Class<?> loadClass(String name, boolean resolve) throws ClassNotFoundException {
                        synchronized (getClassLoadingLock(name)) {
                            Class<?> loaded = findLoadedClass(name);
                            if (loaded == null && name.startsWith("dev.fabricbridge.")) { loaded = findClass(name); }
                            if (loaded == null) { loaded = super.loadClass(name, false); }
                            if (resolve) { resolveClass(loaded); }
                            return loaded;
                        }
                    }
                };
                clientEntry = Class.forName(entry, true, isolated);
            }
        }
        try { clientEntry.getMethod(operation.equals("start") ? "attach" : "detach", Path.class, Path.class, Instrumentation.class)
                .invoke(null, configuration, library, instrumentation); }
        catch (InvocationTargetException exception) {
            Throwable cause = exception.getCause();
            if (cause instanceof Exception checked) { throw checked; }
            if (cause instanceof Error error) { throw error; }
            throw exception;
        }
    }
}
