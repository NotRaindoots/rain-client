# RAIN client

RAIN is a Windows x64 utility client for **Minecraft Fabric 1.21.11**, with an Internal native menu and a Java 21/JNI adapter. It adapts the supplied reference launcher and ClickGUI presentation with RAIN branding. All modules are disabled by default and have optional keybinds. Native metadata, typed settings and profiles connect to a shared Java gameplay runtime on client ticks.

## Modules

| Module | Category | What it does |
| --- | --- | --- |
| **AutoTotem** | Utility | Equips a totem in the offhand from the hotbar or main inventory, either continuously or at low health. Optional Switch Back restores the previous offhand item after health recovers. |
| **AutoAnchor** | Combat | Selects an enemy and a suitable position, places a respawn anchor, confirms optional protective cover, charges it with glowstone, and detonates it in dimensions where anchors explode. Target damage, self damage and reach checks gate actions. |
| **AutoCrystal** | Combat | Scores valid crystal placements and existing crystals, places on supported bases, and attacks suitable crystals. Separate place/break toggles, damage limits, reach checks and confirmations control its actions. |

The modules share inventory ownership, timing, targeting, placement validation and explosion-damage helpers. AutoTotem takes inventory priority over the combat modules. Settings and keybinds are saved in profiles. See [the module developer guide](docs/MODULES.md) for the implementation pattern, file locations and detailed behavior.

The loading backend uses Java 21 Attach and a normal JNI library load. It does not include the reference's native manual mapper, thread hijacking, capture exclusion, header wiping, self-rewriting executable or self-deletion. The original loader presentation is retained around this backend. See `SOURCE-NOTICE.md` for copied files and integration changes.

## Build

Install a Windows x64 **JDK 21**, **Visual Studio 2022 or 2026 Build Tools** with **Desktop development with C++**, a **Windows SDK**, and **C++ CMake tools**. Initial dependency resolution requires internet access.

From PowerShell in this folder:

```powershell
.\scripts\Build.ps1 -Test
```

The script locates JDK 21 and Visual Studio without changing global environment variables. Set `$env:JAVA_HOME` first for a custom JDK location. Java intermediates use `%LOCALAPPDATA%/RAIN-Build/` to avoid OneDrive file locks; release artifacts are copied to the paths below. Override with `-JavaBuildDirectory PATH` if needed.

Outputs:

```text
build/bin/RAIN Loader.exe                 Standalone loader with embedded payloads
build/bin/rain-ui-internal.dll            Native in-game Dear ImGui/OpenGL GUI
build/bin/rain-ui-preview.exe             External/overlay preview host
build/rain-java/libs/rain-ui-agent-0.2.0.jar
```

The script also updates the former `build/native/Frontend/FabricBridge.exe` output to the new loader and preserves the previous executable and JAR in the backup below. The loader can run by itself; its matching agent, DLL, preview executable and HTML are embedded. Extracted payloads use a persistent SHA-256 cache under `%LOCALAPPDATA%\FabricBridge\rain-ui-payloads` and are checked against the embedded bytes.

Manual build with JDK 21 selected and CMake on `PATH`:

```powershell
.\gradlew.bat --project-cache-dir .gradle-rain-ui --no-daemon build
cmake -S . -B build/rain -G 'Visual Studio 17 2022' -A x64
cmake --build build/rain --config Release --parallel
ctest --test-dir build/rain -C Release --output-on-failure
.\scripts\Test-Integration.ps1 -JavaPath "$env:JAVA_HOME\bin\java.exe"
```

Use `Visual Studio 18 2026` for VS 2026. Gradle writes to `build/rain-java`, so Java cleaning does not remove native outputs or backups. C++ targets use C++17 and the static MSVC runtime. The Java agent targets Java 21 and Fabric Minecraft 1.21.11.

## Run

1. Start **Fabric Minecraft 1.21.11** using **Java 21** and **Fabric API**; this project is built against Loader 0.20.1 and Fabric API 0.141.7+1.21.11. Wait for the title screen. The agent JAR does not need to be in `mods` and has no Fabric mod startup entrypoint.
2. Run `build/bin/RAIN Loader.exe`.
3. Keep **Internal** selected, choose the Minecraft instance, and click **INJECT**. The launcher reports success only after the game-thread startup completes, an authenticated protocol hello succeeds, the selected PID is verified, and the server confirms the three-module registry.
4. The loader closes after its success animation. The original-style ClickGUI opens in Minecraft. **Right Shift** toggles it; the settings gear can change that key. Settings include theme hue, background and Sidebar / ClickGUI / Panel layouts.
5. Use the power icon next to search to unload the GUI. It removes the window subclass and frame callback, releases GPU resources, saves preferences, closes the local listener and restores cursor ownership. It does not delete files. Closing Minecraft also performs cleanup.

The loader offers **Internal** attachment. Choose the Minecraft instance and click **INJECT** to open the in-game RAIN menu.

