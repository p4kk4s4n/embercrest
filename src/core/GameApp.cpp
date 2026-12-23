#include "core/GameApp.hpp"

#include <algorithm>
#include <cmath>
#include "rlgl.h"
#include "raymath.h"

namespace ec {

inline Vector3 ToVec3(PartyVec3 v) { return {v.x, v.y, v.z}; }

float GameApp::SampleMeadowHeight(float x, float z) const {
    return world_.SampleHeight(x, z);
}

void GameApp::ShowToast(const std::string& msg, float duration) {
    toastText_ = msg;
    toastTimer_ = duration;
}

void GameApp::TeleportPlayer(float wx, float wz) {
    const float wy = world_.SampleHeight(wx, wz);
    party_.InitSolo(static_cast<uint8_t>(selectedClass_), wx, wy, wz, kPi);
    if (party_.HasAICompanions()) party_.SetAICompanionsEnabled(true);
    cameraRig_.SnapTo({wx, wy, wz});
    world_.UpdateStreaming({wx, wy, wz}, pipeline_.Quality().chunkRadius, pipeline_.Quality().maxTreesPerChunk);
}

bool GameApp::Init(const LaunchOptions& opts) {
    opts_ = opts;
    activeTier_ = opts.tier;
    selectedClass_ = std::clamp(opts.initialClass, 0, HERO_CLASS_COUNT - 1);

    const ThermalQualityConfig qc = GetQualityConfig(activeTier_);
    fxaaEnabled_ = qc.fxaaEnabled;
    bloomEnabled_ = qc.bloomEnabled;

    unsigned int flags = FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT;
    if (qc.useMsaaHint) flags |= FLAG_MSAA_4X_HINT;
    SetConfigFlags(flags);
    InitWindow(DEFAULT_WINDOW_WIDTH, DEFAULT_WINDOW_HEIGHT, APP_TITLE);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    // Phase 4: Build deterministic 4 km x 4 km open world, 9 villages & full Ashfang Stronghold
    world_.InitLayout(WORLD_SEED);
    settlements_.BuildLayout(world_);
    camps_.BuildLayout(world_, settlements_);
    world_.FinalizeLayout();

    // Phase 5: Living village quest-giving NPCs & Vengeance Investigation Storyline
    story_.Init();
    npcs_.BuildLayout(world_, settlements_);
    story_.SyncNpcBeacons(npcs_);
    combat_.SetOnEnemyKilled([this](AshfangTier tier) {
        const std::string msg = story_.OnEnemyDefeated(tier);
        if (!msg.empty()) ShowToast(msg, 4.2f);
        if (tier == AshfangTier::WarlordMalakor) {
            audio_.PlaySfx(SfxKind::QuestFanfare);
        }
        story_.SyncNpcBeacons(npcs_);
    });

    // Phase 6: Calibrated Adaptive PCM Audio, Horse/Sky-Drake Mounts & Beast-Stockade Pylons
    audio_.Init(kAudioProfile);
    mounts_.Init(camps_.StrongholdRitualPos());
    mounts_.InitGpuResources();

    pipeline_.Init(GetScreenWidth(), GetScreenHeight(), activeTier_);
    rigLib_.Init();
    worldTex_.Init();
    sprites_.Init();
    updater_.Init(APP_VERSION);
    world_.InitGpuResources();
    settlements_.InitGpuResources();
    camps_.InitGpuResources();
    {
        Image mapImg = world_.GenerateWorldMapImage(256);
        worldMapTex_ = LoadTextureFromImage(mapImg);
        SetTextureFilter(worldMapTex_, TEXTURE_FILTER_BILINEAR);
        UnloadImage(mapImg);
    }

    campfirePos_ = {OAKHAVEN_WORLD_X, world_.SampleHeight(OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z), OAKHAVEN_WORLD_Z};
    sigilPos_    = {OAKHAVEN_WORLD_X + 10.0f, world_.SampleHeight(OAKHAVEN_WORLD_X + 10.0f, OAKHAVEN_WORLD_Z - 14.0f), OAKHAVEN_WORLD_Z - 14.0f};
    BuildOakhavenRuinsMeshes();

    // Initialize 4-slot party session anchored at Oakhaven Ruins overlooking the 4 km valley
    const float sx = OAKHAVEN_WORLD_X;
    const float sz = OAKHAVEN_WORLD_Z + 6.0f;
    party_.InitSolo(static_cast<uint8_t>(selectedClass_), sx, world_.SampleHeight(sx, sz), sz, kPi);
    combat_.InitForParty(party_);
    combat_.PopulateFromCamps(camps_.Camps());
    if (opts.startHost) party_.HostLan(opts.port);
    else if (opts.startClient) party_.JoinLan(opts.hostIp, opts.port);

    world_.UpdateStreaming({sx, world_.SampleHeight(sx, sz), sz}, qc.chunkRadius, qc.maxTreesPerChunk);

    for (int i = 0; i < HERO_CLASS_COUNT; ++i) {
        campfireRigs_[static_cast<size_t>(i)].SetAnimState(ChibiAnimState::CampfireSeated);
    }

    if (opts.skipPrologue) {
        EnterExploration(selectedClass_);
    } else {
        mode_ = GameMode::PrologueCampfire;
    }

    return true;
}

void GameApp::BuildMeadowAndProps() {
    MeshData terrain;
    const int n = MEADOW_GRID_N;
    terrain.positions.reserve(static_cast<size_t>(n * n));
    terrain.normals.reserve(static_cast<size_t>(n * n));
    terrain.uvs.reserve(static_cast<size_t>(n * n));
    terrain.matParams.reserve(static_cast<size_t>(n * n));
    terrain.colors.reserve(static_cast<size_t>(n * n));

    for (int iz = 0; iz < n; ++iz) {
        const float v = static_cast<float>(iz) / static_cast<float>(n - 1);
        const float z = -MEADOW_HALF + v * MEADOW_SIZE;
        for (int ix = 0; ix < n; ++ix) {
            const float u = static_cast<float>(ix) / static_cast<float>(n - 1);
            const float x = -MEADOW_HALF + u * MEADOW_SIZE;
            const float h = SampleMeadowHeight(x, z);
            const float patch = Fbm2D(x * 0.07f, z * 0.07f, 991u, 3);

            Color c = LerpColor({88, 162, 82, 255}, {126, 186, 94, 255}, ClampF(patch, 0.0f, 1.0f));
            // Scorched ash clearing around the Oakhaven ruins & campfire
            const float dRuins = Dist2D(x, z, 0.0f, -10.5f);
            if (dRuins < 15.0f) {
                const float w = 1.0f - SmoothStep(7.0f, 15.0f, dRuins);
                c = LerpColor(c, {96, 82, 78, 255}, w * 0.82f);
            }
            const float dCamp = Dist2D(x, z, campfirePos_.x, campfirePos_.z);
            if (dCamp < 6.5f) {
                const float w = 1.0f - SmoothStep(2.2f, 6.5f, dCamp);
                c = LerpColor(c, {178, 146, 108, 255}, w * 0.72f);
            }

            terrain.positions.push_back({x, h, z});
            terrain.normals.push_back({0.0f, 1.0f, 0.0f});
            terrain.uvs.push_back({u * 18.0f, v * 18.0f});
            terrain.matParams.push_back({0.0f, 0.88f});
            terrain.colors.push_back(c);
        }
    }
    for (int iz = 0; iz < n - 1; ++iz) {
        for (int ix = 0; ix < n - 1; ++ix) {
            const uint16_t a = static_cast<uint16_t>(iz * n + ix);
            const uint16_t b = static_cast<uint16_t>((iz + 1) * n + ix);
            const uint16_t c = static_cast<uint16_t>((iz + 1) * n + (ix + 1));
            const uint16_t d = static_cast<uint16_t>(iz * n + (ix + 1));
            terrain.indices.push_back(a); terrain.indices.push_back(b); terrain.indices.push_back(c);
            terrain.indices.push_back(a); terrain.indices.push_back(c); terrain.indices.push_back(d);
        }
    }
    terrain.RecalculateSmoothNormals();
    meadowMesh_ = terrain.UploadToRaylibMesh();

    // Smooth foliage & boulders
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.45f, 0.26f, 2.8f, 16, 4, {118, 78, 48, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 1.4f, 0.0f), "trunk");
        m.Append(ProceduralMesh::BuildLoopIcosphere(1.62f, 2, {74, 168, 84, 255}, ProceduralMesh::kMatFoliage),
                 MatrixTranslate(0.0f, 3.6f, 0.0f), "canopy_a");
        m.Append(ProceduralMesh::BuildLoopIcosphere(1.18f, 2, {102, 188, 94, 255}, ProceduralMesh::kMatFoliage),
                 MatrixTranslate(0.86f, 3.25f, 0.42f), "canopy_b");
        m.Append(ProceduralMesh::BuildLoopIcosphere(1.14f, 2, {62, 148, 74, 255}, ProceduralMesh::kMatFoliage),
                 MatrixTranslate(-0.82f, 3.20f, -0.35f), "canopy_c");
        oakTreeMesh_ = m.UploadToRaylibMesh();
    }
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.36f, 0.20f, 2.3f, 14, 3, {104, 68, 44, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 1.15f, 0.0f), "trunk");
        const std::vector<Vector2> cone = {{1.85f, 0.0f}, {1.22f, 1.15f}, {0.58f, 2.25f}, {0.06f, 3.05f}};
        m.Append(ProceduralMesh::BuildLatheCatmullRom(cone, 28, 3, {52, 126, 80, 255}, ProceduralMesh::kMatFoliage),
                 MatrixTranslate(0.0f, 1.6f, 0.0f), "cone_low");
        m.Append(ProceduralMesh::BuildLatheCatmullRom(cone, 28, 3, {62, 142, 86, 255}, ProceduralMesh::kMatFoliage),
                 MatrixFromTRS({0.0f, 3.15f, 0.0f}, {0.0f, 0.4f, 0.0f}, {0.76f, 0.85f, 0.76f}), "cone_top");
        pineTreeMesh_ = m.UploadToRaylibMesh();
    }
    boulderMesh_ = ProceduralMesh::BuildLoopIcosphere(
        1.25f, 2, {144, 140, 148, 255}, ProceduralMesh::kMatStone,
        [](Vector3 d, float r) {
            const float w = 0.86f + 0.18f * std::sin(d.x * 3.8f + d.z * 2.9f);
            return Vector3{d.x * r * 1.16f * w, d.y * r * 0.68f * w, d.z * r * w};
        }).UploadToRaylibMesh();

    props_.clear();
    camSpheres_.clear();
    camBoxes_.clear();
    Rng rng(MEADOW_SEED ^ 0xBEEFCAFEULL);
    for (int i = 0; i < 48; ++i) {
        const float ring = rng.Range(20.0f, 88.0f);
        const float ang = (static_cast<float>(i) / 48.0f) * kTwoPi + rng.Range(-0.16f, 0.16f);
        const float x = std::cos(ang) * ring;
        const float z = std::sin(ang) * ring;
        const float y = SampleMeadowHeight(x, z);
        const float sc = rng.Range(0.85f, 1.35f);
        const int kind = (i % 5 == 0) ? 2 : ((i % 2 == 0) ? 0 : 1);
        props_.push_back({{x, y, z}, sc, rng.Range(0.0f, kTwoPi), kind});
        if (kind == 2) camSpheres_.push_back({{x, y + 0.6f * sc, z}, 1.35f * sc});
        else camBoxes_.push_back({{x - 0.5f * sc, y, z - 0.5f * sc}, {x + 0.5f * sc, y + 3.0f * sc, z + 0.5f * sc}});
    }
    std::sort(props_.begin(), props_.end(), [](const MeadowProp& a, const MeadowProp& b) {
        return (a.pos.x * a.pos.x + a.pos.z * a.pos.z) < (b.pos.x * b.pos.x + b.pos.z * b.pos.z);
    });
}

