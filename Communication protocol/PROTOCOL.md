# UI status protocol 1

The status server binds IPv4 `127.0.0.1`. The launcher checks the peer's identity and the three-module registry before displaying success. Gameplay controls use the native menu and JNI, rather than this status connection.

Frames are LF-terminated printable ASCII with TAB-separated fields. CR, non-ASCII and control bytes other than TAB/LF are rejected. The maximum payload is 512 bytes excluding LF. A five-second deadline covers the complete handshake frame; subsequent complete-frame deadlines are ten seconds. Nonces are 32 random bytes encoded as 64 lowercase hexadecimal characters. Proofs use HMAC-SHA256 with the 32-byte shared key, also lowercase hexadecimal. Proof comparison is constant-time.

## Authentication

The server sends:

```text
CHALLENGE\t1\t<server-nonce>\n
```

The frontend sends:

```text
HELLO\t1\tfrontend\t<client-nonce>\t<client-proof>\n
```

`client-proof` signs the exact ASCII text `client|1|<server-nonce>|<client-nonce>`.

The server verifies it and replies:

```text
HELLO\t1\tagent\t<adapter-id>\t<server-proof>\n
```

`server-proof` signs `server|1|<server-nonce>|<client-nonce>|<adapter-id>`. Adapter IDs are `fabric-1.21.11-ui` for the in-game GUI and `standalone-ui` for the protocol harness. The launcher requires the in-game adapter. Both hello messages include the protocol version. Fresh nonces bind proofs to this connection.

## Authenticated commands

Each request is exactly two fields: command and version `1`.

| Request | Response |
| --- | --- |
| `IDENTIFY\t1` | `IDENTITY\t1\t<pid>\t<proof>` |
| `STATUS\t1` | `UI\t1\t<pid>\t<module-count>\t<open-or-closed>` |
| `PING\t1` | `PONG\t1` |
| `BYE\t1` | `BYE\t1`, followed by connection closure |

The identity proof signs `identity|1|<server-nonce>|<client-nonce>|<pid>`. The launcher verifies this proof and the exact selected process ID, so an unrelated listener on the configured port cannot satisfy startup verification. The attached client reports `3` modules. The dependency-free standalone protocol harness reports `0` because it loads no native registry or gameplay runtime. Menu state is `open` or `closed`; closing the menu keeps the agent available, while unloading closes the listener.

There are no `SYNC`, `SET`, settings mutation or lifecycle commands over the status socket. Native `ModuleManager` dispatches validated settings and lifecycle events by stable module ID through `NativeUi.tick(ModuleRuntime)` on `END_CLIENT_TICK`.

## Failure and shutdown

Malformed commands and failed authentication receive a best-effort error frame before closure:

```text
ERROR\t<code>\t<readable-message>\n
```

Current codes are `AUTH` and `PROTOCOL`. Unsupported versions are rejected. EOF, socket failures and frame timeouts also close the session. Errors never include configuration contents, tokens or received proofs.

The listener allows eight accepted/queued sessions and four concurrent workers. Failed sessions release their sockets/slots and do not stop the listener. GUI unload or Minecraft shutdown closes the listener and all sessions, stops the workers, removes the render callback and releases native UI resources. A normal disconnect (`BYE`) leaves the server available for reconnection.

## Configuration

The default private file is `%LOCALAPPDATA%\FabricBridge\bridge.properties`:

```properties
port=39847
token=<64 locally generated hexadecimal characters>
```

The launcher creates a missing file using a random secret and protected owner-only Windows DACL, preserving existing files. `Configuration/Initialize-Configuration.ps1` supports explicit paths/ports. Both ends must use the same file. A helper receives its path, never its secret.

Authentication proves possession of the shared local key; traffic is not encrypted. This listener is for same-machine communication and must remain on loopback. One configuration/port serves one active game instance.

For the standalone test server, use Java 21:

```powershell
& "$env:JAVA_HOME\bin\java.exe" -jar .\build\rain-java\libs\rain-ui-agent-0.2.0.jar --standalone
```

Generate its configuration first with `Configuration/Initialize-Configuration.ps1`. Press Enter to shut down the standalone server. `scripts/Test-Integration.ps1` creates an isolated configuration and verifies the complete exchange, payload hashes, invalid authentication and shutdown.
