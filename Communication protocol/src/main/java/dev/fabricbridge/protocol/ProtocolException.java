package dev.fabricbridge.protocol;

import java.io.IOException;

public final class ProtocolException extends IOException {
    private static final long serialVersionUID = 1L;
    private final String code;

    public ProtocolException(String code, String message) {
        super(message);
        this.code = code;
    }

    public String code() {
        return code;
    }
}