void GameApp::BuildOakhavenRuinsMeshes() {
    // Campfire stone ring + crossed logs
    {
        MeshData m;
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * kTwoPi / 8.0f;
            m.Append(ProceduralMesh::BuildLoopIcosphere(0.26f, 1, {118, 112, 114, 255}, ProceduralMesh::kMatStone),
                     MatrixTranslate(std::cos(a) * 0.85f, 0.16f, std::sin(a) * 0.85f), "stone");
        }
        const MeshData log = ProceduralMesh::BuildTaperedCapsule(0.11f, 0.09f, 1.3f, 10, 3, {96, 62, 38, 255}, ProceduralMesh::kMatWood);
        m.Append(log, MatrixFromTRS({0.0f, 0.22f, 0.0f}, {0.35f, 0.0f, 1.25f}, {1, 1, 1}), "log1");
        m.Append(log, MatrixFromTRS({0.0f, 0.22f, 0.0f}, {-0.35f, 1.2f, 1.25f}, {1, 1, 1}), "log2");
        campfireLogsMesh_ = m.UploadToRaylibMesh();
    }

    campfireFlameMesh_ = ProceduralMesh::BuildLatheCatmullRom(
        {{0.46f, 0.0f}, {0.38f, 0.42f}, {0.16f, 0.92f}, {0.02f, 1.24f}},
        20, 4, {255, 148, 38, 255}, ProceduralMesh::kMatGlass).UploadToRaylibMesh();

    // Charred ruined Oakhaven cottage frame
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildBeveledBox(4.8f, 2.2f, 4.2f, 0.16f, {92, 78, 74, 255}, ProceduralMesh::kMatStone),
                 MatrixTranslate(0.0f, 1.1f, 0.0f), "walls");
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.16f, 0.11f, 3.8f, 10, 2, {56, 42, 36, 255}, ProceduralMesh::kMatWood),
                 MatrixFromTRS({-1.5f, 2.4f, 0.0f}, {0.15f, 0.0f, 0.62f}, {1, 1, 1}), "rafter_l");
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.16f, 0.11f, 3.2f, 10, 2, {56, 42, 36, 255}, ProceduralMesh::kMatWood),
                 MatrixFromTRS({1.6f, 2.0f, 0.4f}, {-0.25f, 0.0f, -0.78f}, {1, 1, 1}), "rafter_r");
        ruinedCottageMesh_ = m.UploadToRaylibMesh();
    }

    // Scorched Ashfang obsidian sigil monolith overlooking Oakhaven ruins
    {
        MeshData m;
        const std::vector<Vector2> obelisk = {
            {1.9f, 0.0f}, {1.65f, 1.8f}, {1.35f, 5.2f}, {1.0f, 7.6f}, {0.12f, 8.9f}
        };
        m.Append(ProceduralMesh::BuildLatheCatmullRom(obelisk, 18, 3, {46, 36, 48, 255}, ProceduralMesh::kMatStone),
                 MatrixIdentity(), "monolith");
        ashfangSigilMesh_ = m.UploadToRaylibMesh();
    }
    sigilRuneMesh_ = ProceduralMesh::BuildLoopIcosphere(0.76f, 2, {255, 62, 42, 255}, ProceduralMesh::kMatGlass).UploadToRaylibMesh();

    camBoxes_.push_back({
        {sigilPos_.x - 1.9f, sigilPos_.y, sigilPos_.z - 1.9f},
        {sigilPos_.x + 1.9f, sigilPos_.y + 8.8f, sigilPos_.z + 1.9f}
    });
}

void GameApp::EnterExploration(int classIdx) {
    selectedClass_ = std::clamp(classIdx, 0, HERO_CLASS_COUNT - 1);
    const bool keepAi = party_.HasAICompanions();
    const float sx = OAKHAVEN_WORLD_X;
    const float sz = OAKHAVEN_WORLD_Z + 6.0f;
    party_.InitSolo(static_cast<uint8_t>(selectedClass_), sx, world_.SampleHeight(sx, sz), sz, -kPi * 0.75f);
    if (keepAi) party_.SetAICompanionsEnabled(true);
    combat_.InitForParty(party_);
    combat_.PopulateFromCamps(camps_.Camps());
    for (auto& tr : partyTrails_) tr.Clear();

    for (auto& r : partyRigs_) r = ChibiRigState{};
    cameraRig_.SnapTo({sx, world_.SampleHeight(sx, sz), sz});
    mode_ = GameMode::Exploring;
    settingsOpen_ = false;
    skillMenuOpen_ = false;
    worldMapOpen_ = false;
    ShowToast("Oakhaven Ruins  —  Follow NE roads toward Ashfang Stronghold");
}

void GameApp::UpdateCampfireScene(float dt) {
    const float sx = OAKHAVEN_WORLD_X;
    const float sz = OAKHAVEN_WORLD_Z + 5.5f;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        selectedClass_ = (selectedClass_ + 1) % HERO_CLASS_COUNT;
        party_.InitSolo(static_cast<uint8_t>(selectedClass_), sx, world_.SampleHeight(sx, sz), sz, kPi);
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        selectedClass_ = (selectedClass_ + HERO_CLASS_COUNT - 1) % HERO_CLASS_COUNT;
        party_.InitSolo(static_cast<uint8_t>(selectedClass_), sx, world_.SampleHeight(sx, sz), sz, kPi);
    }
    for (int i = 0; i < HERO_CLASS_COUNT; ++i) {
        if (IsKeyPressed(KEY_ONE + i)) {
            selectedClass_ = i;
            party_.InitSolo(static_cast<uint8_t>(selectedClass_), sx, world_.SampleHeight(sx, sz), sz, kPi);
        }
    }
    if (IsKeyPressed(KEY_ENTER)) {
        EnterExploration(selectedClass_);
        return;
    }

    for (int i = 0; i < HERO_CLASS_COUNT; ++i) {
        const float arc = -1.22f + static_cast<float>(i) * 0.488f;
        const bool isSel = (i == selectedClass_);
        const float dist = isSel ? 2.45f : 3.35f;
        const float hx = campfirePos_.x + std::sin(arc) * dist;
        const float hz = campfirePos_.z + std::cos(arc) * dist;
        const float hy = world_.SampleHeight(hx, hz);
        const float faceYaw = isSel ? std::atan2(-(hx - campfirePos_.x) * 0.25f, 1.0f)
                                    : std::atan2(-(hx - campfirePos_.x), -(hz - campfirePos_.z));

        auto& rig = campfireRigs_[static_cast<size_t>(i)];
        rig.UpdateTimers(dt, 0.0f, faceYaw, isSel ? ChibiAnimState::Idle : ChibiAnimState::CampfireSeated);
        rig.EvaluatePose({hx, hy, hz}, globalTime_);
    }
}

