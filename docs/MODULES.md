# Module developer guide

The native `Module`, `Setting` and `ModuleManager` own module IDs, metadata, defaults, requested enabled state, keybinds and profile values. Java owns gameplay state machines. Minecraft classes appear only under `agent/src/main/java/dev/fabricbridge/adapter/fabric12111/`.

All three modules default to disabled with keybind `0` (unbound). Profiles can restore the user's enabled state. The RAIN loader offers Internal attachment, which owns the gameplay adapter.

## Files and registration

| Responsibility | Location |
| --- | --- |
| Typed native model, validation, lifecycle dispatch | `core/module.h`, `core/module.cpp` |
| Profiles, module toggles, keybind edges | `core/client.h`, `core/client.cpp` |
| Metadata and settings for each module | `modules/auto_totem.cpp`, `modules/auto_anchor.cpp`, `modules/auto_crystal.cpp` |
| Definition helpers for units and delay pairs | `modules/definitions.h` |
| Native controls, conditional settings | `internal/menu.cpp` |
| JNI tick, lifecycle, preview bridge | `internal/renderer.cpp`, `agent/.../ui/NativeUi.java` |
| Java runtime and shared services | `agent/src/main/java/dev/fabricbridge/gameplay/` |
| Separate gameplay implementations | `gameplay/modules/AutoTotem.java`, `AutoAnchor.java`, `AutoCrystal.java` |
| Version access and projected outlines | `adapter/fabric12111/Fabric12111GameAccess.java`, `GameplayPreview.java` |
| Tick registration and unloading | `adapter/fabric12111/UiClient.java`, `Fabric12111GameAdapter.java` |
| Native tests / gameplay simulations | `tests/module_runtime.cpp`, `agent/src/test/java/dev/fabricbridge/gameplay/GameplaySelfTest.java` |

`register_builtin_modules()` explicitly registers AutoTotem first, then AutoAnchor and AutoCrystal. `ModuleRuntime` associates the same IDs with Java implementations. An unknown runtime ID fails visibly. Registration rejects duplicate module or setting IDs; settings must use a module prefix.

## AutoTotem example

`registerAutoTotem()` declares ID `auto-totem`, display name `AutoTotem`, Utility category and a `Behavior`. Its defaults are Mode Always, Health 5 HP, Equip Delay 78 ms (0–500), Wait While Shielding true, Switch Back false and Recovery 16 HP. Health and recovery ranges are 1–19 and 2–20 HP; validation enforces recovery at least 1 HP above equip. Mode is stored as enum index 0/1 for Always/Low Health. Low Health uses actual health, excluding absorption; absorption participates in combat lethal-damage checks.

Settings retain the stable reference IDs `auto-totem-mode`, `-health`, `-delay`, `-wait-when-shielding` and `-switch-back`; recovery uses `auto-totem-recovery-health`. These exact IDs travel from the menu through profiles and JNI into `Settings`. Health, Switch Back and Recovery are conditional on Low Health mode. Each setting has type, stable ID, default, validation bounds, tooltip and numeric unit where applicable.

`AutoTotem` keeps named delay/verification state and the original offhand stack. A single vanilla `SWAP` click with button 40 moves a hotbar or main-inventory stack directly into the offhand, without a pickup cursor or scratch hotbar slot. Source and destination are reread before the click and on a subsequent tick. Recovery restores an exact matching saved stack wherever it remains in the inventory. A low-health episode ends only at the recovery threshold, preventing equip/restore loops. Repeated totem pops preserve the original saved item.

## Lifecycle and thread boundary

Window input changes requested enabled state; gameplay never runs from input or drawing. `ClientTickEvents.END_CLIENT_TICK` calls the version adapter, `NativeUi.tick()` and `ModuleManager::update()`. Native `Behavior` dispatches enable (0), disable (1), update (2) and cleanup (3) synchronously to `ModuleRuntime.dispatch(id, phase, validatedSettingsJson)`. Java `GameModule` starts and updates each state machine only while the session is valid and gameplay is unpaused.

