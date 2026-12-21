# Embercrest: Vengeance of Oakhaven — Phase 6 of 7

**Phase 6** completes the core RPG loop with:
- **Offline Reference Audio Analyzer CLI (`embercrest_audio_analyzer`)**: Decodes `assets_dev/audio_reference.{wav,mp3,ogg}` via raylib (zero FFmpeg/Python) to emit `src/audio/AudioProfile.hpp` (BPM, RMS energy split, 4-band FFT timbre, transient SFX envelopes, 3 vocal F0 registers).
- **Procedural Dialogue, Situational Barks & Dynamic Quest Baseline (`ProceduralDialogue`)**: Witty hero quips, tier-scaled enemy callouts, NPC greetings, and modular procedural side quests with anti-repetition memory, floating speech bubbles, and subtitle ticker.
- **Calibrated Adaptive PCM Audio (`SynthAudio`)**: 3-layer seamless music crossfade (*Exploration ↔ Combat ↔ Boss*), proximity village cues (Blacksmith anvil, Herbalist magic), calibrated SFX, and syllable-paced formant voice-blips.
- **Chibi Mounts (`MountSystem`)**: Warhorse (**`H`**, road speed boost) & **Ember-Teal Sky-Drake (`G`)** freed by shattering **3 Beast-Stockade Chain Pylons** in Ashfang Stronghold, featuring **cubic-Bezier wing flapping, 3D aerial flight & Drakefire strafing**.
- **Save/Load (`F5`/`F7`), Live Audio/Dialogue Diagnostics (`F6`), Mute (`F9`), Debug Unlock (`F10`)**, and mandatory **`embercrest_phase6_tests`** CTest suite.

See [ARCHITECTURE.md](ARCHITECTURE.md) for the cross-phase contract, 20-byte `PlayerInputFrame`, canonical `BoneId`/`SocketId` enums, and dual-profile GLSL (`#version 330 core` / `#version 300 es`) rules.

Zero commercial game engine. Zero external asset files (`.fbx`, `.obj`, `.glb`, `.png`, `.wav`).

## Cloud Build via GitHub Actions (Zero Local Compiler Needed)

A ready-to-run workflow is included at [`.github/workflows/build-and-deploy.yml`](.github/workflows/build-and-deploy.yml) that automatically compiles:
- **Windows x64 `embercrest.exe`** (plus runs `embercrest_audio_analyzer` if `assets_dev/audio_reference.*` is present and runs all CTest suites) → downloadable from **Actions → latest run → Artifacts → `embercrest-windows-x64`**.
- **Linux x64 Release** (`-Wall -Wextra -Wpedantic` + CTest).
- **WebAssembly / WebGL2** (`embercrest-web-webgl2` artifact + automatic **GitHub Pages** deployment on pushes to `main`).

To trigger your first cloud build:
```powershell
git init -b main
git add .
git commit -m "Embercrest Phase 6"
git remote add origin https://github.com/<your-username>/<your-repo>.git
git push -u origin main
```

## Build & Run (Local Toolchain)

**Desktop (Windows / Linux / macOS):**
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/embercrest
```

**Web / Mobile Browser (Emscripten WebGL2 / GLSL 300 es):**
```bash
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web --parallel
python3 -m http.server --directory build-web
```

## Controls (Exploration & Combat)

| Action | Input |
| :--- | :--- |
| Rotate Class / Begin (Campfire) | `A`/`D`, `1`–`6`, Click Cards / `Enter` |
| Move / Camera Orbit / Cursor Lock | `WASD`, `R-Drag` or `Z`/`X`, `Scroll`, `Tab` |
| 3-Hit Light Combo / Riposte | `Left Click` |
| Heavy Finisher | `R` or `Shift + Left Click` |
| Drink Herbalist Healing Potion | `Q` |
| Talk to Nearby NPC / Services | `E` |
| Vengeance Journal & Clue Ledger | `J` |
| Timed Parry (`0.18s` tap) / Block (hold) | `Right Click` |
| Class Abilities | `1`, `2`, `3`, `4` |
| Dodge-Roll (i-frames vs Crimson Slams) | `Shift` (or `Space` while Raiders active) |
| Toggle 3 AI D&D Companions | `F2` |
| Spawn / Toggle Ashfang Training Raiders | `F3` |
| World Map & Fast Travel (Discovered Villages) | `M` |
| Scout Ashfang Stronghold Outer Gate | `F4` |
| Skill Tree & 9-Weapon Loadout | `K` |
| Whistle Warhorse / Summon Sky-Drake | `H` / `G` (`Space` fly up, `Ctrl` land, `E` dismount) |
| Quick Save / Quick Load | `F5` / `F7` |
| Audio & Procedural Dialogue Diagnostics Panel | `F6` |
| Mute All Audio / Debug Unlock-All | `F9` / `F10` |
| Graphics Tier | `F1` (or **Settings** / `Esc`) |