void GameApp::UpdateExploration(float dt) {
    // Standard 3rd-person RPG mouse look: auto-lock pointer on gameplay click (when not in Touch HUD override or menus)
    if (!cursorLocked_ && !touchCtrl_.ManualOverride() &&
        !settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_ && dialogueNpcId_ < 0 &&
        IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        DisableCursor();
        cursorLocked_ = true;
    }

    float dYaw = 0.0f, dPitch = 0.0f;
    if (cursorLocked_ || IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
        const Vector2 md = GetMouseDelta();
        dYaw   = -md.x * 0.0055f;
        dPitch =  md.y * 0.0044f;
    }
    if (IsKeyDown(KEY_Z)) dYaw += dt * 2.1f;
    if (IsKeyDown(KEY_X)) dYaw -= dt * 2.1f;
    cameraRig_.AddOrbitInput(dYaw, dPitch, -GetMouseWheelMove() * 0.9f);

    // Gather camera-relative PlayerInputFrame for Slot 0 (merging Multi-Touch Virtual Controller!)
    float fwdIn = lastTouchOut_.moveVec.y;
    float rightIn = lastTouchOut_.moveVec.x;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    fwdIn += 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  fwdIn -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) rightIn += 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  rightIn -= 1.0f;
    fwdIn = ClampF(fwdIn, -1.0f, 1.0f);
    rightIn = ClampF(rightIn, -1.0f, 1.0f);

    if (std::fabs(lastTouchOut_.camDeltaYaw) > 1e-4f || std::fabs(lastTouchOut_.camDeltaPitch) > 1e-4f) {
        cameraRig_.AddOrbitInput(lastTouchOut_.camDeltaYaw, lastTouchOut_.camDeltaPitch, 0.0f);
    }

    const float camYaw = cameraRig_.Yaw();
    const Vector3 fwd   = {std::sin(camYaw), 0.0f, std::cos(camYaw)};
    const Vector3 right = {-fwd.z, 0.0f, fwd.x};
    Vector3 move = {fwd.x * fwdIn + right.x * rightIn, 0.0f, fwd.z * fwdIn + right.z * rightIn};
    const float mag = std::sqrt(move.x * move.x + move.z * move.z);
    if (mag > 1.0f) { move.x /= mag; move.z /= mag; }

    PlayerInputFrame localIn{};
    localIn.moveX = PlayerInputFrame::QuantizeAxis(move.x);
    localIn.moveZ = PlayerInputFrame::QuantizeAxis(move.z);
    localIn.aimYawDeg10   = PlayerInputFrame::QuantizeAngleDeg10(camYaw);
    localIn.aimPitchDeg10 = PlayerInputFrame::QuantizeAngleDeg10(cameraRig_.Pitch());
    const bool shiftDown = IsKeyDown(KEY_LEFT_SHIFT);
    if (IsKeyPressed(KEY_LEFT_SHIFT) || lastTouchOut_.dodgeOrAscendPressed || (combat_.RaidersActive() && IsKeyPressed(KEY_SPACE))) {
        localIn.actionBits |= ACT_DODGE;
    } else if ((IsKeyDown(KEY_SPACE) || lastTouchOut_.dodgeOrAscendHeld) && !combat_.RaidersActive()) {
        localIn.actionBits |= ACT_FLY_UP;
    }
    if (lastTouchOut_.descendHeld) localIn.actionBits |= ACT_FLY_DOWN;
    if (lastTouchOut_.parryTapPressed) localIn.actionBits |= ACT_PARRY_TAP;
    if (lastTouchOut_.blockHeld) localIn.actionBits |= ACT_BLOCK;

    // Combat input (LMB/Touch ATK, R/Shift+LMB heavy, RMB/Touch PRY tap parry / hold block, 1-4 skills)
    CombatInput cIn{};
    cIn.lightAttackPressed = (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !shiftDown && !lastTouchOut_.ConsumedAnyButton()) || lastTouchOut_.attackPressed;
    cIn.heavyAttackPressed = IsKeyPressed(KEY_R) || (shiftDown && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
    cIn.parryTapPressed    = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || lastTouchOut_.parryTapPressed;
    cIn.blockHeld          = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || lastTouchOut_.blockHeld;
    cIn.skillPressed[0]    = IsKeyPressed(KEY_ONE) || lastTouchOut_.skillPressed[0];
    cIn.skillPressed[1]    = IsKeyPressed(KEY_TWO) || lastTouchOut_.skillPressed[1];
    cIn.skillPressed[2]    = IsKeyPressed(KEY_THREE) || lastTouchOut_.skillPressed[2];
    cIn.skillPressed[3]    = IsKeyPressed(KEY_FOUR) || lastTouchOut_.skillPressed[3];

    // Test hit-flinch animation anytime with H
    if (IsKeyPressed(KEY_H)) {
        party_.TriggerFlinch(0, 0.34f);
        partyRigs_[0].TriggerHitFlinch(0.34f);
    }

    // Sync active Blacksmith Forge Tier bonuses to equipped weapon
    {
        auto& hs0 = combat_.HeroStates()[0];
        hs0.weaponForgeDmgMult = story_.GetWeaponForgeDamageMult(hs0.weaponId);
        hs0.weaponForgePostureMult = story_.GetWeaponForgePostureMult(hs0.weaponId);
    }

    auto heightFn = [this](float x, float z) { return world_.SampleHeight(x, z); };
    const float timeScale = combat_.Step(party_, cIn, partyRigs_, heightFn, globalTime_, dt);
    const float sdt = dt * timeScale;

    // Step all 4 PartyMemberSlot[4] across the full 4 km x 4 km open world
    const auto& hs0Ref = combat_.HeroStates()[0];
    const SkillBonuses sb0 = hs0Ref.skillTree.ComputeBonuses();
    bool stepHoof = false, wingFlap = false;
    if (mounts_.IsMounted()) {
        mounts_.Update(party_.SlotsMutable()[0], localIn,
                       IsKeyDown(KEY_SPACE) || lastTouchOut_.dodgeOrAscendHeld,
                       IsKeyDown(KEY_LEFT_CONTROL) || lastTouchOut_.descendHeld,
                       sb0, world_, globalTime_, dt, stepHoof, wingFlap);
        if (stepHoof) audio_.PlaySfx(SfxKind::HorseHoof, 0.08f);
        if (wingFlap) audio_.PlaySfx(SfxKind::DragonWing, 0.06f);
        // Aerial Drakefire Breath strafing on LMB / Touch ATK while riding Sky-Drake
        if (mounts_.CurrentMount() == ActiveMount::SkyDrake &&
            (IsMouseButtonDown(MOUSE_BUTTON_LEFT) || lastTouchOut_.attackHeld) &&
            mounts_.DrakefireCooldown() <= 0.0f) {
            mounts_.SetDrakefireCooldown(0.28f);
            const auto& l0 = party_.Slots()[0];
            const Vector3 fwdD = SafeNormalize({std::sin(l0.yaw), mounts_.IsAirborne() ? -0.32f : 0.0f, std::cos(l0.yaw)});
            const Vector3 muzzle{l0.pos.x + fwdD.x * 1.8f, l0.pos.y + 1.55f, l0.pos.z + fwdD.z * 1.8f};
            combat_.SpawnDrakefireBolt(muzzle, fwdD, 48.0f * sb0.drakeBreathDmgMult);
            audio_.PlaySfx(SfxKind::DrakefireRoar, 0.05f);
        }
    } else if (sdt > 0.0f) {
        party_.StepParty(simTick_++, localIn, heightFn, WORLD_HALF_EXTENT - 45.0f, sdt);
    }

    // Damage Stronghold Beast-Stockade Chain Pylons on melee swings nearby & spawn HD-2D VFX burst
    if (cIn.lightAttackPressed || cIn.heavyAttackPressed) {
        audio_.PlaySfx(SfxKind::SwordSlash, 0.06f);
        if (hd2dSpritesEnabled_ && sprites_.IsReady()) {
            const auto& l0 = party_.Slots()[0];
            sprites_.SpawnVfx(VfxSpriteKind::Slash,
                              {l0.pos.x + std::sin(l0.yaw) * 1.8f, l0.pos.y + 1.2f, l0.pos.z + std::cos(l0.yaw) * 1.8f},
                              cIn.heavyAttackPressed ? 3.2f : 2.5f, 0.28f, !partyFlip_[0].facingRight, WHITE);
        }
        std::string pToast;
        if (mounts_.DamageChainPylons(ToVec3(party_.Slots()[0].pos), 5.2f, cIn.heavyAttackPressed ? 55.0f : 32.0f, pToast)) {
            audio_.PlaySfx(SfxKind::ParryPing, 0.08f);
            if (!pToast.empty()) ShowToast(pToast, 4.5f);
        }
    }
    if (hd2dSpritesEnabled_ && sprites_.IsReady()) {
        const auto& l0 = party_.Slots()[0];
        const Vector3 fxPos{l0.pos.x + std::sin(l0.yaw) * 1.6f, l0.pos.y + 1.25f, l0.pos.z + std::cos(l0.yaw) * 1.6f};
        if (cIn.parryTapPressed) sprites_.SpawnVfx(VfxSpriteKind::Parry, fxPos, 2.4f, 0.26f, false, GOLD);
        if (cIn.skillPressed[0] || cIn.skillPressed[1] || cIn.skillPressed[2] || cIn.skillPressed[3]) {
            const bool isHeal = (static_cast<HeroClassId>(l0.classId) == HeroClassId::SunCleric);
            sprites_.SpawnVfx(isHeal ? VfxSpriteKind::Heal : VfxSpriteKind::Arcane,
                              {l0.pos.x, l0.pos.y + 1.3f, l0.pos.z}, 3.1f, 0.42f, false, WHITE);
        }
        if (mounts_.CurrentMount() == ActiveMount::SkyDrake &&
            (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || lastTouchOut_.attackHeld)) {
            sprites_.SpawnVfx(VfxSpriteKind::Drakefire,
                              {l0.pos.x + std::sin(l0.yaw) * 2.6f, l0.pos.y + 1.5f, l0.pos.z + std::cos(l0.yaw) * 2.6f},
                              2.8f, 0.30f, !partyFlip_[0].facingRight, WHITE);
        }
    }

    // Comical Hero situational bark telemetry (steep climb, long travel, low HP)
    dialogue_.Update(dt);
    const PartyMemberSlot& leader = party_.Slots()[0];
    if (!mounts_.IsMounted() && leader.moveSpeedNorm > 0.35f) {
        travelBarkTimer_ += dt;
        const Vector3 nrm = world_.SampleNormal(leader.pos.x, leader.pos.z);
        if (nrm.y < 0.86f) {
            climbBarkTimer_ += dt;
            if (climbBarkTimer_ > 5.0f) { climbBarkTimer_ = 0.0f; TriggerHeroBark(HeroBarkTrigger::SteepClimb); }
        } else {
            climbBarkTimer_ = 0.0f;
        }
        if (travelBarkTimer_ > 42.0f) { travelBarkTimer_ = 0.0f; TriggerHeroBark(HeroBarkTrigger::LongTravelHunger); }
    }
    if (leader.hp < leader.maxHp * 0.32f) {
        TriggerHeroBark(HeroBarkTrigger::LowHpPanic);
    }

    // Adaptive 3-layer music & diegetic village proximity cues
    bool nearCombat = false, nearBoss = (combat_.GetActiveBoss(ToVec3(leader.pos), 95.0f) != nullptr);
    for (const auto& r : combat_.Raiders()) {
        if (r.state != EnemyState::Dead && Dist2D(leader.pos.x, leader.pos.z, r.pos.x, r.pos.z) < 38.0f) {
            nearCombat = true;
            break;
        }
    }
    const bool nearForge = (Dist2D(leader.pos.x, leader.pos.z, camps_.StrongholdForgePos().x, camps_.StrongholdForgePos().z) < 42.0f);
    const bool nearHerb = (npcs_.FindNearestInteractable(ToVec3(leader.pos), 26.0f) != nullptr &&
                           npcs_.FindNearestInteractable(ToVec3(leader.pos), 26.0f)->archetype == NpcArchetype::MeadowHerbalist);
    MusicLayer targetLayer = (manualLayerOverride_ >= 0) ? static_cast<MusicLayer>(manualLayerOverride_)
                           : (nearBoss ? MusicLayer::Boss : (nearCombat ? MusicLayer::Combat : MusicLayer::Exploration));
    audio_.Update(targetLayer, dt, nearForge, nearHerb);
    // Update nearby chibi quest-giving NPC idle poses & facing
    npcs_.Update(ToVec3(leader.pos), globalTime_, dt);
    // Stream terrain chunks & instanced foliage
    world_.UpdateStreaming(ToVec3(leader.pos), pipeline_.Quality().chunkRadius, pipeline_.Quality().maxTreesPerChunk);

    // Check village discoveries & camp clears (with Vengeance Clue Relic & Quest hooks!)
    if (const std::string discovered = settlements_.UpdateDiscovery(ToVec3(leader.pos)); !discovered.empty()) {
        ShowToast("DISCOVERED: " + discovered, 3.6f);
    }
    if (const std::string cleared = combat_.UpdateCampClears(camps_.CampsMutable(), party_); !cleared.empty()) {
        ShowToast(cleared, 3.8f);
        // Find matching newly cleared camp zone for clue/quest progression
        for (const auto& c : camps_.Camps()) {
            if (c.cleared && cleared.find(c.name) != std::string::npos) {
                const std::string sMsg = story_.OnCampCleared(c.zone);
                if (!sMsg.empty()) ShowToast(sMsg, 4.4f);
                break;
            }
        }
        story_.SyncNpcBeacons(npcs_);
    }
    // Shatter Stronghold outer obsidian seal when 9 Clues forge the Vengeance Sigil!
    if (!camps_.IsStrongholdGateOpen() && story_.IsStrongholdSealBroken()) {
        camps_.SetStrongholdGateOpen(true);
        ShowToast("VENGEANCE SIGIL FORGED — STRONGHOLD SEAL SHATTERED!", 5.0f);
    }

    // Evaluate ChibiRig quaternion animation state, sockets & Hermite slash ribbon trails
    for (int i = 0; i < 4; ++i) {
        const PartyMemberSlot& s = party_.Slots()[static_cast<size_t>(i)];
        if (s.mode == PartySlotMode::Open) continue;
        const auto& hs = combat_.HeroStates()[static_cast<size_t>(i)];
        const WeaponDef& w = GetWeaponDef(hs.weaponId);

        ChibiAnimState anim = partyRigs_[static_cast<size_t>(i)].state;
        if (i == 0 && mounts_.IsMounted()) anim = ChibiAnimState::CampfireSeated;
        else if (s.flinchTimer > 0.0f)     anim = ChibiAnimState::HitFlinch;
        else if (s.dodgeTimer > 0.0f)      anim = ChibiAnimState::DodgeRoll;
        else if (hs.guardBreakTimer > 0.0f) anim = ChibiAnimState::GuardBreak;
        else if (hs.attackTimer > 0.0f) anim = hs.heavySwing ? ChibiAnimState::ComboHeavy
            : (hs.comboStep == 0 ? ChibiAnimState::ComboLight1
              : (hs.comboStep == 1 ? ChibiAnimState::ComboLight2 : ChibiAnimState::ComboLight3));
        else if (hs.parryWindowTimer > 0.0f) anim = ChibiAnimState::Parry;
        else if (hs.blocking)           anim = ChibiAnimState::Block;
        else if (s.moveSpeedNorm > 0.1f) anim = ChibiAnimState::Run;
        else                             anim = ChibiAnimState::Idle;

        const float seatY = (i == 0) ? mounts_.RiderSeatOffsetY() : 0.0f;
        auto& rig = partyRigs_[static_cast<size_t>(i)];
        rig.UpdateTimers(sdt > 0.0f ? sdt : dt * 0.1f, s.moveSpeedNorm, s.yaw, anim);
        rig.EvaluatePose({s.pos.x, s.pos.y + seatY, s.pos.z}, globalTime_, w.bladeBaseY, w.bladeTipY);

        auto& trail = partyTrails_[static_cast<size_t>(i)];
        if (rig.weaponSwingActive && sdt > 0.0f) {
            trail.Emit(rig.weaponTipWorld, rig.weaponBaseWorld, w.trailCore, w.trailEdge, 0.24f);
        }
        trail.Update(dt);
    }

    std::vector<ColliderAABB> nearBoxes = camBoxes_;
    settlements_.GatherNearbyColliders(ToVec3(leader.pos), 48.0f, nearBoxes);
    camps_.GatherNearbyColliders(ToVec3(leader.pos), 48.0f, nearBoxes);
    cameraRig_.Update({leader.pos.x, leader.pos.y, leader.pos.z}, heightFn, camSpheres_, nearBoxes, dt);
}

