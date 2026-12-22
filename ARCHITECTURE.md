# Embercrest: Vengeance of Oakhaven — Root Architecture Contract

This document is the authoritative cross-phase engineering contract for **Embercrest: Vengeance of Oakhaven** (standalone **C++20**, zero commercial game engine, zero external asset files). All future phases must conform to the module boundaries, data contracts, bone/socket enums, and dual-profile GLSL rules defined here.

---

## 1. 7-Phase Module Map

| Phase | Target Modules | Responsibilities |
| :--- | :--- | :--- |
| **Phase 1 (Current)** | `CMakeLists.txt`, `src/main.cpp`, `src/web/shell.html`, `src/core/{Config,MathUtils,GameApp}`, `src/render/{ProceduralMesh,ShaderPipeline,CameraRig}` | C++20/CMake + Emscripten WebGL2 foundation, Loop/superellipsoid/capsule/lathe/Bezier mesh kernel with `texcoords2` PBR tagging, Cel-PBR + Outline + PCF + FXAA/Bloom pipeline, `CameraRig` raycast pull-in, `GraphicsTier` scaling, sunlit showcase meadow. |
| **Phase 2 (Current)** | `src/render/ChibiRig.*`, `src/entities/PlayerClass.*`, `src/coop/PartySession.*`, `src/ui/HudRenderer.*` | Hierarchical 15-bone quaternion chibi rig + 3D expressive eyes/brows, Oakhaven campfire prologue, 6 playable chibi classes (*Vanguard Knight*, *Duelist Striker*, *Forest Ranger*, *Elemental Arcanist*, *Sun Cleric*, *Skald Bard*), 4-slot `PartyMemberSlot[4]` + `CoopNetStub` + `F2` AI party, fantasy 3rd-person HUD. |
| **Phase 4 (Current)** | `src/world/{WorldGen,SettlementBuilder,CampBuilder}.*`, `src/entities/EnemyAI.*` | Deterministic `4 km x 4 km` chunked terrain (Simplex/FBM + ridged mountains, river + stone bridges, Catmull-Rom roads, GPU-instanced oak/pine trees via `DrawMeshInstanced`), 9 villages across 3 tiers (4 Hamlets, 3 Market Villages, *Sunspire Bastion* & *Sky-Crag Sanctuary* w/ **Dragon Roost**), Poisson-disc distance-scaled Ashfang camps, full multi-courtyard **Ashfang Stronghold** (Outer Gate, War-Yard, Lava Bridge, East War-Forge & Ritual Pit, Inner Keep Spire & Throne Arena), all 6 Ashfang enemy tiers + 2-phase **Warlord Malakor**, Compass Bar & World Map (`M`). |
| **Phase 4** | `src/combat/{CombatSystem,WeaponCatalog,SkillTree}.*`, `src/entities/EnemyAI.*` | 3-hit buffered slash combos, class spells, 0.22s timed parry → posture break → riposte, 12+ weapons, 9-node per-class skill trees, 6 Ashfang tiers + 2-phase Boss (*Warlord Vaelkor*). |
| **Phase 5 (Current)** | `src/entities/NPCQuestGiver.*`, `src/story/VengeanceStoryManager.*` | 6 procedural chibi quest-giving NPC archetypes (*Village Elder*, *Stout Blacksmith*, *Wayfinder Scout*, *Meadow Herbalist*, *Town Guildmaster*, *Sky-Crag Dragon-Keeper*) with overhead 3D `!`/`?` beacons, Dialogue modal (`E`), Vengeance Journal & Clue Ledger (`J`), **Blacksmith Weapon Forging (`Tier I–III`)**, **Herbalist `Q` Potion upgrades**, Wayfinder regional camp reveal, **3 / 6 / 9 Clue Triangulation** (NE cone → Stronghold pinpoint + Drake quest → Stronghold seal shattered), and *Oakhaven Avenged & Rebuilt* epilogue. |
| **Phase 6 (Current)** | `tools/AudioAnalyzer.cpp`, `src/audio/{AudioProfile,AudioAnalyzerCore,SynthAudio}.*`, `src/story/ProceduralDialogue.*`, `src/entities/MountSystem.*`, `src/core/SaveSystem.*`, `tests/phase6_verification_test.cpp` | Offline C++20 reference audio analyzer emitting `AudioProfile.hpp` (BPM, ambient/combat RMS, 4-band FFT timbre, transient SFX, 3 vocal F0 registers), weighted `{slot}` procedural dialogue & dynamic village quest factory w/ anti-repetition ring buffer, calibrated 3-layer adaptive PCM music/SFX/voice-blips, Chibi Warhorse (`H`) & Stronghold Beast-Stockade Sky-Drake taming + 3D flight (`G`), Save/Load (`F5`/`F7`), live `F6` diagnostics panel, and mandatory CTest suite. |
| **Phase 7 (Complete — v1.0.0)** | `src/ui/TouchController.*`, `src/web/shell.html`, `src/audio/SynthAudio.*`, `src/core/SaveSystem.cpp`, `.github/workflows/{pages-web,release-binaries,build-and-deploy}.yml` | Independent multi-touch virtual controller (floating joystick, right-screen orbit + double-tap lock, action arc w/ Parry tap-vs-hold, airborne Land button, pulsing gold `[E]`, top-bar icons, `F8` PC test toggle), WebAudio first-gesture unlock, capped DPR (`1.75x`) & landscape prompt, `localStorage` Web persistence, automated GitHub Pages deployment, and 3-OS GitHub Releases (`Windows-x64`, `Linux-x64`, `macOS-universal`). |

