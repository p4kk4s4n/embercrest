#include "entities/MountSystem.hpp"

#include <algorithm>
#include <cmath>
#include "core/Config.hpp"
#include "render/ProceduralMesh.hpp"

namespace ec {

namespace {

MeshData BuildHorseBodyMesh() {
    MeshData m;
    const Color chestnut{138, 82, 46, 255};  // Rich bay-chestnut coat (artwork match)
    const Color darkBrown{54, 34, 26, 255};  // Espresso mane & tail
    const Color muzzle{204, 162, 126, 255};

    // Rounded chibi body + chest + rump
    m.Append(ProceduralMesh::BuildSuperellipsoid(0.46f, 0.44f, 0.88f, 0.72f, 0.74f, 20, 14, chestnut, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 0.92f, 0.0f), "h_torso");
    // Neck + chibi head + cream muzzle
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.28f, 0.22f, 0.72f, 12, 4, chestnut, ProceduralMesh::kMatCloth),
             MatrixFromTRS({0.0f, 1.05f, 0.62f}, {0.65f, 0.0f, 0.0f}, {1, 1, 1}), "h_neck");
    m.Append(ProceduralMesh::BuildSuperellipsoid(0.26f, 0.24f, 0.36f, 0.68f, 0.72f, 16, 12, chestnut, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 1.56f, 1.02f), "h_head");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.14f, 1, muzzle, ProceduralMesh::kMatSkin),
             MatrixTranslate(0.0f, 1.48f, 1.32f), "h_muzzle");
    // Ears
    const MeshData ear = ProceduralMesh::BuildTaperedCapsule(0.06f, 0.015f, 0.22f, 8, 2, chestnut, ProceduralMesh::kMatCloth);
    m.Append(ear, MatrixFromTRS({-0.14f, 1.76f, 0.94f}, {0.15f, 0.0f, 0.25f}, {1, 1, 1}), "h_ear_l");
    m.Append(ear, MatrixFromTRS({ 0.14f, 1.76f, 0.94f}, {0.15f, 0.0f, -0.25f}, {1, 1, 1}), "h_ear_r");
    // Flowing dark mane & spline tail
    m.Append(ProceduralMesh::BuildBeveledBox(0.12f, 0.68f, 0.28f, 0.05f, darkBrown, ProceduralMesh::kMatCloth),
             MatrixFromTRS({0.0f, 1.42f, 0.68f}, {0.58f, 0.0f, 0.0f}, {1, 1, 1}), "h_mane");
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.11f, 0.05f, 0.88f, 10, 4, darkBrown, ProceduralMesh::kMatCloth),
             MatrixFromTRS({0.0f, 0.98f, -0.88f}, {-0.45f, 0.0f, 0.0f}, {1, 1, 1}), "h_tail");
    return m;
}

MeshData BuildHorseLegMesh() {
    MeshData m;
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.10f, 0.13f, 0.66f, 10, 3, {138, 82, 46, 255}, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, -0.34f, 0.0f), "h_leg");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.11f, 1, {218, 212, 202, 255}, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, -0.60f, 0.0f), "h_sock");
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.11f, 0.10f, 0.14f, 8, 2, {54, 42, 36, 255}, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, -0.70f, 0.0f), "h_hoof");
    return m;
}

MeshData BuildHorseSaddleMesh() {
    MeshData m;
    const Color leather{112, 66, 38, 255};
    const Color bedroll{196, 178, 138, 255};
    m.Append(ProceduralMesh::BuildBeveledBox(0.76f, 0.18f, 0.78f, 0.08f, leather, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 1.32f, 0.0f), "saddle_seat");
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.14f, 0.14f, 0.68f, 10, 2, bedroll, ProceduralMesh::kMatCloth),
             MatrixFromTRS({0.0f, 1.44f, -0.36f}, {0.0f, 0.0f, kPi * 0.5f}, {1, 1, 1}), "bedroll");
    m.Append(ProceduralMesh::BuildBeveledBox(0.24f, 0.34f, 0.38f, 0.06f, leather, ProceduralMesh::kMatCloth),
             MatrixTranslate(-0.46f, 1.05f, -0.32f), "bag_l");
    m.Append(ProceduralMesh::BuildBeveledBox(0.24f, 0.34f, 0.38f, 0.06f, leather, ProceduralMesh::kMatCloth),
             MatrixTranslate( 0.46f, 1.05f, -0.32f), "bag_r");
    return m;
}