void GameApp::RenderScenePass(RenderPass pass) {
    if (pass == RenderPass::Outline) {
        rlSetCullFace(RL_CULL_FACE_FRONT);
        pipeline_.SetOutlineParams(cameraRig_.Camera().position, DEFAULT_OUTLINE_WIDTH, {INK_R, INK_G, INK_B, 255});
    } else {
        rlSetCullFace(RL_CULL_FACE_BACK);
    }

    const PartyMemberSlot& leader = party_.Slots()[0];
    const Vector3 focusPos = (mode_ == GameMode::PrologueCampfire) ? campfirePos_ : ToVec3(leader.pos);

    // Phase 4: Streamed 4 km x 4 km terrain chunks, river, bridges & GPU-instanced trees
    world_.Render(pass, pipeline_, focusPos, globalTime_,
                  worldTex_.IsReady() ? &worldTex_.Grass() : nullptr,
                  worldTex_.IsReady() ? &worldTex_.Cobble() : nullptr);
    // Phase 4: 9 Villages across 3 tiers
    settlements_.Render(pass, pipeline_, focusPos, globalTime_,
                        worldTex_.IsReady() ? &worldTex_.Cottage() : nullptr,
                        worldTex_.IsReady() ? &worldTex_.Cobble() : nullptr);
    // Phase 4: Distance-scaled Ashfang camps & full multi-courtyard Ashfang Stronghold
    camps_.Render(pass, pipeline_, focusPos, globalTime_,
                  worldTex_.IsReady() ? &worldTex_.Stronghold() : nullptr);

    // Oakhaven Ruins & Campfire at SW starter valley
    if (Dist2D(focusPos.x, focusPos.z, campfirePos_.x, campfirePos_.z) < BUILDING_DRAW_DIST) {
        pipeline_.DrawMeshPart(pass, campfireLogsMesh_, MatrixTranslate(campfirePos_.x, campfirePos_.y, campfirePos_.z));
        if (pass == RenderPass::Cel) {
            MaterialSpec flameMat{0.0f, 0.25f, 1.15f};
            const float fScale = 0.92f + 0.14f * std::sin(globalTime_ * 11.0f);
            pipeline_.DrawMeshPart(pass, campfireFlameMesh_,
                                   MatrixFromTRS({campfirePos_.x, campfirePos_.y + 0.22f, campfirePos_.z},
                                                 {0.0f, globalTime_ * 1.8f, 0.0f}, {fScale, 1.0f + (fScale - 0.92f), fScale}),
                                   {255, 162, 46, 255}, &flameMat);
        }
        pipeline_.DrawMeshPart(pass, ruinedCottageMesh_,
                               MatrixFromPosYawScale({campfirePos_.x - 8.5f, world_.SampleHeight(campfirePos_.x - 8.5f, campfirePos_.z - 11.0f), campfirePos_.z - 11.0f}, 0.42f, {1.0f, 1.0f, 1.0f}));
        pipeline_.DrawMeshPart(pass, ruinedCottageMesh_,
                               MatrixFromPosYawScale({campfirePos_.x + 8.8f, world_.SampleHeight(campfirePos_.x + 8.8f, campfirePos_.z - 12.0f), campfirePos_.z - 12.0f}, -0.58f, {0.95f, 0.95f, 0.95f}));
        pipeline_.DrawMeshPart(pass, ashfangSigilMesh_, MatrixTranslate(sigilPos_.x, sigilPos_.y, sigilPos_.z));
        if (pass == RenderPass::Cel) {
            MaterialSpec runeMat{0.1f, 0.15f, 1.25f};
            const float bob = std::sin(globalTime_ * 2.8f) * 0.22f;
            pipeline_.DrawMeshPart(pass, sigilRuneMesh_,
                                   MatrixTranslate(sigilPos_.x, sigilPos_.y + 5.6f + bob, sigilPos_.z + 1.35f),
                                   {255, 58, 42, 255}, &runeMat);
        }
    }

    // Phase 6: Chibi Warhorse, Ember-Teal Sky-Drake & Beast-Stockade Chain Pylons
    // (When HD-2D sprites are active, 3D mount rig is hidden & replaced by HD-2D mount billboard after 3D pass)
    if (!(hd2dSpritesEnabled_ && sprites_.IsReady() && mounts_.IsMounted())) {
        mounts_.Render(pass, pipeline_, pipeline_.RibbonShader(), globalTime_);
    }

    // Phase 5: Living village quest-giving NPCs & overhead ! / ? quest beacons
    for (const auto& npc : npcs_.Npcs()) {
        if (Dist2D(focusPos.x, focusPos.z, npc.pos.x, npc.pos.z) > BUILDING_DRAW_DIST) continue;
        if (hd2dSpritesEnabled_ && sprites_.IsReady() && sprites_.HasNpc(static_cast<int>(npc.archetype))) continue;
        rigLib_.DrawNpc(pass, pipeline_, npc.rig, static_cast<int>(npc.archetype),
                        static_cast<int>(npc.beacon), globalTime_);
    }

    // Chibi characters & all 6 Ashfang Legion enemy tiers (3D procedural rig fallback when HD-2D sprites off/missing)
    if (mode_ == GameMode::PrologueCampfire) {
        for (int i = 0; i < HERO_CLASS_COUNT; ++i) {
            if (hd2dSpritesEnabled_ && sprites_.IsReady() && sprites_.HasHero(i)) continue;
            const auto clsId = static_cast<HeroClassId>(i);
            rigLib_.DrawCharacter(pass, pipeline_, GetHeroClassDef(clsId),
                                  campfireRigs_[static_cast<size_t>(i)], globalTime_,
                                  GetDefaultWeaponForClass(clsId));
        }
    } else {
        for (int i = 0; i < 4; ++i) {
            const PartyMemberSlot& s = party_.Slots()[static_cast<size_t>(i)];
            if (s.mode == PartySlotMode::Open) continue;
            if (i == 0 && hd2dSpritesEnabled_ && sprites_.IsReady() && mounts_.IsMounted()) continue;
            if (hd2dSpritesEnabled_ && sprites_.IsReady() && sprites_.HasHero(s.classId)) continue;
            rigLib_.DrawCharacter(pass, pipeline_, GetHeroClassDef(s.classId),
                                  partyRigs_[static_cast<size_t>(i)], globalTime_,
                                  combat_.HeroStates()[static_cast<size_t>(i)].weaponId);
        }
        for (const auto& r : combat_.Raiders()) {
            if (r.state == RaiderState::Dead) continue;
            if (r.campId != -1 && Dist2D(leader.pos.x, leader.pos.z, r.pos.x, r.pos.z) > ENEMY_STREAM_RADIUS) continue;
            if (hd2dSpritesEnabled_ && sprites_.IsReady() && sprites_.HasEnemy(static_cast<int>(r.tier))) continue;
            rigLib_.DrawAshfangEnemy(pass, pipeline_, r.rig, static_cast<int>(r.tier),
                                     static_cast<int>(r.telegraph), r.enraged, r.bossPhase,
                                     r.scale, globalTime_);
        }
    }

    if (pass == RenderPass::Outline) {
        rlSetCullFace(RL_CULL_FACE_BACK);
    }
}

