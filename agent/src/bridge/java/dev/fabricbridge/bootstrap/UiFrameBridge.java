package dev.fabricbridge.bootstrap;
/** JDK-only class shared with the game through the bootstrap loader. */
public final class UiFrameBridge {
    private static volatile Runnable callback;
    private UiFrameBridge() { }
    public static synchronized void install(Runnable value){if(callback!=null)throw new IllegalStateException("An internal GUI frame callback is already installed.");callback=value;}
    public static synchronized void remove(Runnable value){if(callback==value)callback=null;}
    public static void render(){Runnable current=callback;if(current!=null)current.run();}
}