Only one game can use a particular bridge configuration/port at a time. The default is `%LOCALAPPDATA%\FabricBridge\bridge.properties`, port `39847`. A missing configuration is created with a random 32-byte secret and an owner-only DACL; existing configurations are preserved. No secret is placed in command-line arguments or error messages.

For a different port/configuration:

```powershell
.\Configuration\Initialize-Configuration.ps1 -Port 39848 -Path 'C:\private\bridge.properties'
& '.\build\bin\RAIN Loader.exe' --config 'C:\private\bridge.properties'
```

Command-line actions:

```powershell
& '.\build\bin\RAIN Loader.exe' --list-games
& '.\build\bin\RAIN Loader.exe' --attach 12345
& '.\build\bin\RAIN Loader.exe' --unload 12345
& '.\build\bin\RAIN Loader.exe' --extract-agent
& '.\build\bin\RAIN Loader.exe' --extract-internal
```

`--java PATH`, `--agent PATH`, `--library PATH` and `--config PATH` override discovery/embedded payloads. `--pid N` preselects the game; `--pid N --mode internal` starts Internal attachment. Restart Minecraft after changing either agent or native-library builds. Ordinary JVM agent classes and the loaded DLL remain resident until JVM exit; unloading stops their behavior and releases owned resources. Loading the same build again is supported.

## State and lifecycle

The menu talks to `core/client.*`, whose registry contains AutoTotem, AutoAnchor and AutoCrystal. Stable module and setting IDs connect the menu, profiles and Java gameplay runtime. Presentation-only settings are kept outside the registry. The local friend list is shared with target selection.

UI preferences and profiles live in `%LOCALAPPDATA%\RAIN-UI\profiles`; sidebar panel positions/open states use `menu.json`, and the local friend list uses `friends.txt` in that same data directory. `RAIN_UI_DATA_DIR` can isolate these files for testing. Invalid profile settings fall back to valid defaults/ranges.

All version-specific Java/Fabric/Minecraft access is under `agent/.../adapter/fabric12111` behind `GameAdapter` and `GameAccess`. Gameplay updates run on client ticks; disable, death, world changes and unload cancel pending actions. Startup, frame rendering and shutdown execute on the client/render thread. A reversible Java instrumentation callback runs immediately before window buffer swapping. The GUI has a separate OpenGL context, preserving Minecraft's rendering state. Its window subclass captures input while the menu is open and forwards normal input when closed.

Localhost communication is mutually authenticated HMAC-SHA256 protocol 1. It supports hello, process identity, UI status, heartbeat and goodbye, with bounded frames, sessions and timeouts. There are no module mutation commands. Full framing is in `Communication protocol/PROTOCOL.md`.

## Source layout

```text
loader/                   Imported launcher presentation + normal JVM attachment host
internal/                 Original ClickGUI/backdrop + JNI rendering and input lifecycle
core/                     Native metadata, typed settings, profiles, lifecycle and theme
modules/                  Per-module definitions and shared definition helpers
agent/src/main/java/      Java 21 agent, authenticated status server, GameAdapter
  .../adapter/fabric12111/ Minecraft 1.21.11 implementation and reversible frame hook
  .../gameplay/            Shared services and separate module state machines
agent/src/bridge/java/    Tiny bootstrap-loader frame dispatcher
Communication protocol/  Shared framing/HMAC implementation and wire specification
Configuration/            Private local bridge configuration
overlay/                  DX11 renderer, preview host, read-only game-window discovery
web/                      Original web UI presentation with local-only empty state
vendor/                   Copied Dear ImGui and nlohmann sources/licenses
scripts/                  Build and connection checks
tests/                    Three-module registry, lifecycle, keybind and profile checks
docs/MODULES.md            Module pattern, shared helpers, reference differences and checklist
```

## Verification and previous build

`Build.ps1 -Test` compiles both toolchains and runs Java frame/crypto checks and deterministic gameplay simulations, native registry/lifecycle/profile/keybind checks, exact embedded-payload verification, mutual authentication, nonce-bound PID verification, heartbeat, invalid-auth rejection and clean server shutdown. Its protocol report is `build/test-results/ui-only-integration.txt`; that dependency-free standalone harness correctly reports zero modules. The attached client reports three. The completed automated run passed 84 gameplay/settings assertions. Live checks covered attachment, module keybind routing, profile loading, AutoTotem main-inventory and hotbar swaps, low-health activation, recovery restoration, death/respawn, unload and same-build reattachment. AutoAnchor and AutoCrystal combat against enemy players has not been verified live.

For a separate live Fabric instance with Fabric API only and no preloaded bridge:

```powershell
.\gradlew.bat --project-cache-dir .gradle-rain-ui --no-daemon runAttachmentTestClient
```

It uses `run-attach-test/`. This development launcher uses an offline test identity; Realms login errors in that instance do not indicate a GUI connection failure. Build outputs, local bridge tokens, logs, player caches and test worlds are excluded from version control.

Local legacy backups under `build/backups/` are excluded from both the active build and the repository. Third-party source provenance and license notices are recorded in [SOURCE-NOTICE.md](SOURCE-NOTICE.md).
