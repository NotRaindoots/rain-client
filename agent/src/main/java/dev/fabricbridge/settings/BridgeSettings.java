package dev.fabricbridge.settings;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.HexFormat;
import java.util.Map;

/** Shared, deliberately small key=value format also read by the C++ frontend. */
public final class BridgeSettings {
    private final int port;
    private final byte[] key;

    private BridgeSettings(int port, byte[] key) {
        this.port = port;
        this.key = key.clone();
    }

    public int port() {
        return port;
    }

    public byte[] key() {
        return key.clone();
    }

    public static Path defaultPath() {
        String configured = System.getProperty("fabricbridge.config");
        if (configured != null && !configured.isBlank()) {
            return Path.of(configured);
        }
        String local = System.getenv("LOCALAPPDATA");
        return local != null && !local.isBlank()
                ? Path.of(local, "FabricBridge", "bridge.properties")
                : Path.of(System.getProperty("user.home"), ".fabricbridge", "bridge.properties");
    }

    public static BridgeSettings load(Path path) throws IOException {
        if (!Files.isRegularFile(path)) {
            throw new IOException("Configuration file not found: " + path
                    + ". Run Configuration/Initialize-Configuration.ps1 first.");
        }
        if (Files.size(path) > 4096) {
            throw new IOException("Configuration exceeds 4096 bytes: " + path);
        }
        Map<String, String> values = new HashMap<>();
        for (String source : Files.readAllLines(path, StandardCharsets.UTF_8)) {
            String line = source.strip();
            if (line.isEmpty() || line.startsWith("#") || line.startsWith("!")) {
                continue;
            }
            int split = line.indexOf('=');
            if (split <= 0) {
                throw new IOException("Configuration must contain key=value lines.");
            }
            String name = line.substring(0, split).strip();
            String value = line.substring(split + 1).strip();
            if (!name.equals("port") && !name.equals("token")) {
                throw new IOException("Unknown configuration key: " + name);
            }
            if (values.putIfAbsent(name, value) != null) {
                throw new IOException("Duplicate configuration key: " + name);
            }
        }
        String portValue = values.getOrDefault("port", "39847");
        String token = values.get("token");
        if (!portValue.matches("[0-9]{1,5}")) {
            throw new IOException("Configuration port must be an integer from 1024 to 65535.");
        }
        int port = Integer.parseInt(portValue);
        if (port < 1024 || port > 65535) {
            throw new IOException("Configuration port must be from 1024 to 65535.");
        }
        if (token == null || !token.matches("[0-9a-fA-F]{64}")) {
            throw new IOException("Configuration token must contain exactly 64 hexadecimal characters.");
        }
        return new BridgeSettings(port, HexFormat.of().parseHex(token));
    }
}