Disable, an open screen/menu, death, disconnect, changed world and unload cancel module state and release inventory ownership. A new valid session starts fresh. The persistent Fabric event listener retains only the nullable `UiClient.game` dispatcher after unload; no stopped runtime is called. Native cleanup runs before the JNI GUI stops. Lifecycle states are separate from requested enabled states so rendering cannot execute gameplay.

`GameAccess` is the version-neutral API. Never add Minecraft imports to a behavior or shared service. The Fabric adapter rechecks the current screen handler, cursor stack, source stacks, selected slot, world state and interaction conditions before mutation. Inventory snapshots are client observations and remain subject to normal server corrections. Block confirmation explicitly excludes positions still in vanilla's pending prediction map; reading that map uses type-based reflection inside this adapter. Crystal spawn/removal confirmation uses server-provided entities.

## Shared services and combat rules

- `InventoryCoordinator`: exclusive owner, hotbar find/select/restore, one gameplay mutation per tick, action suppression and expiring leases. AutoTotem's rank 100 preempts combat rank 10, restores an owned hotbar selection when safe, and notifies the interrupted behavior. AutoAnchor abandons its sequence and rescans; AutoCrystal retains sent-request bookkeeping and rechecks the world. Manual slot changes abandon restoration. Action suppression survives interruption within the world.
- `Deadline`: monotonic milliseconds; randomized ranges are sampled once on entry to an action. Values are never rerolled while waiting. Updates occur at client tick cadence, typically 50 ms.
- `Targeting`: local/friend/dead/spectator/creative exclusions, configured target distance and bounded candidate rings. The selected target is checked again before actions.
- `ExplosionDamage`: shared power 5 anchor / power 6 crystal estimate, collision-shape exposure samples, difficulty, armor/toughness, Resistance, Protection and Blast Protection. Absorption is included in lethal self-damage capacity. Estimates are recomputed before placing and detonating/attacking; no optimistic hypothetical cover is included.
- `GameAccess.placement`, `blockInteraction`, `crystalPlacement`, `canAttack`: actual interaction attributes, visible reachable faces, world border/load/build limits, placement contexts and entity collisions. Supports are conservatively limited to ordinary full blocks without interactive behavior. Cover never clicks the anchor itself.

AutoAnchor follows Find Target → Select Position → Place Anchor → Optional Cover → Charge → Detonate → Reset. Existing anchors enter at Cover. Safe Cover requires the chosen block to be confirmed and still present; failure skips the attempt. Actions have two attempts, 1.5-second confirmation windows, a 7-second sequence cap and a 250-ms reset delay. The environment attribute is checked at the anchor position; dimensions where anchors work as respawn points are excluded. Detonation selects an empty slot, sword or totem, and refuses offhand glowstone that would intercept the interaction.

AutoCrystal scores placements and existing crystals separately by target minus self damage, while enforcing both damage limits. Placement uses obsidian/bedrock, one air block above and an entity-free 1×2×1 spawn volume, matching 1.21.11 `EndCrystalItem`. Break distance uses the reachable entity box, not a fixed center distance. Place and Break gates are independent. Place Range is capped at 4.5 blocks and Break Range at 3, then capped again by the player's current attributes. Auto Switch controls permission to select hotbar crystals for each placement; Swap Back restores the previous slot. Airborne and damage-timing gates apply to actions. Damage timing considers remote hurt animation and the observed regeneration-immunity window. Target-death pause is a single bounded 750 ms. Each crystal UUID is attacked once until it disappears; an unconfirmed placement/attack waits up to 1.5 seconds before reevaluation. Missing server acknowledgments do not cause per-tick attack spam.

## Profiles and adding another module

Schema 2 profiles store `{ modules: { "auto-totem": { enabled, keybind, favorite, settings: { "auto-totem-delay": 78, ... } } } }` alongside existing `menuKey` and `ui` preferences. Old UI-only profiles still load. Unknown modules/settings are ignored, malformed individual setting values retain their prior values, finite numeric values are clamped, enums/keybinds are checked, delay min/max are ordered and recovery hysteresis is normalized. Stable IDs must not be renamed without a migration.

To add a module:

