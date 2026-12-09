package dev.fabricbridge.adapter;
import java.nio.file.Path;

/** Lifecycle boundary for a version-specific client-thread adapter. */
public interface GameAdapter extends AutoCloseable {
    void open(Path library) throws Exception;
    int render();
    void tick();
    int moduleCount();
    @Override void close();
}
