# Embercrest: Vengeance of Oakhaven (`v1.0.0`)

A standalone **C++20** 3rd-person 3D chibi-style fantasy Action-RPG with **zero commercial game engine** and **zero external runtime assets** (all 3D meshes, cel-PBR shaders, skeletal animations, UI, dialogue, and adaptive PCM audio/music are generated procedurally in C++).

- **Play Live in Browser / Mobile (GitHub Pages):** `https://p4kk4s4n.github.io/embercrest/` *(Enable **Settings → Pages → Source: GitHub Actions** once on GitHub.)*
- **Direct PC Downloads (GitHub Releases):** Download `Embercrest-Windows-x64.zip`, `Embercrest-Linux-x64.tar.gz`, or `Embercrest-macOS-universal.zip` from the repository **Releases** tab (built automatically whenever you push a `v*` tag such as `v1.0.0`).
- **CI Artifact Download (every push to `main`):** Open **Actions → latest `CI Verify` run → Artifacts → `embercrest-windows-x64`** for `embercrest.exe`.

See [ARCHITECTURE.md](ARCHITECTURE.md) for the complete 7-phase contract, 20-byte `PlayerInputFrame`, canonical `BoneId`/`SocketId` enums, and dual-profile GLSL (`#version 330 core` / `#version 300 es`) rules.

---

## Local C++20 CMake Build

**Desktop (Windows / Linux / macOS):**
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/embercrest
```

**Web / Mobile Browser (Emscripten WebGL2 / GLSL 300 es):**
```bash
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release -DPLATFORM=Web
cmake --build build-web --parallel
python3 -m http.server --directory build-web
```

**Offline Reference Audio Analyzer CLI (optional):**
```bash
./build/embercrest_audio_analyzer assets_dev/audio_reference.mp3 src/audio/AudioProfile.hpp
```

---

## Controls — PC Keyboard/Mouse & Mobile Multi-Touch

| Action | PC Keyboard / Mouse | Mobile / Tablet Touch (`F8` PC test) |
| :--- | :--- | :--- |
| Move / Steer Mount | `WASD` / Arrow Keys | Left-Thumb Virtual Joystick |
| Orbit Camera | `R-Drag` / `Z` / `X` / `Scroll` | Drag Right Side of Screen (Double-tap: Lock) |
| Light Combo / Riposte / Drakefire | `Left Click` | `ATK` (Large Bottom-Right Button) |
| Heavy Finisher | `R` or `Shift + Left Click` | — |
| Timed Parry (`0.18s` tap) / Block (hold) | `Right Click` | `PRY` (Tap = Parry, Hold = Block) |
| Dodge-Roll / Jump / Dragon Ascend | `Shift` / `Space` | `DOD` / `UP` |
| Dragon Descend / Hover-Land | `Left Ctrl` | `LND` (Visible while airborne) |
| Class Abilities | `1`, `2`, `3`, `4` | Curved Spell Buttons `1–4` |
| Herbalist Healing Potion | `Q` | `Q` Flask Button (live charges) |
| Talk / Tame / Dismount | `E` | `E` (pulses gold when near target) |
| Whistle Warhorse / Summon Sky-Drake | `H` / `G` | `H` / `G` Mount Buttons |
| World Map / Journal / Skills | `M` / `J` / `K` | Top-Bar `M` / `J` / `K` Icons |
| Toggle Touch HUD / Fullscreen / Mute | `F8` / `FS` / `F9` | Top-Bar `FS` / `SND` Icons |
| Quick Save / Load | `F5` / `F7` | Browser `localStorage` auto-save |
| Audio & Dialogue Diagnostics | `F6` | — |
| Rendering Debug Views (Final / Albedo / Lit / Shadow / Fog / Normals) | `F11` | — |
| AI D&D Party / Training Raiders / Debug Unlock | `F2` / `F3` / `F10` | Settings Menu |
| Graphics Tier (`DesktopHigh` / `MobileWebBalanced`) | `F1` / **Settings** (`Esc`) | Auto-selected on Mobile/Web |
