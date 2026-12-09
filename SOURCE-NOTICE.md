# Imported presentation source

Reference: the user-supplied upstream client source folder. The imported presentation remains credited to that reference; RAIN is the name of this integration. The reference folder was read without modifying it. Personal filesystem paths are omitted from this repository. No reference client executables, DLLs or object files are used. The vendored ImGui examples include their upstream GLFW libraries; these are not linked into this build.

The launcher and internal menu use the original drawing code with RAIN branding and an Internal-only loader. Fonts, vector icons, animations, category headings and controls derive from the supplied presentation. The following files were copied, with changes described below. `source-manifest.json` records the reference and resulting SHA-256 hashes.

The integration uses the `rain` C++ namespace and RAIN names for build targets, window identifiers, data directories and embedded payloads. Third-party source and license notices remain unchanged.

| Active file | Origin | Changes |
| --- | --- | --- |
| `loader/ui.cpp`, `loader/ui.h` | Same reference paths | RAIN branding, an Internal-only card layout, retry handling and three-module/local footer. |
| `internal/menu.cpp` | Same path | Separate UI preferences, conditional module settings, unit labels, validated sliders, layout selector, normal-unload tooltip and font fallback. Original menu rendering retained. |
| `internal/blur.cpp`, `internal/blur.h` | Same paths | Explicit shader/program/framebuffer cleanup for normal unload. |
| `core/theme.cpp`, `core/theme.h`, `core/theme_ui.h` | Same paths | Theme unchanged; font file existence checks avoid missing-font errors. |
| `core/keys.h` | Same path | Macro guards only; original GLFW/Win32 mapping retained. |
| `core/friends.h`, `core/module.h` | Same paths | Extended module/setting data model, defaults, lifecycle dispatch and registration validation. |
| `overlay/dx11.cpp` | Same path | Original renderer retained. |
| `web/index.html` | Same path | Original HTML/CSS/UI renderer; backend replaced by local-only, zero-module preview state. |
| `vendor/imgui/`, `vendor/nlohmann/` | Same directories | Provided third-party source retained; only required ImGui backends are built. |

`core/client.*`, `core/util.h`, `core/webgui.h`, `loader/main.cpp`, `loader/attachment.*`, `internal/renderer.cpp`, `internal/input.cpp`, `overlay/window.cpp` and `overlay/preview.cpp` integrate the native UI and normal JVM attachment. `core/module.cpp`, `modules/` and `agent/.../gameplay/` implement the requested three-module runtime after comparing the supplied reference declarations and behaviors. Reference logic was inspected; its broad module registry and native game/packet managers were not copied. The original mapper and payload concealing code are not part of this build. The manifest hashes cover the listed copied presentation files, not newly authored files.

The Java 21 agent and authenticated protocol adapt this project's normal Attach mechanism to the GUI. Minecraft-specific access stays behind the version adapter and `GameAccess`; shared behaviors execute on client ticks. The native GUI is loaded with `System.load`; it owns an isolated OpenGL context, ordinary window subclass, and reversible Java render callback. The power icon cleans up gameplay and stops the GUI; it does not self-delete or rewrite the loader.

Dear ImGui's MIT license is retained at `vendor/imgui/LICENSE.txt`; nlohmann JSON's MIT notice is embedded at the top of `vendor/nlohmann/json.hpp`. No root license was present in the supplied upstream source folder; this notice records provenance and does not grant additional redistribution rights.

Local legacy source/binary backups remain under `build/backups/` and are excluded from this repository and the active build.