void GameApp::ApplyHudActions(const HudActions& act) {
    if (act.selectClass >= 0) {
        selectedClass_ = std::clamp(act.selectClass, 0, HERO_CLASS_COUNT - 1);
        const float sx = OAKHAVEN_WORLD_X, sz = OAKHAVEN_WORLD_Z + 5.5f;
        party_.InitSolo(static_cast<uint8_t>(selectedClass_), sx, world_.SampleHeight(sx, sz), sz, kPi);
    }
    if (act.toggleAiParty) party_.ToggleAICompanions();
    if (act.toggleRaiders) {
        const PartyMemberSlot& l = party_.Slots()[0];
        combat_.ToggleTrainingRaiders({l.pos.x + std::sin(l.yaw) * 8.0f, l.pos.y, l.pos.z + std::cos(l.yaw) * 8.0f},
                                      [this](float x, float z) { return world_.SampleHeight(x, z); });
    }
    if (act.toggleSkillMenu) {
        skillMenuOpen_ = !skillMenuOpen_;
        if (skillMenuOpen_) { settingsOpen_ = false; worldMapOpen_ = false; journalOpen_ = false; dialogueNpcId_ = -1; if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; } }
    }
    if (act.toggleWorldMap) {
        worldMapOpen_ = !worldMapOpen_;
        if (worldMapOpen_) { settingsOpen_ = false; skillMenuOpen_ = false; journalOpen_ = false; dialogueNpcId_ = -1; if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; } }
    }
    if (act.toggleJournal) {
        journalOpen_ = !journalOpen_;
        if (journalOpen_) { settingsOpen_ = false; skillMenuOpen_ = false; worldMapOpen_ = false; dialogueNpcId_ = -1; if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; } }
    }
    if (act.closeDialogue) dialogueNpcId_ = -1;
    if (act.acceptQuestId >= 0) {
        if (story_.AcceptQuest(act.acceptQuestId)) {
            if (const QuestState* q = story_.FindQuestById(act.acceptQuestId)) ShowToast("ACCEPTED: " + q->title);
            story_.SyncNpcBeacons(npcs_);
        }
    }
    if (act.turnInQuestId >= 0) {
        int xp = 0;
        const std::string msg = story_.TurnInQuest(act.turnInQuestId, xp);
        if (!msg.empty()) ShowToast(msg, 4.4f);
        if (act.turnInQuestId == 0 && !mounts_.HorseUnlocked()) {
            mounts_.SetHorseUnlocked(true);
            ShowToast("CINDERHOOF UNLOCKED! Press [H] anytime to whistle your steed!", 4.5f);
        }
        if (xp > 0) {
            party_.SlotsMutable()[0].hp = party_.Slots()[0].maxHp;
            combat_.PushPopup(ToVec3(party_.Slots()[0].pos), "+" + std::to_string(xp) + " XP", GOLD, true);
            audio_.PlaySfx(SfxKind::QuestFanfare);
        }
        story_.SyncNpcBeacons(npcs_);
        PerformQuickSave();
    }
    if (act.toggleDiagPanel) diagPanelOpen_ = !diagPanelOpen_;
    if (act.toggleTouchHud) touchCtrl_.ToggleManualOverride();
    if (act.toggleHd2dSprites) {
        hd2dSpritesEnabled_ = !hd2dSpritesEnabled_;
        ShowToast(hd2dSpritesEnabled_ ? "HD-2D Paper Chibi Sprites [F12]: ON" : "HD-2D Paper Chibi Sprites [F12]: OFF (3D Rigs)", 2.4f);
    }
    if (act.toggleAutoUpdate) {
        updater_.ToggleAutoUpdate();
        ShowToast(updater_.IsAutoUpdateEnabled() ? "Auto-Update: ON" : "Auto-Update: OFF", 2.0f);
    }
    if (act.checkUpdatesNow) {
        updater_.CheckNow();
        ShowToast("Checking for updates...", 2.0f);
    }
    if (act.installUpdate) {
        updater_.InstallOrOpenUpdate();
    }
    if (act.toggleMute) audio_.ToggleMute();
    if (act.diagForceLayer >= 0) manualLayerOverride_ = act.diagForceLayer;
    if (act.diagPlaySfx >= 0) audio_.PlaySfx(static_cast<SfxKind>(act.diagPlaySfx), 0.04f);
    if (act.diagHeroBark) TriggerHeroBark(static_cast<HeroBarkTrigger>(smokeRng_.RangeInt(0, static_cast<int>(HeroBarkTrigger::Count) - 1)), true);
    if (act.diagEnemyBark) {
        const std::string line = dialogue_.GenerateEnemyBark(AshfangTier::WarlordMalakor, EnemyBarkTrigger::MalakorPhase2);
        dialogue_.PushWorldBark("Ashfang Raider", line, ToVec3(party_.Slots()[0].pos), VoiceRegisterKind::Enemy, false, 3.6f);
        audio_.PlayVoiceCadence(VoiceRegisterKind::Enemy, line);
    }
    if (act.diagRollQuest && !settlements_.Settlements().empty()) {
        const auto& v = settlements_.Settlements()[static_cast<size_t>(smokeRng_.RangeInt(0, static_cast<int>(settlements_.Settlements().size()) - 1))];
        const QuestState pq = dialogue_.GenerateProceduralVillageQuest(story_.NextProceduralQuestId(), NpcArchetype::TownGuildmaster, v, camps_.Camps());
        story_.AddProceduralQuest(pq);
        ShowToast("NEW QUEST: " + pq.title, 4.0f);
        audio_.PlaySfx(SfxKind::QuestFanfare);
    }
    if (act.diagMusicDelta != 0.0f) audio_.SetMusicVolume(audio_.MusicVolume() + act.diagMusicDelta);
    if (act.diagSfxDelta != 0.0f)   audio_.SetSfxVolume(audio_.SfxVolume() + act.diagSfxDelta);
    if (act.diagVoiceDelta != 0.0f) audio_.SetVoiceVolume(audio_.VoiceVolume() + act.diagVoiceDelta);
    if (act.forgeEquippedWeapon) {
        std::string fMsg;
        story_.ForgeUpgradeWeapon(combat_.HeroStates()[0].weaponId, fMsg);
        ShowToast(fMsg, 3.6f);
    }
    if (act.upgradePotion) {
        std::string pMsg;
        story_.UpgradeHealingPotion(pMsg);
        ShowToast(pMsg, 3.6f);
    }
    if (act.revealCamps) {
        std::string rMsg;
        story_.RevealRegionalCamps(rMsg);
        ShowToast(rMsg, 3.6f);
    }
    if (act.drinkPotion) {
        auto& h = party_.SlotsMutable()[0];
        if (story_.DrinkHealingPotion(h.hp, h.maxHp)) {
            combat_.SpawnBurst({h.pos.x, h.pos.y + 1.2f, h.pos.z}, {82, 248, 128, 255}, 18, 7.0f, 0.16f);
            combat_.PushPopup({h.pos.x, h.pos.y + 2.2f, h.pos.z},
                              "+" + std::to_string(static_cast<int>(story_.PotionHealAmount())) + " HP", {98, 250, 148, 255}, true);
        }
    }
    if (act.dismissEpilogue) story_.DismissEpilogue();
    if (act.fastTravelVillage >= 0 && act.fastTravelVillage < static_cast<int>(settlements_.Settlements().size())) {
        const auto& s = settlements_.Settlements()[static_cast<size_t>(act.fastTravelVillage)];
        TeleportPlayer(s.center.x, s.center.z + 10.0f);
        worldMapOpen_ = false;
        ShowToast("Arrived at " + s.name);
    }
    if (act.fastTravelOakhaven) {
        TeleportPlayer(OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z + 6.0f);
        worldMapOpen_ = false;
        ShowToast("Arrived at Oakhaven Ruins");
    }
    if (act.fastTravelStronghold) {
        const Vector3 g = camps_.StrongholdGatePos();
        TeleportPlayer(g.x - 18.0f, g.z + 18.0f);
        worldMapOpen_ = false;
        ShowToast("Ashfang Stronghold Outer Gate");
    }
    if (act.unlockSkillId >= 0) {
        auto& hs = combat_.HeroStates()[0];
        hs.skillTree.Unlock(act.unlockSkillId, hs.skillPoints);
    }
    if (act.equipWeaponId >= 0) {
        combat_.EquipWeapon(0, static_cast<WeaponId>(act.equipWeaponId));
    }
    if (act.startVengeance) EnterExploration(selectedClass_);
    if (act.returnCampfire) {
        mode_ = GameMode::PrologueCampfire;
        settingsOpen_ = false;
        worldMapOpen_ = false;
        if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; }
    }
    if (act.toggleSettings) {
        settingsOpen_ = !settingsOpen_;
        if (settingsOpen_) { worldMapOpen_ = false; if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; } }
    }
    if (act.toggleTier) {
        activeTier_ = (activeTier_ == GraphicsTier::DesktopHigh)
            ? GraphicsTier::MobileWebBalanced
            : GraphicsTier::DesktopHigh;
        pipeline_.ApplyGraphicsTier(activeTier_);
    }
    if (act.toggleFxaa)     fxaaEnabled_ = !fxaaEnabled_;
    if (act.toggleBloom)    bloomEnabled_ = !bloomEnabled_;
    if (act.toggleOutlines) outlinesEnabled_ = !outlinesEnabled_;
    if (act.quitGame)       shouldQuit_ = true;
}