MeshData BuildDrakeBodyMesh() {
    MeshData m;
    const Color teal{52, 156, 148, 255};     // Sea-teal scales (artwork match)
    const Color belly{224, 214, 164, 255};   // Warm butter-cream belly
    const Color horn{162, 132, 88, 255};
    const Color flame{255, 144, 32, 255};
    const MaterialSpec glow{0.0f, 0.25f, 1.65f};

    // Chibi Sky-Drake rounded body + warm cream belly
    m.Append(ProceduralMesh::BuildSuperellipsoid(0.62f, 0.50f, 0.96f, 0.70f, 0.74f, 20, 14, teal, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 0.88f, 0.0f), "d_torso");
    m.Append(ProceduralMesh::BuildSuperellipsoid(0.46f, 0.32f, 0.72f, 0.7f, 0.7f, 14, 10, belly, ProceduralMesh::kMatCloth),
             MatrixTranslate(0.0f, 0.66f, 0.14f), "d_belly");
    // Neck + cute horned drake head + glowing amber eyes
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.32f, 0.26f, 0.82f, 12, 4, teal, ProceduralMesh::kMatStone),
             MatrixFromTRS({0.0f, 1.12f, 0.72f}, {0.58f, 0.0f, 0.0f}, {1, 1, 1}), "d_neck");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.42f, 2, teal, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 1.62f, 1.16f), "d_head");
    m.Append(ProceduralMesh::BuildSuperellipsoid(0.24f, 0.18f, 0.28f, 0.65f, 0.65f, 12, 8, teal, ProceduralMesh::kMatStone),
             MatrixTranslate(0.0f, 1.54f, 1.50f), "d_snout");
    const MeshData hMesh = ProceduralMesh::BuildTaperedCapsule(0.08f, 0.015f, 0.44f, 8, 2, horn, ProceduralMesh::kMatStone);
    m.Append(hMesh, MatrixFromTRS({-0.24f, 1.90f, 0.96f}, {-0.55f, 0.0f, 0.35f}, {1, 1, 1}), "d_horn_l");
    m.Append(hMesh, MatrixFromTRS({ 0.24f, 1.90f, 0.96f}, {-0.55f, 0.0f, -0.35f}, {1, 1, 1}), "d_horn_r");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.085f, 1, {255, 206, 62, 255}, glow),
             MatrixTranslate(-0.22f, 1.66f, 1.46f), "d_eye_l");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.085f, 1, {255, 206, 62, 255}, glow),
             MatrixTranslate( 0.22f, 1.66f, 1.46f), "d_eye_r");
    // Sweeping tail + glowing ember tail-flame
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.28f, 0.06f, 1.75f, 10, 4, teal, ProceduralMesh::kMatStone),
             MatrixFromTRS({0.0f, 0.72f, -1.55f}, {-1.25f, 0.0f, 0.0f}, {1, 1, 1}), "d_tail");
    m.Append(ProceduralMesh::BuildLoopIcosphere(0.22f, 2, flame, glow),
             MatrixTranslate(0.0f, 1.08f, -2.35f), "d_tail_flame");
    // 4 sturdy clawed legs
    for (float lx : {-0.44f, 0.44f}) {
        for (float lz : {-0.46f, 0.46f}) {
            m.Append(ProceduralMesh::BuildTaperedCapsule(0.16f, 0.14f, 0.62f, 10, 2, teal, ProceduralMesh::kMatStone),
                     MatrixTranslate(lx, 0.24f, lz), "d_leg");
        }
    }
    return m;
}

MeshData BuildDrakeWingMesh() {
    // Cubic-Bezier curved wing membrane (amber-orange) + teal wing spar
    MeshData m;
    const Color spar{44, 138, 132, 255};
    const Color membrane{238, 144, 58, 255};

    Vector3 ctrl[4][4];
    for (int r = 0; r < 4; ++r) {
        const float u = static_cast<float>(r) / 3.0f; // root -> tip
        for (int c = 0; c < 4; ++c) {
            const float v = static_cast<float>(c) / 3.0f; // leading edge -> trailing edge
            const float x = u * 2.65f;
            const float y = std::sin(u * kPi) * 0.42f - v * 0.16f;
            const float z = 0.25f - v * (1.15f + u * 0.55f);
            ctrl[r][c] = {x, y, z};
        }
    }
    m.Append(ProceduralMesh::BuildCubicBezierPatch(ctrl, 8, 6, 0.055f, membrane, ProceduralMesh::kMatCloth),
             MatrixIdentity(), "wing_mem");
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.10f, 0.045f, 2.75f, 8, 3, spar, ProceduralMesh::kMatStone),
             MatrixFromTRS({1.35f, 0.24f, 0.22f}, {0.0f, 0.0f, kPi * 0.5f}, {1, 1, 1}), "wing_spar");
    return m;
}