---

## 2. Shared `PlayerInputFrame` Bitmask Layout (20 Bytes Packed)

All deterministic gameplay input (local keyboard/touch, AI companion brains, and UDP co-op peers) must serialize through this endian-safe, 20-byte packed wire struct:

```cpp
namespace ec {

enum ActionBits : uint16_t {
    ACT_NONE      = 0,
    ACT_ATTACK    = 1u << 0,
    ACT_HEAVY     = 1u << 1,
    ACT_SPELL1    = 1u << 2,
    ACT_SPELL2    = 1u << 3,
    ACT_SPELL3    = 1u << 4,
    ACT_BLOCK     = 1u << 5,
    ACT_PARRY_TAP = 1u << 6,
    ACT_DODGE     = 1u << 7,
    ACT_HORSE     = 1u << 8,
    ACT_DRAGON    = 1u << 9,
    ACT_FLY_UP    = 1u << 10,
    ACT_FLY_DOWN  = 1u << 11,
    ACT_INTERACT  = 1u << 12,
    ACT_RIPOSTE   = 1u << 13,
    ACT_FLASK     = 1u << 14
};

#pragma pack(push, 1)
struct PlayerInputFrame {
    uint32_t tick;          // Monotonic 60Hz simulation tick
    uint8_t  slotIndex;     // Party slot [0..3]
    uint8_t  classId;       // Vanguard=0, Striker=1, Ranger=2, Arcanist=3, Cleric=4, Bard=5
    int16_t  moveX;         // Quantized [-32767..32767] -> [-1.0..1.0]
    int16_t  moveZ;         // Quantized [-32767..32767] -> [-1.0..1.0]
    int16_t  aimYawDeg10;   // Camera/aim yaw in 0.1-degree increments
    int16_t  aimPitchDeg10; // Camera/aim pitch in 0.1-degree increments
    uint16_t actionBits;    // ActionBits mask above
    uint32_t stateChecksum; // Rolling FNV-1a checksum of party/story/boss state
};
#pragma pack(pop)
static_assert(sizeof(PlayerInputFrame) == 20, "PlayerInputFrame must be 20 bytes.");

} // namespace ec
```

---

## 3. Canonical `ChibiRig` Bone & Socket Enums

Every character, NPC, enemy, and equipment attachment added in Phase 2+ must bind to these exact hierarchy identifiers (1:2.2 chibi head-to-body ratio):

```cpp
namespace ec {

enum class BoneId : uint8_t {
    Root = 0,     // World position, facing yaw, mount seat offset
    Pelvis,       // Walk bob, landing squash/stretch, dodge-roll pitch
    Torso,        // Breathing scale, swing twist, upper-body lean
    Head,         // Loop-subdivided icosphere + sculpted cheeks + face decal
    ShoulderL,    // Left pauldron anchor
    ArmL,         // Tapered capsule upper/lower arm
    HandL,        // Left grip pivot
    ShoulderR,    // Right pauldron anchor
    ArmR,         // Tapered capsule upper/lower arm
    HandR,        // Right grip pivot
    HipL,         // Left leg swing pivot
    FootL,        // Left rounded boot
    HipR,         // Right leg swing pivot
    FootR,        // Right rounded boot
    CapeRoot      // Spring-damper trailing cubic Bezier cape root
};

enum class SocketId : uint8_t {
    HeadgearSocket = 0, // Attached to Head (Helm, Wizard Hat, Hood, Circlet, Crown)
    CapeRootSocket,     // Attached to CapeRoot (Flowing Bezier Cape / Banner)
    WeaponSocket,       // Attached to HandR (Sword, Staff, Scepter, Dagger, Mace, Cleaver)
    OffhandSocket,      // Attached to HandL (Shield, Relic Tome, Offhand Dagger)
    MountSeatSocket     // Attached to Pelvis (Horse / Ember-Drake saddle mount alignment)
};

} // namespace ec
```

