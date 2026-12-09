package dev.fabricbridge.protocol;

import java.io.ByteArrayOutputStream;
import java.io.EOFException;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.Socket;
import java.net.SocketTimeoutException;
import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.MessageDigest;
import java.security.SecureRandom;
import java.util.HexFormat;
import java.util.concurrent.TimeUnit;
import javax.crypto.Mac;
import javax.crypto.spec.SecretKeySpec;

public final class Protocol {
    public static final String VERSION = "1";
    public static final int MAX_FRAME_BYTES = 512;
    public static final int HANDSHAKE_TIMEOUT_MS = 5000;
    public static final int IDLE_TIMEOUT_MS = 10000;
    private static final SecureRandom RANDOM = new SecureRandom();

    private Protocol() { }

    public static String nonce() {
        byte[] bytes = new byte[32];
        RANDOM.nextBytes(bytes);
        return HexFormat.of().formatHex(bytes);
    }

    public static boolean isHex32(String value) {
        return value.matches("[0-9a-f]{64}");
    }

    public static String proof(byte[] key, String transcript) {
        try {
            Mac mac = Mac.getInstance("HmacSHA256");
            mac.init(new SecretKeySpec(key, "HmacSHA256"));
            return HexFormat.of().formatHex(mac.doFinal(transcript.getBytes(StandardCharsets.US_ASCII)));
        } catch (GeneralSecurityException exception) {
            throw new IllegalStateException("Java runtime does not support HMAC-SHA256.", exception);
        }
    }

    public static boolean verifyProof(String expected, String received) {
        return isHex32(received) && MessageDigest.isEqual(
                expected.getBytes(StandardCharsets.US_ASCII), received.getBytes(StandardCharsets.US_ASCII));
    }

    /** The deadline covers the complete frame, so a byte-at-a-time sender cannot hold a worker. */
    public static String readFrame(Socket socket, int timeoutMs) throws IOException {
        long deadline = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(timeoutMs);
        InputStream input = socket.getInputStream();
        ByteArrayOutputStream frame = new ByteArrayOutputStream();
        while (true) {
            long remaining = deadline - System.nanoTime();
            if (remaining <= 0) {
                throw new SocketTimeoutException("Frame deadline exceeded.");
            }
            socket.setSoTimeout((int) Math.max(1, TimeUnit.NANOSECONDS.toMillis(remaining)));
            int value = input.read();
            if (value == -1) {
                if (frame.size() == 0) {
                    return null;
                }
                throw new EOFException("Connection closed during a frame.");
            }
            if (value == '\n') {
                return frame.toString(StandardCharsets.US_ASCII);
            }
            validateByte(value, frame.size());
            frame.write(value);
        }
    }

    static void validateByte(int value, int bytesSoFar) throws ProtocolException {
        if ((value < 32 && value != '\t') || value > 126) {
            throw new ProtocolException("PROTOCOL", "Only printable ASCII, TAB and LF are accepted.");
        }
        if (bytesSoFar >= MAX_FRAME_BYTES) {
            throw new ProtocolException("PROTOCOL", "Frame exceeds 512 bytes.");
        }
    }

    public static void writeFrame(Socket socket, String frame) throws IOException {
        OutputStream output = socket.getOutputStream();
        byte[] bytes = frame.getBytes(StandardCharsets.US_ASCII);
        for (int index = 0; index < bytes.length; index++) {
            validateByte(bytes[index] & 0xff, index);
        }
        output.write(bytes);
        output.write('\n');
        output.flush();
    }

    public static String clientTranscript(String serverNonce, String clientNonce) {
        return "client|" + VERSION + "|" + serverNonce + "|" + clientNonce;
    }

    public static String serverTranscript(String serverNonce, String clientNonce, String adapter) {
        return "server|" + VERSION + "|" + serverNonce + "|" + clientNonce + "|" + adapter;
    }
}