MeshData BuildChainPylonMesh() {
    MeshData m;
    const Color obsidian{42, 36, 46, 255};
    const Color rune{255, 114, 28, 255};
    const MaterialSpec glow{0.0f, 0.25f, 1.75f};
    m.Append(ProceduralMesh::BuildTaperedCapsule(0.95f, 0.42f, 5.2f, 8, 3, obsidian, ProceduralMesh::kMatStone),
             MatrixIdentity(), "pylon_body");
    m.Append(ProceduralMesh::BuildBeveledBox(0.28f, 3.6f, 1.15f, 0.05f, rune, glow),
             MatrixTranslate(0.0f, 2.5f, 0.15f), "pylon_rune");
    return m;
}

MeshData BuildChainLinkMesh() {
    return ProceduralMesh::BuildBeveledBox(0.32f, 0.32f, 1.0f, 0.08f, {74, 68, 76, 255}, ProceduralMesh::kMatSteel);
}

} // namespace

void MountSystem::Init(Vector3 stockadePitPos) {
    stockadePos_ = stockadePitPos;
    pos_ = stockadePitPos;
    activeMount_ = ActiveMount::None;
    horseUnlocked_ = false;
    drakeFreed_ = false;
    drakeUnlocked_ = false;
    airborne_ = false;
    wingTrailL_.Clear();
    wingTrailR_.Clear();

    for (int i = 0; i < 3; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 3.0f) + 0.35f;
        pylons_[static_cast<size_t>(i)] = {
            {stockadePitPos.x + std::cos(a) * 6.8f, stockadePitPos.y, stockadePitPos.z + std::sin(a) * 6.8f},
            80.0f, 80.0f, false
        };
    }
}

void MountSystem::InitGpuResources() {
    if (gpuReady_) return;
    horseBodyMesh_   = BuildHorseBodyMesh().UploadToRaylibMesh();
    horseLegMesh_    = BuildHorseLegMesh().UploadToRaylibMesh();
    horseSaddleMesh_ = BuildHorseSaddleMesh().UploadToRaylibMesh();
    drakeBodyMesh_   = BuildDrakeBodyMesh().UploadToRaylibMesh();
    drakeWingMesh_   = BuildDrakeWingMesh().UploadToRaylibMesh();
    drakeSaddleMesh_ = BuildHorseSaddleMesh().UploadToRaylibMesh();
    chainPylonMesh_  = BuildChainPylonMesh().UploadToRaylibMesh();
    chainLinkMesh_   = BuildChainLinkMesh().UploadToRaylibMesh();
    gpuReady_ = true;
}

void MountSystem::Shutdown() {
    if (!gpuReady_) return;
    auto u = [](Mesh& m) { if (m.vertexCount > 0) UnloadMesh(m); m = {}; };
    u(horseBodyMesh_); u(horseLegMesh_); u(horseSaddleMesh_);
    u(drakeBodyMesh_); u(drakeWingMesh_); u(drakeSaddleMesh_);
    u(chainPylonMesh_); u(chainLinkMesh_);
    gpuReady_ = false;
}

int MountSystem::PylonsRemaining() const {
    int n = 0;
    for (const auto& p : pylons_) if (!p.shattered) ++n;
    return n;
}

bool MountSystem::ToggleHorse(Vector3 playerPos, float playerYaw) {
    if (!horseUnlocked_) return false;
    if (activeMount_ == ActiveMount::Horse) {
        Dismount();
        return false;
    }
    activeMount_ = ActiveMount::Horse;
    airborne_ = false;
    pos_ = playerPos;
    yaw_ = playerYaw;
    pitch_ = 0.0f;
    bankRoll_ = 0.0f;
    return true;
}