void GameApp::UpdateDrawFrame() {
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; }
        else if (dialogueNpcId_ >= 0) { dialogueNpcId_ = -1; }
        else if (journalOpen_) { journalOpen_ = false; }
        else if (worldMapOpen_) { worldMapOpen_ = false; }
        else if (skillMenuOpen_) { skillMenuOpen_ = false; }
        else settingsOpen_ = !settingsOpen_;
    }
    if (IsKeyPressed(KEY_K) && mode_ == GameMode::Exploring) {
        skillMenuOpen_ = !skillMenuOpen_;
        if (skillMenuOpen_) { settingsOpen_ = false; worldMapOpen_ = false; journalOpen_ = false; dialogueNpcId_ = -1; if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; } }
    }
    if (IsKeyPressed(KEY_M) && mode_ == GameMode::Exploring) {
        worldMapOpen_ = !worldMapOpen_;
        if (worldMapOpen_) { settingsOpen_ = false; skillMenuOpen_ = false; journalOpen_ = false; dialogueNpcId_ = -1; if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; } }
    }
    if (IsKeyPressed(KEY_J) && mode_ == GameMode::Exploring) {
        journalOpen_ = !journalOpen_;
        if (journalOpen_) { settingsOpen_ = false; skillMenuOpen_ = false; worldMapOpen_ = false; dialogueNpcId_ = -1; if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; } }
    }
    if (IsKeyPressed(KEY_E) && mode_ == GameMode::Exploring && !settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_) {
        std::string tameMsg;
        if (mounts_.IsMounted()) {
            mounts_.Dismount();
        } else if (mounts_.TryTameFreedDrake(ToVec3(party_.Slots()[0].pos), tameMsg)) {
            ShowToast(tameMsg, 5.0f);
            audio_.PlaySfx(SfxKind::QuestFanfare);
            TriggerHeroBark(HeroBarkTrigger::DrakeLaunch, true);
        } else if (const NpcUnit* near = npcs_.FindNearestInteractable(ToVec3(party_.Slots()[0].pos), 5.5f)) {
            dialogueNpcId_ = near->id;
            const std::string greet = dialogue_.GenerateNpcGreeting(near->archetype, "this village");
            audio_.PlayVoiceCadence(VoiceRegisterKind::Npc, greet);
            if (cursorLocked_) { EnableCursor(); cursorLocked_ = false; }
        }
    }
    if (IsKeyPressed(KEY_H) && mode_ == GameMode::Exploring && !settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_ && dialogueNpcId_ < 0) {
        if (mounts_.ToggleHorse(ToVec3(party_.Slots()[0].pos), party_.Slots()[0].yaw)) {
            TriggerHeroBark(HeroBarkTrigger::HorseMountRelief, true);
            audio_.PlaySfx(SfxKind::HorseHoof);
        } else if (!mounts_.HorseUnlocked()) {
            ShowToast("Complete Elder Rowan's quest to unlock Cinderhoof [H]!");
        }
    }
    if (IsKeyPressed(KEY_G) && mode_ == GameMode::Exploring && !settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_ && dialogueNpcId_ < 0) {
        if (mounts_.ToggleSkyDrake(ToVec3(party_.Slots()[0].pos), party_.Slots()[0].yaw)) {
            TriggerHeroBark(HeroBarkTrigger::DrakeLaunch, true);
            audio_.PlaySfx(SfxKind::DragonWing);
        } else if (!mounts_.DrakeUnlocked()) {
            ShowToast("Break the 3 Beast-Stockade pylons in Ashfang Stronghold to tame Sky-Drake [G]!");
        }
    }
    if (IsKeyPressed(KEY_Q) && mode_ == GameMode::Exploring && !settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_ && dialogueNpcId_ < 0) {
        auto& h = party_.SlotsMutable()[0];
        if (story_.DrinkHealingPotion(h.hp, h.maxHp)) {
            combat_.SpawnBurst({h.pos.x, h.pos.y + 1.2f, h.pos.z}, {82, 248, 128, 255}, 18, 7.0f, 0.16f);
            combat_.PushPopup({h.pos.x, h.pos.y + 2.2f, h.pos.z},
                              "+" + std::to_string(static_cast<int>(story_.PotionHealAmount())) + " HP", {98, 250, 148, 255}, true);
        }
    }
    if (IsKeyPressed(KEY_TAB) && mode_ == GameMode::Exploring && !settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_ && dialogueNpcId_ < 0) {
        cursorLocked_ = !cursorLocked_;
        if (cursorLocked_) DisableCursor();
        else EnableCursor();
    }
    if (IsKeyPressed(KEY_F1)) {
        activeTier_ = (activeTier_ == GraphicsTier::DesktopHigh)
            ? GraphicsTier::MobileWebBalanced
            : GraphicsTier::DesktopHigh;
        pipeline_.ApplyGraphicsTier(activeTier_);
    }
    if (IsKeyPressed(KEY_F2)) party_.ToggleAICompanions();
    if (IsKeyPressed(KEY_F3) && mode_ == GameMode::Exploring) {
        const PartyMemberSlot& l = party_.Slots()[0];
        combat_.ToggleTrainingRaiders({l.pos.x + std::sin(l.yaw) * 8.0f, l.pos.y, l.pos.z + std::cos(l.yaw) * 8.0f},
                                      [this](float x, float z) { return world_.SampleHeight(x, z); });
    }
    if (IsKeyPressed(KEY_F4) && mode_ == GameMode::Exploring) {
        const Vector3 g = camps_.StrongholdGatePos();
        TeleportPlayer(g.x - 18.0f, g.z + 18.0f);
        ShowToast("Ashfang Stronghold Outer Gate");
    }
    if (IsKeyPressed(KEY_F5)) { PerformQuickSave(); }
    if (IsKeyPressed(KEY_F6)) { diagPanelOpen_ = !diagPanelOpen_; }
    if (IsKeyPressed(KEY_F7)) { PerformQuickLoad(); }
    if (IsKeyPressed(KEY_F8)) {
        touchCtrl_.ToggleManualOverride();
        if (touchCtrl_.ManualOverride() && cursorLocked_) { EnableCursor(); cursorLocked_ = false; }
        ShowToast(touchCtrl_.ManualOverride() ? "Touch HUD [F8]: ON" : "Touch HUD [F8]: OFF", 2.0f);
    }
    if (IsKeyPressed(KEY_F9)) { audio_.ToggleMute(); ShowToast(audio_.IsMuted() ? "Audio Muted" : "Audio Unmuted"); }
    if (IsKeyPressed(KEY_F10)) {
        while (story_.CollectedClueCount() < 9) story_.CollectNextUncollectedClue();
        story_.AddGold(500);
        story_.AddBlueprints(5);
        mounts_.SetHorseUnlocked(true);
        mounts_.SetDrakeFreed(true);
        mounts_.SetDrakeUnlocked(true);
        camps_.SetStrongholdGateOpen(true);
        story_.SyncNpcBeacons(npcs_);
        ShowToast("DEBUG: All Clues, Gold, Blueprints, Horse [H] & Sky-Drake [G] Unlocked!", 4.0f);
    }

    if (IsKeyPressed(KEY_F11)) {
        const int nextView = (pipeline_.GetDebugView() + 1) % 6;
        pipeline_.SetDebugView(nextView);
        ShowToast(std::string("Debug View [F11]: ") + ShaderPipeline::DebugViewName(nextView), 2.4f);
    }
    if (IsKeyPressed(KEY_F12)) {
        hd2dSpritesEnabled_ = !hd2dSpritesEnabled_;
        ShowToast(hd2dSpritesEnabled_ ? "HD-2D Paper Chibi Sprites [F12]: ON" : "HD-2D Paper Chibi Sprites [F12]: OFF (3D Rigs)", 2.4f);
    }

    const float rawDt = GetFrameTime();
    const float dt = (rawDt > MAX_FRAME_DT) ? MAX_FRAME_DT : rawDt;
    globalTime_ += dt;
    if (toastTimer_ > 0.0f) toastTimer_ = std::max(0.0f, toastTimer_ - dt);
    const bool uiBusy = settingsOpen_ || skillMenuOpen_ || worldMapOpen_ || journalOpen_ || (dialogueNpcId_ >= 0);
    updater_.Update(dt, uiBusy);
    sprites_.UpdateVfx(dt);

    // Phase 7: Unlock WebAudio on first user gesture & sample multi-touch virtual controller
    if (GetTouchPointCount() > 0 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || GetKeyPressed() > 0) {
        audio_.EnsureUnlockedOnGesture();
    }
    if (mode_ == GameMode::Exploring && !settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_ && dialogueNpcId_ < 0) {
        lastTouchOut_ = touchCtrl_.UpdateFromRaylib(mounts_.IsAirborne(), mounts_.HorseUnlocked(), mounts_.DrakeUnlocked(), dt);
        if (lastTouchOut_.toggleMapPressed) worldMapOpen_ = true;
        if (lastTouchOut_.toggleSkillsPressed) skillMenuOpen_ = true;
        if (lastTouchOut_.toggleJournalPressed) journalOpen_ = true;
        if (lastTouchOut_.toggleMutePressed) audio_.ToggleMute();
        if (lastTouchOut_.toggleFullscreenPressed) ToggleFullscreen();
        if (lastTouchOut_.potionPressed) {
            auto& h = party_.SlotsMutable()[0];
            if (story_.DrinkHealingPotion(h.hp, h.maxHp)) {
                combat_.SpawnBurst({h.pos.x, h.pos.y + 1.2f, h.pos.z}, {82, 248, 128, 255}, 18, 7.0f, 0.16f);
            }
        }
        if (lastTouchOut_.interactPressed) {
            std::string tm;
            if (mounts_.IsMounted()) mounts_.Dismount();
            else if (mounts_.TryTameFreedDrake(ToVec3(party_.Slots()[0].pos), tm)) { ShowToast(tm, 4.5f); audio_.PlaySfx(SfxKind::QuestFanfare); }
            else if (const NpcUnit* near = npcs_.FindNearestInteractable(ToVec3(party_.Slots()[0].pos), 5.5f)) {
                dialogueNpcId_ = near->id;
            }
        }
        if (lastTouchOut_.mountHorsePressed) {
            if (mounts_.ToggleHorse(ToVec3(party_.Slots()[0].pos), party_.Slots()[0].yaw)) TriggerHeroBark(HeroBarkTrigger::HorseMountRelief, true);
        }
        if (lastTouchOut_.mountDrakePressed) {
            if (mounts_.ToggleSkyDrake(ToVec3(party_.Slots()[0].pos), party_.Slots()[0].yaw)) TriggerHeroBark(HeroBarkTrigger::DrakeLaunch, true);
        }
    } else {
        lastTouchOut_ = TouchFrameOutput{};
    }

    // Emit rising campfire embers & smoking Oakhaven ruin puffs
    if (smokePuffs_.size() < 26 && smokeRng_.Chance(dt * 8.0f)) {
        const bool isEmber = smokeRng_.Chance(0.45f);
        SmokePuff sp{};
        sp.pos = isEmber
            ? Vector3{campfirePos_.x + smokeRng_.Range(-0.35f, 0.35f), campfirePos_.y + 0.8f, campfirePos_.z + smokeRng_.Range(-0.35f, 0.35f)}
            : Vector3{campfirePos_.x + smokeRng_.Range(-9.0f, 9.0f), campfirePos_.y + 2.4f, campfirePos_.z - 11.5f + smokeRng_.Range(-1.5f, 1.5f)};
        sp.vel = {smokeRng_.Range(-0.4f, 0.4f), isEmber ? smokeRng_.Range(1.6f, 2.8f) : smokeRng_.Range(1.1f, 2.0f), smokeRng_.Range(-0.3f, 0.3f)};
        sp.maxAge = isEmber ? 1.4f : 3.2f;
        sp.size = isEmber ? 0.08f : smokeRng_.Range(0.45f, 0.95f);
        sp.color = isEmber ? Color{255, 168, 56, 255} : Color{86, 76, 86, 175};
        smokePuffs_.push_back(sp);
    }
    for (size_t i = 0; i < smokePuffs_.size();) {
        auto& sp = smokePuffs_[i];
        sp.age += dt;
        sp.pos = MulAdd(sp.pos, sp.vel, dt);
        if (sp.age >= sp.maxAge) smokePuffs_.erase(smokePuffs_.begin() + static_cast<long>(i));
        else ++i;
    }

    if (!settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_ && dialogueNpcId_ < 0) {
        accumulator_ += dt;
        while (accumulator_ >= FIXED_DT) {
            if (mode_ == GameMode::PrologueCampfire) UpdateCampfireScene(FIXED_DT);
            else UpdateExploration(FIXED_DT);
            accumulator_ -= FIXED_DT;
        }
    }

    // Choose active camera & biome sky mood (warm painterly daylight default)
    Camera3D activeCam = cameraRig_.Camera();
    Color skyTop     = {92, 150, 214, 255};
    Color skyHorizon = {236, 214, 170, 255};
    Color skyBg      = skyHorizon;
    Vector3 fogRgb   = {236.0f / 255.0f, 214.0f / 255.0f, 170.0f / 255.0f};
    Vector3 shadowFocus = activeCam.target;

    if (mode_ == GameMode::PrologueCampfire) {
        skyTop     = {28, 26, 56, 255};
        skyHorizon = {84, 58, 92, 255};
        skyBg      = skyHorizon;
        fogRgb     = {84.0f / 255.0f, 58.0f / 255.0f, 92.0f / 255.0f};
        activeCam.position = {campfirePos_.x + std::sin(globalTime_ * 0.10f) * 1.4f, campfirePos_.y + 3.05f, campfirePos_.z + 8.2f};
        activeCam.target   = {campfirePos_.x, campfirePos_.y + 1.35f, campfirePos_.z - 2.6f};
        activeCam.up       = {0.0f, 1.0f, 0.0f};
        activeCam.fovy     = 48.0f;
        activeCam.projection = CAMERA_PERSPECTIVE;
        shadowFocus = activeCam.target;
    } else if (world_.SampleBiome(activeCam.target.x, activeCam.target.z) == BiomeId::VolcanicCrags) {
        skyTop     = {48, 30, 34, 255};
        skyHorizon = {138, 72, 48, 255};
        skyBg      = skyHorizon;
        fogRgb     = {138.0f / 255.0f, 72.0f / 255.0f, 48.0f / 255.0f};
    }

    pipeline_.ResizeTargets(GetScreenWidth(), GetScreenHeight());
    pipeline_.SetFogColor(fogRgb);

    const PointLight lights[2] = {
        {{campfirePos_.x, campfirePos_.y + 1.4f, campfirePos_.z}, {2.0f, 0.92f, 0.32f}, 16.0f},
        {{sigilPos_.x, sigilPos_.y + 5.6f, sigilPos_.z + 1.5f},   {2.1f, 0.28f, 0.22f}, 24.0f}
    };
    const Vector3 sunDir = (mode_ == GameMode::PrologueCampfire)
        ? Vector3{-0.45f, 0.36f, -0.82f}
        : Vector3{SUN_DIR_X, SUN_DIR_Y, SUN_DIR_Z};

    BeginDrawing();

    // Pass 1: PCF Directional Shadow Depth Pass
    pipeline_.BeginShadowPass(shadowFocus, sunDir);
    RenderScenePass(RenderPass::Shadow);
    pipeline_.EndShadowPass();

    // Pass 2 & 3: Main Scene FBO (Sky gradient + drifting clouds + Cel-PBR + Outlines)
    pipeline_.BeginScenePass();
    ClearBackground(skyHorizon);
    {
        const int swSky = GetScreenWidth();
        const int shSky = GetScreenHeight();
        const int horizonY = static_cast<int>(shSky * 0.62f);
        DrawRectangleGradientV(0, 0, swSky, horizonY, skyTop, skyHorizon);
        DrawRectangle(0, horizonY, swSky, shSky - horizonY, skyHorizon);

        // Soft drifting procedural cloud bands in the upper sky
        const unsigned char cloudAlpha = (mode_ == GameMode::PrologueCampfire) ? 38 : 110;
        const Color cloudCol{255, 250, 240, cloudAlpha};
        const float swF = static_cast<float>(swSky);
        for (int i = 0; i < 4; ++i) {
            const float speed = 7.0f + static_cast<float>(i) * 3.5f;
            const float span = swF + 420.0f;
            const float cx = std::fmod(globalTime_ * speed + static_cast<float>(i) * (span * 0.27f), span) - 210.0f;
            const float cy = static_cast<float>(shSky) * (0.12f + static_cast<float>(i % 3) * 0.085f);
            const float rx = 120.0f + static_cast<float>(i) * 24.0f;
            const float ry = 22.0f + static_cast<float>(i % 2) * 10.0f;
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx, ry, cloudCol);
            DrawEllipse(static_cast<int>(cx - rx * 0.45f), static_cast<int>(cy + 6.0f), rx * 0.58f, ry * 0.72f, cloudCol);
            DrawEllipse(static_cast<int>(cx + rx * 0.48f), static_cast<int>(cy + 5.0f), rx * 0.62f, ry * 0.75f, cloudCol);
        }
    }
    pipeline_.SetFrameUniforms(activeCam.position, sunDir, globalTime_);
    pipeline_.SetPointLights(lights, 2);

    BeginMode3D(activeCam);
    RenderScenePass(RenderPass::Cel);
    if (outlinesEnabled_) {
        RenderScenePass(RenderPass::Outline);
    }
    // HD-2D Paper Chibi Sprites (bottom-pivoted depth-tested billboards + contact shadows + VFX)
    if (hd2dSpritesEnabled_ && sprites_.IsReady()) {
        sprites_.SetFrameUniforms(sunDir, fogRgb, pipeline_.LastFogStart(), pipeline_.LastFogEnd());
        const PartyMemberSlot& ldr = party_.Slots()[0];
        const Vector3 fPos = (mode_ == GameMode::PrologueCampfire) ? campfirePos_ : ToVec3(ldr.pos);

        if (mode_ == GameMode::PrologueCampfire) {
            for (int i = 0; i < HERO_CLASS_COUNT; ++i) {
                const float arc = -1.22f + static_cast<float>(i) * 0.488f;
                const bool isSel = (i == selectedClass_);
                const float dist = isSel ? 2.45f : 3.35f;
                const float hx = campfirePos_.x + std::sin(arc) * dist;
                const float hz = campfirePos_.z + std::cos(arc) * dist;
                const float hy = world_.SampleHeight(hx, hz);
                const bool flip = (hx > campfirePos_.x);
                sprites_.DrawHero(activeCam, i, {hx, hy, hz}, hy,
                                  campfireRigs_[static_cast<size_t>(i)], flip, 1.0f, globalTime_);
            }
        } else {
            // NPCs
            for (const auto& npc : npcs_.Npcs()) {
                if (Dist2D(fPos.x, fPos.z, npc.pos.x, npc.pos.z) > BUILDING_DRAW_DIST) continue;
                if (!sprites_.HasNpc(static_cast<int>(npc.archetype))) continue;
                sprites_.DrawNpc(activeCam, static_cast<int>(npc.archetype), npc.pos,
                                 world_.SampleHeight(npc.pos.x, npc.pos.z), false, globalTime_);
            }
            // Active Mount (Warhorse / Sky-Drake)
            if (mounts_.IsMounted()) {
                const Vector3 mp = mounts_.MountPos();
                const float gy = world_.SampleHeight(mp.x, mp.z);
                const Vector3 mv{std::sin(ldr.yaw) * mounts_.Speed(), 0.0f, std::cos(ldr.yaw) * mounts_.Speed()};
                const float sqX = ChibiSpriteRenderer::UpdateFlipState(partyFlip_[0], mv, activeCam, dt);
                const int slotIdx = (mounts_.CurrentMount() == ActiveMount::Horse) ? 1 : 4;
                const float hop = mounts_.IsAirborne() ? (std::sin(globalTime_ * 7.5f) * 0.16f) : (std::fabs(std::sin(mounts_.GaitPhase())) * 0.18f);
                const float rock = mounts_.IsAirborne() ? (mounts_.Pitch() * 0.35f) : (std::sin(mounts_.GaitPhase() * 2.0f) * 0.06f);
                sprites_.DrawMount(activeCam, slotIdx, mp, gy, mounts_.CurrentMount() == ActiveMount::SkyDrake ? 3.55f : 2.95f,
                                   !partyFlip_[0].facingRight, rock, mounts_.BankRoll() * 0.45f, hop, globalTime_);
                (void)sqX;
            }
            // Party Heroes
            for (int i = 0; i < 4; ++i) {
                const PartyMemberSlot& s = party_.Slots()[static_cast<size_t>(i)];
                if (s.mode == PartySlotMode::Open) continue;
                if (i == 0 && mounts_.IsMounted()) continue;
                if (!sprites_.HasHero(s.classId)) continue;
                const Vector3 mv{std::sin(s.yaw) * s.moveSpeedNorm * 6.0f, 0.0f, std::cos(s.yaw) * s.moveSpeedNorm * 6.0f};
                const float sqX = ChibiSpriteRenderer::UpdateFlipState(partyFlip_[static_cast<size_t>(i)], mv, activeCam, dt);
                sprites_.DrawHero(activeCam, s.classId, ToVec3(s.pos), world_.SampleHeight(s.pos.x, s.pos.z),
                                  partyRigs_[static_cast<size_t>(i)], !partyFlip_[static_cast<size_t>(i)].facingRight, sqX, globalTime_);
            }
            // Enemies
            if (enemyFlip_.size() < combat_.Raiders().size()) enemyFlip_.resize(combat_.Raiders().size());
            for (size_t ei = 0; ei < combat_.Raiders().size(); ++ei) {
                const auto& r = combat_.Raiders()[ei];
                if (r.state == RaiderState::Dead) continue;
                if (r.campId != -1 && Dist2D(ldr.pos.x, ldr.pos.z, r.pos.x, r.pos.z) > ENEMY_STREAM_RADIUS) continue;
                if (!sprites_.HasEnemy(static_cast<int>(r.tier))) continue;
                const Vector3 emv{std::sin(r.yaw) * 2.0f, 0.0f, std::cos(r.yaw) * 2.0f};
                const float esq = ChibiSpriteRenderer::UpdateFlipState(enemyFlip_[ei], emv, activeCam, dt);
                sprites_.DrawEnemy(activeCam, static_cast<int>(r.tier), r.pos, world_.SampleHeight(r.pos.x, r.pos.z),
                                   r.rig, static_cast<int>(r.telegraph), r.scale, !enemyFlip_[ei].facingRight, esq, globalTime_);
            }
            // Soft alpha-blended HD-2D VFX sprite bursts (slash, parry, arcane, heal, drakefire, telegraph)
            sprites_.RenderVfx(activeCam);
        }
    }
    // Campfire embers & rising Oakhaven smoke puffs
    for (const auto& sp : smokePuffs_) {
        const float life = ClampF(1.0f - (sp.age / sp.maxAge), 0.0f, 1.0f);
        Color c = sp.color;
        c.a = static_cast<unsigned char>(c.a * life);
        DrawSphere(sp.pos, sp.size * (0.7f + (1.0f - life) * 0.9f), c);
    }
    // Hermite weapon slash ribbon trails, spell projectiles, runes & sparks
    if (mode_ == GameMode::Exploring) {
        for (const auto& tr : partyTrails_) tr.Draw(pipeline_.RibbonShader());
        for (const auto& rn : combat_.Runes()) {
            const float p = ClampF(rn.age / rn.maxAge, 0.0f, 1.0f);
            Color c = rn.color; c.a = static_cast<unsigned char>((1.0f - p) * 235.0f);
            const float rr = rn.radius * (rn.kind == 4 ? LerpF(0.3f, 1.4f, p) : LerpF(0.55f, 1.0f, p));
            DrawCylinderWires({rn.pos.x, rn.pos.y + 0.08f, rn.pos.z}, rr, rr, 0.06f, 28, c);
            if (rn.kind == 1) { // Sunbeam vertical pillar
                DrawCylinder({rn.pos.x, rn.pos.y + 5.0f, rn.pos.z}, rr * 0.45f, rr * 0.55f, 10.0f, 20, {255, 236, 128, static_cast<unsigned char>((1.0f - p) * 140.0f)});
            } else if (rn.kind == 3) { // Crimson cracked ember crater disc
                DrawCylinder({rn.pos.x, rn.pos.y + 0.03f, rn.pos.z}, rr * 0.72f, rr * 0.85f, 0.08f, 18, {255, 72, 32, static_cast<unsigned char>((1.0f - p) * 175.0f)});
            }
        }
        for (const auto& pr : combat_.Projectiles()) {
            DrawSphere(pr.pos, pr.radius, pr.color);
            DrawSphere(pr.pos, pr.radius * 0.5f, WHITE);
        }
        for (const auto& sp : combat_.Particles()) {
            const float lr = ClampF(sp.life / sp.maxLife, 0.0f, 1.0f);
            Color c = sp.color; c.a = static_cast<unsigned char>(lr * 255.0f);
            DrawSphere(sp.pos, sp.size * lr, c);
        }
    }
    EndMode3D();

    // Pass 4 & 5: FXAA 3.11 + Subtle Bloom Composite + Fantasy HUD
    pipeline_.EndSceneAndPostProcess(skyBg, fxaaEnabled_, bloomEnabled_);

    HudActions act{};
    if (mode_ == GameMode::PrologueCampfire) {
        act = hud_.DrawCampfirePrologue(selectedClass_, party_, globalTime_);
    } else {
        const PartyMemberSlot& l = party_.Slots()[0];
        const Vector3 shPos{STRONGHOLD_WORLD_X, 18.0f, STRONGHOLD_WORLD_Z};
        const float distStronghold = Dist2D(l.pos.x, l.pos.z, shPos.x, shPos.z);
        const NpcUnit* nearNpc = npcs_.FindNearestInteractable(ToVec3(l.pos), 5.5f);
        const HudSettingsState hs{
            settingsOpen_, skillMenuOpen_, worldMapOpen_, journalOpen_, diagPanelOpen_, touchCtrl_.IsActive(), subtitlesEnabled_, dialogueNpcId_,
            fxaaEnabled_, bloomEnabled_, outlinesEnabled_, hd2dSpritesEnabled_,
            activeTier_, pipeline_.Quality().name, &worldMapTex_, &settlements_.Settlements(),
            &camps_.Camps(), &npcs_, &story_, &dialogue_, &audio_, &mounts_, &sprites_, &updater_, nearNpc, toastText_.c_str(), ClampF(toastTimer_, 0.0f, 1.0f),
            world_.ResidentChunkCount(), world_.ActiveTreeInstanceCount(),
            pipeline_.GetDebugView(), activeCam.position, pipeline_.LastFogStart(), pipeline_.LastFogEnd()
        };
        act = hud_.DrawExplorationHud(cameraRig_.Camera(), party_, combat_, cameraRig_.Yaw(), distStronghold, shPos, hs,
                                      sampleRigTriCount_, party_.Net().IsOpen());
        if (!settingsOpen_ && !skillMenuOpen_ && !worldMapOpen_ && !journalOpen_ && dialogueNpcId_ < 0) {
            const bool nearInt = (nearNpc != nullptr) || (mounts_.DrakeFreed() && !mounts_.DrakeUnlocked() &&
                Dist2D(l.pos.x, l.pos.z, mounts_.DrakeStockadePos().x, mounts_.DrakeStockadePos().z) < 10.5f);
            touchCtrl_.Draw(GetScreenWidth(), GetScreenHeight(), mounts_.IsAirborne(),
                            mounts_.HorseUnlocked(), mounts_.DrakeUnlocked(), nearInt,
                            story_.PotionCharges(), story_.MaxPotionCharges(), audio_.IsMuted(), globalTime_);
        }
    }
    ApplyHudActions(act);

    EndDrawing();

    framesRendered_ += 1;
    if (opts_.smokeFrames > 0 && framesRendered_ >= opts_.smokeFrames) {
        shouldQuit_ = true;
    }
}

