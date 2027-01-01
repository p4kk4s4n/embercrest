# Embercrest: Vengeance of Oakhaven (`v1.1.1`)

A standalone **pure-Rust** (`wgpu` + `winit` + `egui` + `glam` + `serde`) 3rd-person 3D chibi-style fantasy Action-RPG with **zero commercial game engine** and a unified **Desktop + WebAssembly** codebase.

- **Play Live in Browser / Mobile (GitHub Pages):** `https://p4kk4s4n.github.io/embercrest/` *(Enable **Settings → Pages → Source: GitHub Actions** once on GitHub.)*
- **Direct PC Downloads (GitHub Releases):** Download `Embercrest-Windows-x64.zip`, `Embercrest-Linux-x64.tar.gz`, or `Embercrest-macOS-arm64.zip` from the repository **Releases** tab (built automatically whenever you push a `v*` tag).
- **CI Artifact Download (every push to `rust-port`):** Open **Actions → latest `Rust CI (rust-port)` run → Artifacts → `embercrest-rust-windows-latest`** (or `ubuntu-latest`).

---

## Workspace Architecture (8 Rust Crates)

| Crate | Responsibility |
| :--- | :--- |
| `embercrest-core` | Config, math/springs/splines, 20-byte packed `PlayerInputFrame`, 19/23/37-bone rig contracts, lock-free `AutoUpdater` |
| `embercrest-world` | Seeded 4 km × 4 km terrain, rivers, roads, 3 village tiers, Ashfang Stronghold & camps, 6 NPC archetypes |
| `embercrest-combat` | 9-weapon catalog, 3-branch Skill Tree, melee/ranged/spell combat, timed parry (`0.18s`) & riposte |
| `embercrest-story` | Vengeance 9-clue triangulation, quests, weighted `{slot}` procedural dialogue, JSON save snapshots |
| `embercrest-render` | Procedural smooth meshes, 4×`256×256` painterly world textures, 6 WGSL shaders, `wgpu 23` Cel-PBR/Outline/FXAA pipeline |
| `embercrest-entities` | 6 playable hero classes, 19/23/37-bone articulated rigs, 6 Ashfang enemy AI tiers, Warhorse & Sky-Drake mounts |
| `embercrest-coop` | 4-slot D&D `PartySession` + AI companions + native UDP loopback stub |
| `embercrest-audio` | 4-bus `AudioManager`, `.ogg` decoder + CSV weapon cuesheet slicer + procedural PCM fallbacks |
| `embercrest-app` | Cross-platform `winit 0.30` + `wgpu 23` + `egui 0.30` app, multi-touch controller, 4-bus `SoftwareMixer`, desktop & `wasm32` |

---

## Local Build Commands

**Desktop (Windows / Linux / macOS):**
```bash
cargo test --workspace
cargo run --release --bin embercrest
```

**Web / Mobile Browser (`trunk` + `wasm32-unknown-unknown`):**
```bash
rustup target add wasm32-unknown-unknown
cargo install trunk
trunk serve
```

---

## Controls — PC Keyboard/Mouse & Mobile Multi-Touch

| Action | PC Keyboard / Mouse | Mobile / Tablet Touch (`F8` PC test) |
| :--- | :--- | :--- |
| Move / Steer Mount | `WASD` | Left-Thumb Virtual Joystick |
| Orbit Camera | `R-Drag` / `Scroll` | Right Virtual Camera Stick (`CAM`) or Right-Screen Drag (Double-tap: Lock) |
| Light Combo / Riposte / Drakefire | `Left Click` | `ATK` (Large Bottom-Right Button) |
| Heavy Finisher | `Shift + Left Click` | — |
| Timed Parry (`0.18s` tap) / Block (hold) | `Right Click` | `PRY` (Tap = Parry, Hold = Block) |
| Dodge-Roll / Dragon Ascend | `Space` | `DOD` / `UP` |
| Dragon Descend / Hover-Land | `Left Ctrl` | `DN` (Visible while airborne) |
| Class Abilities | `1`, `2`, `3`, `4` | Curved Spell Buttons `1–4` |
| Herbalist Healing Potion | `Q` | `Q` Flask Button |
| Talk / Tame / Interact | `E` | `E` (pulses gold when near target) |
| Whistle Warhorse / Summon Sky-Drake | `H` / `G` | `HRS` / `DRK` Mount Buttons |
| World Map / Journal / Skills | `M` / `J` / `K` | Top-Bar `M` / `J` / `K` Icons |
| Touch HUD / Mute / Diagnostics | `F8` / `F9` / `F6` | Top-Bar `S` / `*` Icons |
| Quick Save / Load | `F5` / `F7` | Browser `localStorage` (`embercrest_save_v1`) |
| AI D&D Party / Training Raiders | `F2` / `F3` | Exploration HUD Buttons |
| Settings & App Updates | `Esc` | Top-Bar `*` Icon |