bool MountSystem::ToggleSkyDrake(Vector3 playerPos, float playerYaw) {
    if (!drakeUnlocked_) return false;
    if (activeMount_ == ActiveMount::SkyDrake) {
        Dismount();
        return false;
    }
    activeMount_ = ActiveMount::SkyDrake;
    pos_ = playerPos;
    yaw_ = playerYaw;
    pitch_ = 0.0f;
    bankRoll_ = 0.0f;
    wingTrailL_.Clear();
    wingTrailR_.Clear();
    return true;
}

void MountSystem::Dismount() {
    activeMount_ = ActiveMount::None;
    airborne_ = false;
    speed_ = 0.0f;
    pitch_ = 0.0f;
    bankRoll_ = 0.0f;
}

bool MountSystem::DamageChainPylons(Vector3 attackPos, float radius, float dmg, std::string& outToast) {
    bool hitAny = false;
    for (auto& p : pylons_) {
        if (p.shattered) continue;
        if (Dist2D(attackPos.x, attackPos.z, p.pos.x, p.pos.z) <= radius + 1.6f) {
            hitAny = true;
            p.hp -= dmg;
            if (p.hp <= 0.0f) {
                p.hp = 0.0f;
                p.shattered = true;
                const int rem = PylonsRemaining();
                if (rem == 0) {
                    drakeFreed_ = true;
                    outToast = "ALL 3 CHAIN PYLONS SHATTERED! Press [E] near the Sky-Drake to tame it!";
                } else {
                    outToast = "Chain Pylon shattered! (" + std::to_string(rem) + " remaining)";
                }
            }
        }
    }
    return hitAny;
}

bool MountSystem::TryTameFreedDrake(Vector3 playerPos, std::string& outToast) {
    if (!drakeFreed_ || drakeUnlocked_) return false;
    if (Dist2D(playerPos.x, playerPos.z, stockadePos_.x, stockadePos_.z) > 10.5f) return false;
    drakeUnlocked_ = true;
    outToast = "EMBER-TEAL SKY-DRAKE TAMED! Press [G] anytime to summon & soar!";
    return true;
}