void GameApp::Shutdown() {
    if (cursorLocked_) EnableCursor();
    party_.StopLan();

    Mesh* ms[] = {
        &meadowMesh_, &oakTreeMesh_, &pineTreeMesh_, &boulderMesh_,
        &campfireLogsMesh_, &campfireFlameMesh_, &ruinedCottageMesh_,
        &ashfangSigilMesh_, &sigilRuneMesh_
    };
    for (Mesh* m : ms) {
        if (m->vertexCount > 0 || m->vaoId > 0) UnloadMesh(*m);
        *m = {};
    }
    if (meadowTex_.id > 0) UnloadTexture(meadowTex_);
    if (worldMapTex_.id > 0) UnloadTexture(worldMapTex_);
    updater_.Shutdown();
    sprites_.Shutdown();
    worldTex_.Shutdown();
    mounts_.Shutdown();
    audio_.Shutdown();
    camps_.Shutdown();
    settlements_.Shutdown();
    world_.Shutdown();
    rigLib_.Shutdown();
    pipeline_.Shutdown();
    CloseWindow();
}

void GameApp::TriggerHeroBark(HeroBarkTrigger trig, bool force) {
    if (!force && dialogue_.HeroBarkCooldown() > 0.0f) return;
    const auto& l = party_.Slots()[0];
    const auto& w = GetWeaponDef(combat_.HeroStates()[0].weaponId);
    const std::string line = dialogue_.GenerateHeroBark(trig, w.shortName);
    dialogue_.PushWorldBark(GetHeroClassDef(l.classId).name, line, ToVec3(l.pos), VoiceRegisterKind::Hero, true, 3.6f);
    audio_.PlayVoiceCadence(VoiceRegisterKind::Hero, line);
}