1. Add a native definition file, stable ID, description, category and typed settings. Register it explicitly and add the file to `rain_ui_core` in CMake.
2. Add one Java `GameModule` subclass with named instance state, `update`, `cleanup`, and optional preview/interruption handling. Register the same ID in `ModuleRuntime`.
3. Use existing inventory, deadlines, targeting, damage and placement APIs. Extend the version-neutral API and version adapter together when new Minecraft access is required.
4. Add scenario tests for transitions, validation, interruption and cleanup. Update the advertised registry count and launcher expectation when the registry changes.

## Differences resolved from the reference

| Reference behavior / declaration | Implemented resolution |
| --- | --- |
| AutoTotem declares Crystal/SMP modes but does not read the mode in its implementation | Explicit Always / Low Health semantics |
| Delay is 78 ms plus rerolled 30–50 ms jitter; low health bypasses it | Exact configured Equip Delay, including at low health |
| Shield wait checks any item use | Actual blocking with an active shield |
| Random recovery threshold (75–95% of max health), scratch-slot restoration without stack validation | Configured 16 HP recovery, exact saved-stack validation and hysteresis |
| Main-inventory totem uses two swaps through the hotbar | One vanilla offhand swap from the original slot |
| AutoAnchor skips failed/missing cover and may retain glowstone for detonation | Confirmed required cover; select an inert non-glowstone item |
| Target retention uses hardcoded ranges and detonation rechecks only lethal self damage | Configured target distance plus independent interaction reach; full damage recheck |
| AutoCrystal ignores its Switch declaration and takes the first nearby crystal without damage scoring | Explicit switch permission, scored candidates, damage/reach/line-of-sight gates and UUID suppression |
| Pause On Kill can wait indefinitely for nearby corpses; render outlines all nearby crystals | One 750-ms target-death pause; render only the selected crystal/placement |

Unrequested reference settings such as head-bob, silent rotations, anti-mace and delayed disable are omitted. Every exposed setting controls a runtime path or preview.

## Verification and limits

Run `./scripts/Build.ps1 -Test`. The script builds Java intermediates under `%LOCALAPPDATA%/RAIN-Build/` to avoid OneDrive class-directory locks, copies release JARs into the established output path, builds native targets, then runs native and protocol checks. `-JavaBuildDirectory PATH` overrides the intermediate directory. Direct Gradle supports `-PjavaBuildDirectory=PATH`.

Automated gameplay checks run the production Java behaviors against a simulated `GameAccess`. Native checks cover registry, lifecycle, IDs, metadata/defaults, hotkeys, validation, profile round trips and old UI profiles. The socket harness tests authentication, PID proofs, payload hashes and status independently; it has no game modules and correctly reports zero. These checks do not establish live server behavior.

The implementation targets vanilla Fabric 1.21.11. It does not predict player motion or arbitrary server plugin damage/interaction changes. Candidate search is bounded near the selected enemy; combat items must be in the hotbar, whereas AutoTotem searches all 36 inventory slots. Preview projection uses the configured FOV and may differ during zoom or camera effects. Live checks verified attachment, keybind routing, profile loading, AutoTotem main-inventory and hotbar equip, low-health activation, recovery restoration, death/respawn, unload and same-build reattachment. AutoAnchor and AutoCrystal combat remains simulation-tested; enemy-player combat has not been verified live.

In-game checklist (use a controlled test world/server):

1. Verify all three categories/names, disabled defaults, independent toggles/keybinds, conditional AutoTotem fields and profile save/reload.
2. Equip from hotbar and main inventory, wait while actually shielding, try using food, open a chest with a cursor stack, pop several totems, recover through 5/16 HP and move/remove the saved offhand item.
3. In an exploding-anchor dimension, verify place → confirmed cover → charge → inert-item detonation; remove cover, reject a placement, move out of reach, raise damage limits and test existing-only anchors. Confirm no anchor actions in a dimension where anchors set spawn.
4. Test both crystal toggles, supported bases, occupied/blocked positions, place/break distance limits, low-health safety, airborne and damage timing, bounded death pause, auto-switch permission and slot restoration.
5. Enable all three; trigger low-health AutoTotem during each combat step. Confirm no dropped items or duplicate pending actions, then disable, die, disconnect, change dimensions and unload mid-sequence. Check outlines and that stopped modules perform no further actions.