void MountSystem::Update(PartyMemberSlot& leader,
                         const PlayerInputFrame& input,
                         bool ascendHeld,
                         bool descendHeld,
                         const SkillBonuses& sb,
                         const WorldGen& world,
                         float globalTime,
                         float dt,
                         bool& outStepHoof,
                         bool& outWingFlap) {
    outStepHoof = false;
    outWingFlap = false;
    drakefireCd_ = std::max(0.0f, drakefireCd_ - dt);

    if (activeMount_ == ActiveMount::None) {
        wingTrailL_.Update(dt);
        wingTrailR_.Update(dt);
        return;
    }

    const float mx = PlayerInputFrame::DequantizeAxis(input.moveX);
    const float mz = PlayerInputFrame::DequantizeAxis(input.moveZ);
    const float moveMag = ClampF(std::sqrt(mx * mx + mz * mz), 0.0f, 1.0f);
    const float groundY = world.SampleHeight(pos_.x, pos_.z);

    if (moveMag > 0.08f) {
        const float targetYaw = std::atan2(mx, mz);
        const float diff = WrapAngle(targetYaw - yaw_);
        yaw_ = LerpAngle(yaw_, targetYaw, ClampF(dt * 8.0f, 0.0f, 1.0f));
        bankRoll_ = LerpF(bankRoll_, ClampF(-diff * 0.6f, -0.45f, 0.45f), dt * 6.0f);
    } else {
        bankRoll_ = LerpF(bankRoll_, 0.0f, dt * 6.0f);
    }

    if (activeMount_ == ActiveMount::Horse) {
        const bool onRoad = world.SampleRoadWeight(pos_.x, pos_.z) > 0.2f;
        const float maxSpd = 14.5f * (onRoad ? 1.25f : 1.0f) * sb.moveSpeedMult;
        speed_ = LerpF(speed_, moveMag * maxSpd, dt * 6.0f);
        pos_.x = ClampF(pos_.x + std::sin(yaw_) * speed_ * dt, -WORLD_HALF_EXTENT + 45.0f, WORLD_HALF_EXTENT - 45.0f);
        pos_.z = ClampF(pos_.z + std::cos(yaw_) * speed_ * dt, -WORLD_HALF_EXTENT + 45.0f, WORLD_HALF_EXTENT - 45.0f);
        pos_.y = world.SampleHeight(pos_.x, pos_.z);
        gaitPhase_ += speed_ * dt * 1.1f;

        if (speed_ > 2.5f) {
            hoofAccum_ += dt * (speed_ / 5.2f);
            if (hoofAccum_ >= 1.0f) { hoofAccum_ -= 1.0f; outStepHoof = true; }
        }
    } else {
        // Sky-Drake: ground trot -> Space launch -> full 3D aerial flight -> Ctrl hover-landing
        if (ascendHeld) {
            airborne_ = true;
            pos_.y = std::min(165.0f, pos_.y + 18.0f * dt);
            pitch_ = LerpF(pitch_, -0.26f, dt * 5.0f);
        } else if (descendHeld && airborne_) {
            pos_.y -= 16.0f * dt;
            pitch_ = LerpF(pitch_, 0.24f, dt * 5.0f);
            if (pos_.y <= groundY + 0.35f) {
                pos_.y = groundY;
                airborne_ = false;
                pitch_ = 0.0f;
            }
        } else {
            pitch_ = LerpF(pitch_, 0.0f, dt * 4.0f);
        }

        const float maxSpd = (airborne_ ? 26.0f : 12.5f) * sb.moveSpeedMult;
        speed_ = LerpF(speed_, moveMag * maxSpd, dt * 4.8f);
        pos_.x = ClampF(pos_.x + std::sin(yaw_) * speed_ * dt, -WORLD_HALF_EXTENT + 45.0f, WORLD_HALF_EXTENT - 45.0f);
        pos_.z = ClampF(pos_.z + std::cos(yaw_) * speed_ * dt, -WORLD_HALF_EXTENT + 45.0f, WORLD_HALF_EXTENT - 45.0f);
        if (!airborne_) {
            pos_.y = world.SampleHeight(pos_.x, pos_.z);
            gaitPhase_ += speed_ * dt;
        } else {
            pos_.y = std::max(world.SampleHeight(pos_.x, pos_.z) + 0.8f, pos_.y);
            flapAccum_ += dt * (1.2f + (ascendHeld ? 1.1f : 0.0f));
            if (flapAccum_ >= 1.0f) { flapAccum_ -= 1.0f; outWingFlap = true; }
        }

        const float flapRate = airborne_ ? (ascendHeld ? 8.2f : 5.2f) : 1.8f;
        wingFlapAngle_ = std::sin(globalTime * flapRate) * (airborne_ ? 0.58f : 0.14f);

        // Emit subtle wind ribbons from Sky-Drake wingtips while airborne
        if (airborne_ && speed_ > 6.0f) {
            const Matrix dm = MatrixFromPosYawScale(pos_, yaw_, {1.0f, 1.0f, 1.0f});
            const Vector3 tipL = Vector3Transform({-3.0f, 1.3f + wingFlapAngle_ * 1.4f, -0.4f}, dm);
            const Vector3 tipR = Vector3Transform({ 3.0f, 1.3f + wingFlapAngle_ * 1.4f, -0.4f}, dm);
            wingTrailL_.Emit(tipL, Vector3Add(tipL, {0.0f, -0.18f, 0.0f}), {225, 244, 255, 165}, {180, 224, 255, 0}, 0.28f);
            wingTrailR_.Emit(tipR, Vector3Add(tipR, {0.0f, -0.18f, 0.0f}), {225, 244, 255, 165}, {180, 224, 255, 0}, 0.28f);
        }
        wingTrailL_.Update(dt);
        wingTrailR_.Update(dt);
    }

    leader.pos = {pos_.x, pos_.y, pos_.z};
    leader.yaw = yaw_;
    leader.moveSpeedNorm = ClampF(speed_ / 14.0f, 0.0f, 1.0f);
}