void GameApp::PerformQuickSave() {
    SaveSnapshot snap;
    const auto& l = party_.Slots()[0];
    const auto& hs = combat_.HeroStates()[0];
    snap.worldSeed = WORLD_SEED;
    snap.classId = l.classId;
    snap.level = l.level;
    snap.xp = hs.xp;
    snap.skillPoints = hs.skillPoints;
    snap.playerPos = ToVec3(l.pos);
    snap.equippedWeaponId = static_cast<int>(hs.weaponId);
    snap.gold = story_.Gold();
    snap.blueprints = story_.WeaponBlueprints();
    snap.potionUpgradeLevel = story_.PotionUpgradeLevel();
    snap.potionCharges = story_.PotionCharges();
    snap.forgeTiers = story_.GetForgeTiers();
    snap.clueMask = story_.GetClueMask();
    snap.regionalCampsRevealed = story_.RegionalCampsRevealed();
    snap.horseUnlocked = mounts_.HorseUnlocked();
    snap.drakeFreed = mounts_.DrakeFreed();
    snap.drakeUnlocked = mounts_.DrakeUnlocked();
    snap.strongholdGateOpen = camps_.IsStrongholdGateOpen();
    snap.epilogueTriggered = story_.EpilogueTriggered();
    snap.quests = story_.Quests();
    snap.skillTreeMask = hs.skillTree.GetUnlockedMask();
    if (SaveSystem::WriteSaveFile(DEFAULT_SAVE_FILE, snap)) {
        ShowToast("Game Saved [F5]", 2.4f);
    } else {
        ShowToast("Save Failed", 2.4f);
    }
}

void GameApp::PerformQuickLoad() {
    SaveSnapshot snap;
    if (!SaveSystem::ReadSaveFile(DEFAULT_SAVE_FILE, snap)) {
        ShowToast("No save file found", 2.4f);
        return;
    }
    selectedClass_ = std::clamp(snap.classId, 0, HERO_CLASS_COUNT - 1);
    party_.InitSolo(static_cast<uint8_t>(selectedClass_), snap.playerPos.x, snap.playerPos.y, snap.playerPos.z, kPi);
    party_.SlotsMutable()[0].level = snap.level;
    auto& hs = combat_.HeroStates()[0];
    hs.xp = snap.xp;
    hs.skillPoints = snap.skillPoints;
    hs.weaponId = static_cast<WeaponId>(std::clamp(snap.equippedWeaponId, 0, WEAPON_COUNT - 1));
    hs.skillTree.SetUnlockedMask(snap.skillTreeMask);
    story_.RestoreFromSave(snap.gold, snap.blueprints, snap.potionUpgradeLevel, snap.potionCharges,
                           snap.forgeTiers, snap.clueMask, snap.regionalCampsRevealed,
                           snap.epilogueTriggered, snap.quests);
    mounts_.SetHorseUnlocked(snap.horseUnlocked);
    mounts_.SetDrakeFreed(snap.drakeFreed);
    mounts_.SetDrakeUnlocked(snap.drakeUnlocked);
    camps_.SetStrongholdGateOpen(snap.strongholdGateOpen);
    story_.SyncNpcBeacons(npcs_);
    cameraRig_.SnapTo(snap.playerPos);
    ShowToast("Game Loaded [F7]", 2.6f);
}

} // namespace ec