---

## 4. Cross-Platform Compile Macros & Dual-Profile GLSL Rules

### Platform Macros (`CMakeLists.txt`)
- **`PLATFORM_DESKTOP`**: Native Windows, Linux, and macOS builds (`OPENGL_VERSION = "3.3"`).
- **`PLATFORM_WEB`**: Emscripten WebAssembly + WebGL 2 builds (`PLATFORM = "Web"`, `OPENGL_VERSION = "ES 3.0"`, responsive shell `src/web/shell.html`).
- **`PLATFORM_ANDROID`**: Android OpenGL ES 3.0 builds (`OPENGL_VERSION = "ES 3.0"`).

### GLSL Preprocessor Contract (`ShaderPipeline::PrependGLSLHeader`)
1. **Never hardcode `#version` inside raw GLSL shader body strings.**
2. Always pass raw shader bodies through `ShaderPipeline::PrependGLSLHeader(body, isFragment)`:
   - Desktop (`PLATFORM_DESKTOP`): prepends `#version 330 core\n`.
   - Web / Mobile (`PLATFORM_WEB` / `PLATFORM_ANDROID`): prepends `#version 300 es\nprecision highp float;\nprecision highp int;\n` (plus `precision highp sampler2D;\n` when `isFragment == true`).
3. Use strictly dual-profile syntax: `in` / `out`, `texture()`, explicit `.0` float literals (no implicit `int -> float`), and `RL_TEXTURE_WRAP_CLAMP` on depth/post-process textures.

### Reserved Vertex Attributes & Texture Units
- `vertexPosition` (loc `0`), `vertexTexCoord` (loc `1`), `vertexNormal` (loc `2`), `vertexColor` (loc `3`), **`vertexTexCoord02` (loc `5` = per-vertex `(metallic, roughness)`)**.
- Texture unit `0`: Diffuse / Scene color (`texture0`).
- Texture unit `1`: Quarter-res bright-pass bloom (`bloomMap` in `fxaa_composite`).
- Texture unit `10`: Directional PCF depth shadow map (`shadowMap` in `chibi_cel`).

### Adaptive GPU Tiering (`GraphicsTier`)
- **`GraphicsTier::DesktopHigh`** (auto-selected on Desktop): `2048×2048` shadows, `FLAG_MSAA_4X_HINT` + FXAA, bloom `0.24`, foliage chunk radius `95m` (`48` trees), draw distance `150m`.
- **`GraphicsTier::MobileWebBalanced`** (auto-selected on Web/Android): `1024×1024` shadows, FXAA, bloom `0.14`, foliage chunk radius `52m` (`20` trees), draw distance `92m`.
- Users can toggle `GraphicsTier` live via the **Settings** panel (`Esc` / `[Settings]` button) or quick-switch with `F1`.

### Main Loop Contract (`GameApp::UpdateDrawFrame`)
- Frame logic lives exclusively inside `void GameApp::UpdateDrawFrame()`.
- On `PLATFORM_WEB`, `src/main.cpp` registers it with `emscripten_set_main_loop_arg(..., 0, 1)`.
- On Desktop, `src/main.cpp` executes `while (!WindowShouldClose() && !app.ShouldQuit()) { app.UpdateDrawFrame(); }`.

### Rendering Look & Debug (`ShaderPipeline`)
- Hue-preserving 3-band cel shading (`shadowTint = albedo * vec3(0.60, 0.56, 0.68)`, `sunTone = albedo * vec3(1.12, 1.04, 0.92)`), atmospheric fog `140–650 m` capped at `0.75`, and opaque scene output (`alpha = 1.0`) with blend disabled on the composite blit.
- Composite grade applies ACES fitted tonemapping (exposure `1.05`), `+15%` saturation, mild contrast S-curve (`25%`), and a subtle warm vignette (bloom threshold `0.88`).
- Procedural vertical sky gradient with drifting clouds is drawn into the scene FBO after `ClearBackground(skyHorizon)` (matched to fog color).
- Press **`F11`** to cycle `uDebugView`: `0` Final, `1` Albedo, `2` Lit (No Fog), `3` Shadow Mask, `4` Fog Factor, `5` Normals; **`F6`** displays the active view, fog range, and camera position.