void MountSystem::Render(RenderPass pass, ShaderPipeline& pipeline, Shader ribbonShader, float globalTime) const {
    if (!gpuReady_) return;

    // Draw Stronghold East Beast-Stockade Chain Pylons + Captive Sky-Drake (until tamed!)
    for (const auto& p : pylons_) {
        if (p.shattered) continue;
        pipeline.DrawMeshPart(pass, chainPylonMesh_, MatrixTranslate(p.pos.x, p.pos.y, p.pos.z));
        // Heavy chain segments connecting pylon -> pit center
        const Vector3 mid{(p.pos.x + stockadePos_.x) * 0.5f, p.pos.y + 1.8f, (p.pos.z + stockadePos_.z) * 0.5f};
        const float ang = std::atan2(stockadePos_.x - p.pos.x, stockadePos_.z - p.pos.z);
        for (float t : {0.25f, 0.5f, 0.75f}) {
            const Vector3 lp{LerpF(p.pos.x, stockadePos_.x, t), p.pos.y + 2.1f - std::sin(t * kPi) * 0.9f, LerpF(p.pos.z, stockadePos_.z, t)};
            pipeline.DrawMeshPart(pass, chainLinkMesh_, MatrixFromPosYawScale(lp, ang, {1.0f, 1.0f, 1.0f}));
        }
        (void)mid;
    }

    if (!drakeUnlocked_) {
        const float breathe = std::sin(globalTime * 2.8f) * 0.05f;
        const Matrix dm = MatrixFromPosYawScale({stockadePos_.x, stockadePos_.y + breathe, stockadePos_.z},
                                                globalTime * 0.25f, {1.05f, 1.05f, 1.05f});
        pipeline.DrawMeshPart(pass, drakeBodyMesh_, dm);
        const float wf = std::sin(globalTime * 2.2f) * 0.20f;
        pipeline.DrawMeshPart(pass, drakeWingMesh_, MatrixMultiply(MatrixFromTRS({0.48f, 1.25f, 0.1f}, {0.0f, 0.0f, wf}, {1, 1, 1}), dm));
        pipeline.DrawMeshPart(pass, drakeWingMesh_, MatrixMultiply(MatrixFromTRS({-0.48f, 1.25f, 0.1f}, {0.0f, 0.0f, -wf}, {-1, 1, 1}), dm));
    }

    // Active Ridden Mount
    if (activeMount_ == ActiveMount::Horse) {
        const Matrix m = MatrixMultiply(
            MatrixFromTRS({0.0f, 0.0f, 0.0f}, {0.0f, yaw_, bankRoll_}, {1.0f, 1.0f, 1.0f}),
            MatrixTranslate(pos_.x, pos_.y, pos_.z));
        pipeline.DrawMeshPart(pass, horseBodyMesh_, m);
        pipeline.DrawMeshPart(pass, horseSaddleMesh_, m);
        const float sw = std::sin(gaitPhase_) * 0.55f * ClampF(speed_ / 10.0f, 0.0f, 1.0f);
        const Vector3 legs[4] = {{-0.28f, 0.72f, 0.54f}, {0.28f, 0.72f, 0.54f}, {-0.28f, 0.72f, -0.54f}, {0.28f, 0.72f, -0.54f}};
        const float ph[4] = {sw, -sw, -sw, sw};
        for (int i = 0; i < 4; ++i) {
            pipeline.DrawMeshPart(pass, horseLegMesh_,
                                  MatrixMultiply(MatrixFromTRS(legs[i], {ph[i], 0.0f, 0.0f}, {1, 1, 1}), m));
        }
    } else if (activeMount_ == ActiveMount::SkyDrake) {
        const Matrix m = MatrixMultiply(
            MatrixFromTRS({0.0f, 0.0f, 0.0f}, {pitch_, yaw_, bankRoll_}, {1.0f, 1.0f, 1.0f}),
            MatrixTranslate(pos_.x, pos_.y, pos_.z));
        pipeline.DrawMeshPart(pass, drakeBodyMesh_, m);
        pipeline.DrawMeshPart(pass, drakeSaddleMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.05f, 0.05f), m));
        pipeline.DrawMeshPart(pass, drakeWingMesh_,
                              MatrixMultiply(MatrixFromTRS({0.46f, 1.24f, 0.12f}, {0.0f, 0.0f, wingFlapAngle_}, {1, 1, 1}), m));
        pipeline.DrawMeshPart(pass, drakeWingMesh_,
                              MatrixMultiply(MatrixFromTRS({-0.46f, 1.24f, 0.12f}, {0.0f, 0.0f, -wingFlapAngle_}, {-1, 1, 1}), m));
        if (pass == RenderPass::Cel && airborne_) {
            wingTrailL_.Draw(ribbonShader);
            wingTrailR_.Draw(ribbonShader);
        }
    }
}

} // namespace ec
