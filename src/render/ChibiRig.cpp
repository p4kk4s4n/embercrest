#include "render/ChibiRig.hpp"

#include <algorithm>
#include <cmath>
#include "raymath.h"
#include "render/ProceduralMesh.hpp"

namespace ec {

ChibiRigState::ChibiRigState() {
    capeSpring.Snap(0.16f);
    squashSpring.Snap(1.0f);
    for (auto& bt : localPose) {
        bt.pos = {0.0f, 0.0f, 0.0f};
        bt.rot = {0.0f, 0.0f, 0.0f, 1.0f};
        bt.scale = {1.0f, 1.0f, 1.0f};
    }
    for (auto& m : worldBones) m = MatrixIdentity();
    for (auto& m : worldSockets) m = MatrixIdentity();
}

void ChibiRigState::SetAnimState(ChibiAnimState next) {
    if (next == state) return;
    prevState = state;
    prevStateTime = stateTime;
    state = next;
    stateTime = 0.0f;
    blendAlpha = 0.0f;
}

void ChibiRigState::TriggerHitFlinch(float duration) {
    hitFlashColor = {255, 118, 108, 255};
    hitFlashTimer = std::max(0.08f, duration);
    squashSpring.Snap(0.84f);
    SetAnimState(ChibiAnimState::HitFlinch);
}

void ChibiRigState::TriggerFlash(Color color, float duration) {
    hitFlashColor = color;
    hitFlashTimer = std::max(0.06f, duration);
}

void ChibiRigState::UpdateTimers(float dt, float speedNorm, float targetYaw, ChibiAnimState desiredState) {
    moveSpeedNorm = ClampF(speedNorm, 0.0f, 1.2f);
    yaw = targetYaw;
    facingRot = QuatSlerp(facingRot, QuatLookRotationY(targetYaw), ClampF(dt * 12.0f, 0.0f, 1.0f));

    if (desiredState != state) {
        SetAnimState(desiredState);
    } else {
        stateTime += dt;
        prevStateTime += dt;
    }

    if (blendAlpha < 1.0f) {
        blendAlpha = std::min(1.0f, blendAlpha + dt / 0.14f);
    }
    if (hitFlashTimer > 0.0f) {
        hitFlashTimer = std::max(0.0f, hitFlashTimer - dt);
    }

    float targetCape = 0.16f + moveSpeedNorm * 0.62f;
    if (state == ChibiAnimState::DodgeRoll) targetCape = 0.85f;
    else if (state == ChibiAnimState::CampfireSeated) targetCape = 0.08f;
    else if (state == ChibiAnimState::HitFlinch) targetCape = 0.52f;
    capeSpring.Update(targetCape, 9.5f, dt);
    squashSpring.Update(1.0f, 14.0f, dt);
}

BoneTransform ChibiRigLibrary::SampleKeyframePose(ChibiAnimState state, float t, float speedNorm,
                                                  float globalTime, float capeLag, BoneId bone) {
    BoneTransform bt{};
    bt.scale = {1.0f, 1.0f, 1.0f};
    bt.rot   = {0.0f, 0.0f, 0.0f, 1.0f};

    const float breath = std::sin(globalTime * 2.8f);
    const float runWave = std::sin(t * 11.8f);
    const float runHop  = std::fabs(runWave) * 0.10f * ClampF(speedNorm, 0.0f, 1.0f);

    switch (bone) {
        case BoneId::Root:
            bt.pos = {0.0f, 0.0f, 0.0f};
            break;

        case BoneId::Pelvis:
            if (state == ChibiAnimState::CampfireSeated) {
                bt.pos = {0.0f, 0.28f + breath * 0.012f, 0.0f};
                bt.rot = QuatFromEuler(-0.08f, 0.0f, 0.0f);
            } else if (state == ChibiAnimState::DodgeRoll) {
                const float p = ClampF(t / 0.42f, 0.0f, 1.0f);
                bt.pos = {0.0f, 0.42f + std::sin(p * kPi) * 0.22f, 0.0f};
                bt.rot = QuatFromAxisAngle({1.0f, 0.0f, 0.0f}, p * kTwoPi);
            } else if (state == ChibiAnimState::HitFlinch) {
                const float p = std::sin(ClampF(t / 0.34f, 0.0f, 1.0f) * kPi);
                bt.pos = {0.0f, 0.54f - p * 0.08f, -p * 0.06f};
                bt.rot = QuatFromEuler(-0.28f * p, 0.0f, std::sin(t * 36.0f) * 0.08f * p);
            } else if (state == ChibiAnimState::Run) {
                bt.pos = {0.0f, 0.56f + runHop, 0.0f};
                bt.rot = QuatFromEuler(0.16f * speedNorm, 0.0f, std::cos(t * 11.8f) * 0.06f * speedNorm);
            } else if (state == ChibiAnimState::ComboHeavy || state == ChibiAnimState::Riposte) {
                const float p = ClampF(t / 0.48f, 0.0f, 1.0f);
                bt.pos = {0.0f, 0.54f - std::sin(p * kPi) * 0.10f, 0.0f};
                bt.rot = QuatFromEuler(0.22f * std::sin(p * kPi), 0.0f, 0.0f);
            } else if (state == ChibiAnimState::Block || state == ChibiAnimState::GuardBreak) {
                bt.pos = {0.0f, 0.50f, 0.0f};
                bt.rot = QuatFromEuler(state == ChibiAnimState::GuardBreak ? -0.25f : -0.06f, 0.0f, 0.0f);
            } else {
                bt.pos = {0.0f, 0.56f + breath * 0.018f, 0.0f};
            }
            break;

        case BoneId::Torso:
            bt.pos = {0.0f, 0.25f, 0.0f};
            if (state == ChibiAnimState::Run) {
                bt.rot = QuatFromEuler(0.06f * speedNorm, -runWave * 0.14f * speedNorm, 0.0f);
                bt.scale = {1.0f, 1.0f + std::fabs(runWave) * 0.04f, 1.0f};
            } else if (state == ChibiAnimState::ComboLight1) {
                const float p = SmoothStep(0.06f, 0.70f, ClampF(t / 0.34f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(0.10f, LerpF(-0.62f, 0.78f, p), 0.0f);
            } else if (state == ChibiAnimState::ComboLight2) {
                const float p = SmoothStep(0.06f, 0.70f, ClampF(t / 0.34f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(0.10f, LerpF(0.72f, -0.78f, p), 0.0f);
            } else if (state == ChibiAnimState::ComboLight3) {
                const float p = SmoothStep(0.10f, 0.75f, ClampF(t / 0.42f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(LerpF(-0.22f, 0.34f, p), LerpF(-0.3f, 0.85f, p), 0.0f);
            } else if (state == ChibiAnimState::ComboHeavy) {
                const float p = SmoothStep(0.18f, 0.76f, ClampF(t / 0.56f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(LerpF(-0.35f, 0.42f, p), LerpF(-0.2f, 0.45f, p), 0.0f);
            } else if (state == ChibiAnimState::Parry) {
                const float p = SmoothStep(0.0f, 0.5f, ClampF(t / 0.22f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(-0.10f, LerpF(-0.45f, 0.55f, p), 0.0f);
            } else if (state == ChibiAnimState::Riposte) {
                const float p = SmoothStep(0.0f, 0.5f, ClampF(t / 0.42f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(0.24f, LerpF(-0.55f, 0.65f, p), 0.0f);
            } else if (state == ChibiAnimState::CampfireSeated) {
                bt.rot = QuatFromEuler(0.14f + breath * 0.03f, 0.0f, 0.0f);
            } else if (state == ChibiAnimState::HitFlinch) {
                const float p = std::sin(ClampF(t / 0.34f, 0.0f, 1.0f) * kPi);
                bt.rot = QuatFromEuler(-0.22f * p, 0.18f * p, 0.0f);
            } else {
                bt.scale = {1.0f - breath * 0.015f, 1.0f + breath * 0.025f, 1.0f - breath * 0.015f};
            }
            break;

        case BoneId::Head:
            // Authentic 1:2 chibi head sits prominently above compact torso
            bt.pos = {0.0f, 0.64f, 0.02f};
            if (state == ChibiAnimState::Run) {
                bt.rot = QuatFromEuler(-0.10f * speedNorm, runWave * 0.08f * speedNorm, std::sin(t * 11.8f) * 0.04f);
            } else if (state == ChibiAnimState::CampfireSeated) {
                bt.rot = QuatFromEuler(0.10f + std::sin(globalTime * 1.4f) * 0.04f, std::sin(globalTime * 0.7f) * 0.14f, 0.0f);
            } else if (state == ChibiAnimState::HitFlinch) {
                const float p = std::sin(ClampF(t / 0.34f, 0.0f, 1.0f) * kPi);
                bt.rot = QuatFromEuler(-0.25f * p, -0.22f * p, 0.12f * p);
            } else {
                bt.rot = QuatFromEuler(breath * 0.03f, std::sin(globalTime * 1.1f) * 0.06f, 0.0f);
            }
            break;

        case BoneId::ShoulderL:
            bt.pos = {-0.35f, 0.21f, 0.0f};
            if (state == ChibiAnimState::Run) bt.rot = QuatFromEuler(-runWave * 0.58f * speedNorm, 0.0f, -0.22f);
            else if (state == ChibiAnimState::Block) bt.rot = QuatFromEuler(-1.12f, 0.35f, -0.10f);
            else if (state == ChibiAnimState::Parry) bt.rot = QuatFromEuler(-1.35f, 0.65f, -0.22f);
            else if (state == ChibiAnimState::GuardBreak) bt.rot = QuatFromEuler(-0.35f, 0.0f, -0.85f);
            else if (state == ChibiAnimState::SpellCast) bt.rot = QuatFromEuler(-1.35f, 0.25f, -0.42f);
            else if (state == ChibiAnimState::CampfireSeated) bt.rot = QuatFromEuler(-0.78f, 0.32f, -0.15f);
            else if (state == ChibiAnimState::HitFlinch) bt.rot = QuatFromEuler(-0.85f, 0.0f, -0.45f);
            else if (state == ChibiAnimState::DodgeRoll) bt.rot = QuatFromEuler(-1.45f, 0.0f, -0.15f);
            else bt.rot = QuatFromEuler(breath * 0.05f, 0.0f, -0.24f);
            break;

        case BoneId::ArmL:
            bt.pos = {0.0f, -0.17f, 0.0f};
            break;

        case BoneId::HandL:
            bt.pos = {-0.05f, -0.18f, 0.16f};
            bt.rot = QuatFromEuler(0.12f, 0.18f, 0.0f);
            break;

        case BoneId::ShoulderR:
            bt.pos = {0.35f, 0.21f, 0.0f};
            if (state == ChibiAnimState::Run) bt.rot = QuatFromEuler(runWave * 0.58f * speedNorm, 0.0f, 0.22f);
            else if (state == ChibiAnimState::ComboLight1) {
                const float p = SmoothStep(0.05f, 0.72f, ClampF(t / 0.34f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(LerpF(-1.55f, 0.85f, p), 0.0f, LerpF(0.95f, -0.35f, p));
            } else if (state == ChibiAnimState::ComboLight2) {
                const float p = SmoothStep(0.05f, 0.72f, ClampF(t / 0.34f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(LerpF(0.55f, -1.52f, p), 0.0f, LerpF(-0.42f, 1.08f, p));
            } else if (state == ChibiAnimState::ComboLight3) {
                const float p = SmoothStep(0.12f, 0.76f, ClampF(t / 0.42f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(LerpF(-2.25f, 0.92f, p), 0.0f, 0.22f);
            } else if (state == ChibiAnimState::ComboHeavy) {
                const float p = SmoothStep(0.18f, 0.76f, ClampF(t / 0.56f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(LerpF(-2.55f, 1.15f, p), 0.0f, 0.14f);
            } else if (state == ChibiAnimState::Parry) {
                const float p = SmoothStep(0.0f, 0.45f, ClampF(t / 0.22f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(LerpF(-0.55f, -1.68f, p), 0.0f, LerpF(0.25f, -0.62f, p));
            } else if (state == ChibiAnimState::Riposte) {
                const float p = SmoothStep(0.0f, 0.48f, ClampF(t / 0.42f, 0.0f, 1.0f));
                bt.rot = QuatFromEuler(LerpF(-1.95f, 0.28f, p), 0.0f, 0.10f);
            } else if (state == ChibiAnimState::Block) {
                bt.rot = QuatFromEuler(-0.68f, 0.0f, 0.18f);
            } else if (state == ChibiAnimState::GuardBreak) {
                bt.rot = QuatFromEuler(-0.35f, 0.0f, 0.85f);
            } else if (state == ChibiAnimState::SpellCast) {
                bt.rot = QuatFromEuler(-1.42f + std::sin(t * 14.0f) * 0.16f, 0.0f, 0.42f);
            } else if (state == ChibiAnimState::CampfireSeated) bt.rot = QuatFromEuler(-0.78f, -0.32f, 0.15f);
            else if (state == ChibiAnimState::HitFlinch) bt.rot = QuatFromEuler(-0.72f, 0.0f, 0.52f);
            else if (state == ChibiAnimState::DodgeRoll) bt.rot = QuatFromEuler(-1.45f, 0.0f, 0.15f);
            else bt.rot = QuatFromEuler(-breath * 0.05f, 0.0f, 0.24f);
            break;

        case BoneId::ArmR:
            bt.pos = {0.0f, -0.17f, 0.0f};
            break;

        case BoneId::HandR:
            bt.pos = {0.04f, -0.18f, 0.16f};
            bt.rot = QuatFromEuler(1.08f, 0.0f, 0.0f);
            break;

        case BoneId::HipL:
            bt.pos = {-0.145f, -0.10f, 0.0f};
            if (state == ChibiAnimState::Run) bt.rot = QuatFromEuler(runWave * 0.70f * speedNorm, 0.0f, 0.0f);
            else if (state == ChibiAnimState::CampfireSeated) bt.rot = QuatFromEuler(-1.38f, 0.18f, 0.0f);
            else if (state == ChibiAnimState::DodgeRoll) bt.rot = QuatFromEuler(-1.2f, 0.0f, 0.0f);
            break;

        case BoneId::FootL:
            bt.pos = {0.0f, -0.36f, 0.04f};
            break;

        case BoneId::HipR:
            bt.pos = {0.145f, -0.10f, 0.0f};
            if (state == ChibiAnimState::Run) bt.rot = QuatFromEuler(-runWave * 0.70f * speedNorm, 0.0f, 0.0f);
            else if (state == ChibiAnimState::CampfireSeated) bt.rot = QuatFromEuler(-1.38f, -0.18f, 0.0f);
            else if (state == ChibiAnimState::DodgeRoll) bt.rot = QuatFromEuler(-1.2f, 0.0f, 0.0f);
            break;

        case BoneId::FootR:
            bt.pos = {0.0f, -0.36f, 0.04f};
            break;

        case BoneId::CapeRoot:
            bt.pos = {0.0f, 0.24f, -0.22f};
            bt.rot = QuatFromEuler(capeLag + std::sin(globalTime * 4.5f) * (0.05f + 0.08f * speedNorm), 0.0f, 0.0f);
            break;

        default: break;
    }

    return bt;
}

void ChibiRigState::EvaluatePose(Vector3 worldPos, float globalTime, float bladeBaseY, float bladeTipY) {
    const float sy  = ClampF(squashSpring.value, 0.72f, 1.32f);
    const float sxz = 1.0f / std::sqrt(sy);
    const float blend = SmoothStep(0.0f, 1.0f, blendAlpha);

    // 1. Sample & quaternion-blend local bone transforms
    for (size_t i = 0; i < kBoneCount; ++i) {
        const BoneId id = static_cast<BoneId>(i);
        const BoneTransform cur = ChibiRigLibrary::SampleKeyframePose(state, stateTime, moveSpeedNorm, globalTime, capeSpring.value, id);
        if (blend < 0.999f) {
            const BoneTransform prv = ChibiRigLibrary::SampleKeyframePose(prevState, prevStateTime, moveSpeedNorm, globalTime, capeSpring.value, id);
            localPose[i].pos   = Vector3Lerp(prv.pos, cur.pos, blend);
            localPose[i].rot   = QuatSlerp(prv.rot, cur.rot, blend);
            localPose[i].scale = Vector3Lerp(prv.scale, cur.scale, blend);
        } else {
            localPose[i] = cur;
        }
    }

    // 2. Evaluate parent -> child transform tree
    auto toLocalMat = [](const BoneTransform& b) -> Matrix {
        return MatrixFromPosQuatScale(b.pos, b.rot, b.scale);
    };

    const auto B = [](BoneId id) { return static_cast<size_t>(id); };

    worldBones[B(BoneId::Root)]      = MatrixFromPosQuatScale(worldPos, facingRot, {sxz, sy, sxz});
    worldBones[B(BoneId::Pelvis)]    = MatrixMultiply(toLocalMat(localPose[B(BoneId::Pelvis)]),    worldBones[B(BoneId::Root)]);
    worldBones[B(BoneId::Torso)]     = MatrixMultiply(toLocalMat(localPose[B(BoneId::Torso)]),     worldBones[B(BoneId::Pelvis)]);
    worldBones[B(BoneId::Head)]      = MatrixMultiply(toLocalMat(localPose[B(BoneId::Head)]),      worldBones[B(BoneId::Torso)]);
    worldBones[B(BoneId::CapeRoot)]  = MatrixMultiply(toLocalMat(localPose[B(BoneId::CapeRoot)]),  worldBones[B(BoneId::Torso)]);

    worldBones[B(BoneId::ShoulderL)] = MatrixMultiply(toLocalMat(localPose[B(BoneId::ShoulderL)]), worldBones[B(BoneId::Torso)]);
    worldBones[B(BoneId::ArmL)]      = MatrixMultiply(toLocalMat(localPose[B(BoneId::ArmL)]),      worldBones[B(BoneId::ShoulderL)]);
    worldBones[B(BoneId::HandL)]     = MatrixMultiply(toLocalMat(localPose[B(BoneId::HandL)]),     worldBones[B(BoneId::ArmL)]);

    worldBones[B(BoneId::ShoulderR)] = MatrixMultiply(toLocalMat(localPose[B(BoneId::ShoulderR)]), worldBones[B(BoneId::Torso)]);
    worldBones[B(BoneId::ArmR)]      = MatrixMultiply(toLocalMat(localPose[B(BoneId::ArmR)]),      worldBones[B(BoneId::ShoulderR)]);
    worldBones[B(BoneId::HandR)]     = MatrixMultiply(toLocalMat(localPose[B(BoneId::HandR)]),     worldBones[B(BoneId::ArmR)]);

    worldBones[B(BoneId::HipL)]      = MatrixMultiply(toLocalMat(localPose[B(BoneId::HipL)]),      worldBones[B(BoneId::Pelvis)]);
    worldBones[B(BoneId::FootL)]     = MatrixMultiply(toLocalMat(localPose[B(BoneId::FootL)]),     worldBones[B(BoneId::HipL)]);
    worldBones[B(BoneId::HipR)]      = MatrixMultiply(toLocalMat(localPose[B(BoneId::HipR)]),      worldBones[B(BoneId::Pelvis)]);
    worldBones[B(BoneId::FootR)]     = MatrixMultiply(toLocalMat(localPose[B(BoneId::FootR)]),     worldBones[B(BoneId::HipR)]);

    // 3. Export canonical equipment sockets
    worldSockets[static_cast<size_t>(SocketId::HeadgearSocket)]  = MatrixMultiply(MatrixTranslate(0.0f, 0.16f, 0.0f), worldBones[B(BoneId::Head)]);
    worldSockets[static_cast<size_t>(SocketId::CapeRootSocket)]  = worldBones[B(BoneId::CapeRoot)];
    worldSockets[static_cast<size_t>(SocketId::WeaponSocket)]    = worldBones[B(BoneId::HandR)];
    worldSockets[static_cast<size_t>(SocketId::OffhandSocket)]   = worldBones[B(BoneId::HandL)];
    worldSockets[static_cast<size_t>(SocketId::MountSeatSocket)] = worldBones[B(BoneId::Pelvis)];

    // 4. Export blade base/tip world positions for Hermite RibbonTrail & hitboxes
    const Matrix& ws = worldSockets[static_cast<size_t>(SocketId::WeaponSocket)];
    weaponBaseWorld = Vector3Transform({0.0f, bladeBaseY, 0.0f}, ws);
    weaponTipWorld  = Vector3Transform({0.0f, bladeTipY,  0.0f}, ws);
    weaponSwingActive = (state == ChibiAnimState::ComboLight1 || state == ChibiAnimState::ComboLight2 ||
                         state == ChibiAnimState::ComboLight3 || state == ChibiAnimState::ComboHeavy ||
                         state == ChibiAnimState::Parry || state == ChibiAnimState::Riposte);
}

bool ChibiRigLibrary::Init() {
    if (ready_) return true;

    // 1. Sculpted 1:2 Chibi Head (Loop subdiv 3 with soft cheeks)
    headMesh_ = ProceduralMesh::BuildLoopIcosphere(
        0.48f, 3, WHITE, ProceduralMesh::kMatSkin,
        [](Vector3 d, float r) {
            const float cheek = 1.0f + 0.13f * std::exp(-std::pow((d.y + 0.22f) * 3.0f, 2.0f)) *
                                std::max(0.0f, std::fabs(d.x));
            return Vector3{d.x * r * cheek, d.y * r * 0.92f, d.z * r * 0.96f};
        }).UploadToRaylibMesh();

    // 2. Sculpted 3D Expressive Face Meshes (zero flat textures needed!)
    cheekBlushMesh_ = ProceduralMesh::BuildSuperellipsoid(0.085f, 0.048f, 0.025f, 0.8f, 0.8f, 14, 10, WHITE, ProceduralMesh::kMatSkin).UploadToRaylibMesh();
    eyeScleraMesh_  = ProceduralMesh::BuildSuperellipsoid(0.082f, 0.105f, 0.032f, 0.72f, 0.72f, 18, 12, {252, 250, 255, 255}, {0.0f, 0.25f, 0.0f}).UploadToRaylibMesh();
    eyeIrisMesh_    = ProceduralMesh::BuildSuperellipsoid(0.060f, 0.078f, 0.028f, 0.75f, 0.75f, 16, 10, WHITE, {0.10f, 0.16f, 0.0f}).UploadToRaylibMesh();
    eyePupilMesh_   = ProceduralMesh::BuildLoopIcosphere(0.030f, 1, {24, 18, 28, 255}, {0.05f, 0.14f, 0.0f}).UploadToRaylibMesh();
    eyeSparkleMesh_ = ProceduralMesh::BuildLoopIcosphere(0.020f, 1, WHITE, {0.0f, 0.08f, 0.0f}).UploadToRaylibMesh();
    browMesh_       = ProceduralMesh::BuildTaperedCapsule(0.018f, 0.022f, 0.14f, 10, 3, WHITE, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    smileMesh_      = ProceduralMesh::BuildTaperedCapsule(0.012f, 0.012f, 0.11f, 8, 2, {128, 62, 62, 255}, ProceduralMesh::kMatSkin).UploadToRaylibMesh();

    // Round spectacles for Elemental Arcanist
    {
        MeshData sp;
        const std::vector<Vector2> rim = {{0.105f, -0.014f}, {0.120f, 0.0f}, {0.105f, 0.014f}, {0.092f, 0.0f}};
        const MeshData lens = ProceduralMesh::BuildLatheCatmullRom(rim, 24, 2, {58, 44, 38, 255}, ProceduralMesh::kMatGold);
        sp.Append(lens, MatrixMultiply(MatrixRotateX(kPi * 0.5f), MatrixTranslate(-0.155f, 0.0f, 0.0f)), "lens_l");
        sp.Append(lens, MatrixMultiply(MatrixRotateX(kPi * 0.5f), MatrixTranslate( 0.155f, 0.0f, 0.0f)), "lens_r");
        sp.Append(ProceduralMesh::BuildBeveledBox(0.09f, 0.022f, 0.022f, 0.3f, {58, 44, 38, 255}, ProceduralMesh::kMatGold),
                  MatrixTranslate(0.0f, 0.01f, 0.0f), "bridge");
        spectaclesMesh_ = sp.UploadToRaylibMesh();
    }

    // 3. Hair Styles
    hairShortMesh_ = ProceduralMesh::BuildLoopIcosphere(
        0.505f, 2, WHITE, ProceduralMesh::kMatCloth,
        [](Vector3 d, float r) {
            if (d.y < -0.05f && d.z > 0.18f) return Vector3{d.x * r * 0.90f, -0.02f, d.z * r * 0.70f};
            return Vector3{d.x * r * 1.05f, d.y * r * 0.94f, d.z * r * 1.03f - 0.03f};
        }).UploadToRaylibMesh();

    {
        MeshData m = ProceduralMesh::BuildLoopIcosphere(
            0.50f, 2, WHITE, ProceduralMesh::kMatCloth,
            [](Vector3 d, float r) {
                if (d.y < -0.05f && d.z > 0.18f) return Vector3{d.x * r * 0.88f, -0.02f, d.z * r * 0.72f};
                const float spike = (d.y > 0.25f) ? (1.0f + 0.18f * std::fabs(std::sin(d.x * 7.0f + d.z * 6.0f))) : 1.0f;
                return Vector3{d.x * r * 1.06f * spike, d.y * r * 0.96f * spike, d.z * r * 1.04f - 0.03f};
            });
        hairSpikyMesh_ = m.UploadToRaylibMesh();
    }

    {
        MeshData m = ProceduralMesh::BuildLoopIcosphere(
            0.51f, 2, WHITE, ProceduralMesh::kMatCloth,
            [](Vector3 d, float r) {
                if (d.y < -0.08f && d.z > 0.16f) return Vector3{d.x * r * 0.88f, -0.02f, d.z * r * 0.68f};
                return Vector3{d.x * r * 1.08f, d.y * r * 0.96f, d.z * r * 1.05f - 0.03f};
            });
        const MeshData side = ProceduralMesh::BuildTaperedCapsule(0.11f, 0.15f, 0.42f, 14, 4, WHITE, ProceduralMesh::kMatCloth);
        m.Append(side, MatrixTranslate(-0.42f, -0.22f, -0.02f), "lock_l");
        m.Append(side, MatrixTranslate( 0.42f, -0.22f, -0.02f), "lock_r");
        hairLongBlondeMesh_ = m.UploadToRaylibMesh();
    }

    {
        MeshData m = ProceduralMesh::BuildLoopIcosphere(
            0.505f, 2, WHITE, ProceduralMesh::kMatCloth,
            [](Vector3 d, float r) {
                if (d.y < -0.06f && d.z > 0.18f) return Vector3{d.x * r * 0.89f, -0.02f, d.z * r * 0.69f};
                return Vector3{d.x * r * 1.08f, d.y * r * 0.95f, d.z * r * 1.04f - 0.03f};
            });
        const MeshData fluff = ProceduralMesh::BuildLoopIcosphere(0.16f, 1, WHITE, ProceduralMesh::kMatCloth);
        m.Append(fluff, MatrixTranslate(-0.40f, -0.14f, -0.06f), "bob_l");
        m.Append(fluff, MatrixTranslate( 0.40f, -0.14f, -0.06f), "bob_r");
        hairBobMesh_ = m.UploadToRaylibMesh();
    }

    // 4. Compact Chibi Body Parts
    torsoMesh_ = ProceduralMesh::BuildSuperellipsoid(0.32f, 0.34f, 0.25f, 0.66f, 0.72f, 26, 18, WHITE, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    robeSkirtMesh_ = ProceduralMesh::BuildLatheCatmullRom(
        {{0.30f, 0.08f}, {0.34f, -0.12f}, {0.42f, -0.34f}, {0.47f, -0.52f}, {0.32f, -0.54f}},
        32, 4, WHITE, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    armMesh_ = ProceduralMesh::BuildTaperedCapsule(0.095f, 0.115f, 0.28f, 16, 4, WHITE, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    legMesh_ = ProceduralMesh::BuildTaperedCapsule(0.098f, 0.118f, 0.28f, 16, 4, WHITE, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    bootMesh_ = ProceduralMesh::BuildSuperellipsoid(0.12f, 0.098f, 0.175f, 0.62f, 0.65f, 16, 10, WHITE, ProceduralMesh::kMatWood).UploadToRaylibMesh();
    pauldronMesh_ = ProceduralMesh::BuildLoopIcosphere(
        0.175f, 2, WHITE, ProceduralMesh::kMatGold,
        [](Vector3 d, float r) { return Vector3{d.x * r * 1.22f, d.y * r * 0.76f, d.z * r * 1.1f}; }).UploadToRaylibMesh();

    // 5. Flowing Cubic Bezier Capes, Scarf & Quiver
    {
        const Vector3 capeCtrl[4][4] = {
            {{-0.24f,  0.00f,  0.00f}, {-0.08f,  0.02f, -0.03f}, { 0.08f,  0.02f, -0.03f}, { 0.24f,  0.00f,  0.00f}},
            {{-0.30f, -0.24f, -0.08f}, {-0.10f, -0.24f, -0.13f}, { 0.10f, -0.24f, -0.13f}, { 0.30f, -0.24f, -0.08f}},
            {{-0.39f, -0.54f, -0.17f}, {-0.12f, -0.55f, -0.24f}, { 0.12f, -0.55f, -0.24f}, { 0.39f, -0.54f, -0.17f}},
            {{-0.46f, -0.84f, -0.25f}, {-0.16f, -0.87f, -0.32f}, { 0.16f, -0.87f, -0.32f}, { 0.46f, -0.84f, -0.25f}}
        };
        capeMesh_ = ProceduralMesh::BuildCubicBezierPatch(capeCtrl, 12, 10, 0.036f, WHITE, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    }
    {
        const Vector3 shortCtrl[4][4] = {
            {{-0.22f,  0.00f,  0.00f}, {-0.08f,  0.02f, -0.02f}, { 0.08f,  0.02f, -0.02f}, { 0.22f,  0.00f,  0.00f}},
            {{-0.27f, -0.18f, -0.06f}, {-0.09f, -0.18f, -0.10f}, { 0.09f, -0.18f, -0.10f}, { 0.27f, -0.18f, -0.06f}},
            {{-0.32f, -0.36f, -0.14f}, {-0.10f, -0.38f, -0.18f}, { 0.10f, -0.38f, -0.18f}, { 0.32f, -0.36f, -0.14f}},
            {{-0.34f, -0.52f, -0.20f}, {-0.11f, -0.54f, -0.24f}, { 0.11f, -0.54f, -0.24f}, { 0.34f, -0.52f, -0.20f}}
        };
        shortCapeMesh_ = ProceduralMesh::BuildCubicBezierPatch(shortCtrl, 10, 8, 0.032f, WHITE, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    }
    {
        // Dramatic flowing crimson scarf for Duelist Striker
        MeshData sc;
        const std::vector<Vector2> collar = {{0.31f, -0.04f}, {0.36f, 0.04f}, {0.32f, 0.12f}, {0.26f, 0.12f}};
        sc.Append(ProceduralMesh::BuildLatheCatmullRom(collar, 32, 3, WHITE, ProceduralMesh::kMatCloth),
                  MatrixTranslate(0.0f, 0.0f, 0.22f), "scarf_collar");
        const Vector3 tailCtrl[4][4] = {
            {{-0.12f,  0.02f,  0.00f}, {-0.04f,  0.02f, -0.02f}, { 0.04f,  0.02f, -0.02f}, { 0.12f,  0.02f,  0.00f}},
            {{-0.08f, -0.12f, -0.22f}, { 0.00f, -0.12f, -0.25f}, { 0.08f, -0.12f, -0.25f}, { 0.16f, -0.12f, -0.22f}},
            {{ 0.02f, -0.18f, -0.48f}, { 0.10f, -0.16f, -0.52f}, { 0.18f, -0.16f, -0.52f}, { 0.26f, -0.18f, -0.48f}},
            {{ 0.08f, -0.28f, -0.72f}, { 0.16f, -0.24f, -0.78f}, { 0.24f, -0.24f, -0.78f}, { 0.32f, -0.28f, -0.72f}}
        };
        sc.Append(ProceduralMesh::BuildCubicBezierPatch(tailCtrl, 10, 6, 0.030f, WHITE, ProceduralMesh::kMatCloth),
                  MatrixIdentity(), "scarf_tail");
        crimsonScarfMesh_ = sc.UploadToRaylibMesh();
    }
    {
        // Back arrow quiver w/ fletched arrows for Forest Ranger
        MeshData q;
        q.Append(ProceduralMesh::BuildTaperedCapsule(0.095f, 0.12f, 0.56f, 16, 4, {124, 82, 46, 255}, ProceduralMesh::kMatWood),
                 MatrixFromTRS({0.14f, -0.04f, -0.04f}, {0.0f, 0.0f, -0.38f}, {1, 1, 1}), "quiver_body");
        for (int i = 0; i < 3; ++i) {
            q.Append(ProceduralMesh::BuildTaperedCapsule(0.014f, 0.014f, 0.32f, 8, 2, {226, 214, 186, 255}, ProceduralMesh::kMatWood),
                     MatrixFromTRS({0.22f + i * 0.04f, 0.28f, -0.05f + i * 0.03f}, {0.0f, 0.0f, -0.38f}, {1, 1, 1}), "arrow");
        }
        arrowQuiverMesh_ = q.UploadToRaylibMesh();
    }

    // 6. All 6 Class Headgears (32-40 seg Catmull-Rom Lathes!)
    {
        MeshData h = ProceduralMesh::BuildLatheCatmullRom(
            {{0.46f, -0.06f}, {0.53f, 0.08f}, {0.51f, 0.26f}, {0.36f, 0.45f}, {0.06f, 0.56f}},
            40, 4, {222, 230, 242, 255}, ProceduralMesh::kMatSteel);
        // Visor brow guard
        h.Append(ProceduralMesh::BuildBeveledBox(0.56f, 0.12f, 0.18f, 0.28f, {196, 206, 224, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.16f, 0.43f), "visor");
        // Sweeping tall azure plume
        h.Append(ProceduralMesh::BuildSuperellipsoid(0.09f, 0.28f, 0.34f, 0.62f, 0.72f, 18, 12, {48, 108, 216, 255}, ProceduralMesh::kMatCloth),
                 MatrixFromTRS({0.0f, 0.66f, -0.08f}, {0.35f, 0.0f, 0.0f}, {1, 1, 1}), "plume");
        silverHelmMesh_ = h.UploadToRaylibMesh();
    }

    emeraldHoodMesh_ = ProceduralMesh::BuildLatheCatmullRom(
        {{0.55f, -0.10f}, {0.59f, 0.14f}, {0.52f, 0.38f}, {0.32f, 0.56f}, {0.05f, 0.68f}},
        36, 4, {68, 146, 68, 255}, ProceduralMesh::kMatCloth).UploadToRaylibMesh();

    {
        // Oversized starry indigo wizard hat w/ gold band & drooping tip
        MeshData h = ProceduralMesh::BuildLatheCatmullRom(
            {{0.92f, 0.00f}, {0.58f, 0.08f}, {0.44f, 0.28f}, {0.32f, 0.64f}, {0.16f, 0.98f}, {0.03f, 1.24f}},
            40, 5, {78, 70, 152, 255}, ProceduralMesh::kMatCloth);
        h.Append(ProceduralMesh::BuildLatheCatmullRom(
            {{0.49f, 0.10f}, {0.52f, 0.15f}, {0.48f, 0.22f}}, 36, 2, {245, 202, 82, 255}, ProceduralMesh::kMatGold),
                 MatrixIdentity(), "hat_band");
        h.Append(ProceduralMesh::BuildLoopIcosphere(0.08f, 1, {255, 224, 96, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 0.18f, 0.50f), "hat_star");
        wizardHatMesh_ = h.UploadToRaylibMesh();
    }

    {
        // Sun Cleric golden sun-ray halo circlet
        MeshData h = ProceduralMesh::BuildLatheCatmullRom(
            {{0.49f, -0.03f}, {0.53f, 0.03f}, {0.49f, 0.09f}}, 36, 2, {248, 204, 82, 255}, ProceduralMesh::kMatGold);
        const MeshData haloRing = ProceduralMesh::BuildLatheCatmullRom(
            {{0.44f, -0.025f}, {0.50f, 0.0f}, {0.44f, 0.025f}}, 36, 2, {252, 212, 88, 255}, ProceduralMesh::kMatGold);
        h.Append(haloRing, MatrixMultiply(MatrixRotateX(kPi * 0.5f), MatrixTranslate(0.0f, 0.24f, -0.22f)), "halo_ring");
        const MeshData ray = ProceduralMesh::BuildTaperedCapsule(0.032f, 0.008f, 0.22f, 8, 2, {255, 224, 96, 255}, ProceduralMesh::kMatGold);
        for (int i = 0; i < 7; ++i) {
            const float a = -1.35f + static_cast<float>(i) * 0.45f;
            h.Append(ray, MatrixFromTRS({std::sin(a) * 0.58f, 0.24f + std::cos(a) * 0.58f, -0.22f}, {0.0f, 0.0f, -a}, {1, 1, 1}), "sun_ray");
        }
        haloCircletMesh_ = h.UploadToRaylibMesh();
    }

    {
        // Skald Bard teal feathered beret w/ cream plume
        MeshData h = ProceduralMesh::BuildLatheCatmullRom(
            {{0.48f, -0.04f}, {0.68f, 0.12f}, {0.64f, 0.28f}, {0.36f, 0.36f}, {0.04f, 0.38f}},
            36, 4, {56, 154, 150, 255}, ProceduralMesh::kMatCloth);
        h.Append(ProceduralMesh::BuildSuperellipsoid(0.08f, 0.28f, 0.16f, 0.6f, 0.7f, 14, 10, {248, 240, 218, 255}, ProceduralMesh::kMatCloth),
                 MatrixFromTRS({0.46f, 0.38f, -0.04f}, {0.2f, 0.0f, -0.45f}, {1, 1, 1}), "beret_feather");
        tealBeretMesh_ = h.UploadToRaylibMesh();
    }

    // 7. All 6 Class Weapons & Offhands
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildLatheCatmullRom({{0.055f, -0.18f}, {0.075f, -0.14f}, {0.036f, -0.06f}, {0.042f, 0.16f}},
                                                      32, 3, {96, 62, 40, 255}, ProceduralMesh::kMatWood), MatrixIdentity(), "hilt");
        m.Append(ProceduralMesh::BuildBeveledBox(0.36f, 0.06f, 0.09f, 0.28f, {245, 202, 86, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 0.18f, 0.0f), "guard");
        m.Append(ProceduralMesh::BuildSwordBlade(1.08f, 0.082f, 0.030f, {226, 236, 250, 255}, WHITE, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.21f, 0.0f), "blade");
        broadswordMesh_ = m.UploadToRaylibMesh();
    }

    {
        MeshData m = ProceduralMesh::BuildSuperellipsoid(0.32f, 0.42f, 0.07f, 0.45f, 0.64f, 24, 16, {48, 102, 198, 255}, ProceduralMesh::kMatSteel);
        m.Append(ProceduralMesh::BuildSuperellipsoid(0.34f, 0.44f, 0.04f, 0.45f, 0.64f, 24, 12, {218, 228, 244, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.0f, -0.02f), "shield_rim");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.11f, 2, {245, 204, 88, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 0.04f, 0.06f), "shield_boss");
        crestShieldMesh_ = m.UploadToRaylibMesh();
    }

    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.032f, 0.032f, 0.22f, 12, 2, {82, 52, 36, 255}, ProceduralMesh::kMatWood), MatrixIdentity(), "hilt");
        m.Append(ProceduralMesh::BuildBeveledBox(0.24f, 0.045f, 0.065f, 0.30f, {236, 192, 78, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 0.13f, 0.0f), "guard");
        m.Append(ProceduralMesh::BuildSwordBlade(0.86f, 0.068f, 0.024f, {220, 232, 248, 255}, WHITE, ProceduralMesh::kMatSteel),
                 MatrixFromTRS({0.04f, 0.15f, 0.0f}, {0.0f, 0.0f, -0.14f}, {1, 1, 1}), "curved_blade");
        curvedBladeMesh_ = m.UploadToRaylibMesh();
    }

    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.028f, 0.028f, 0.20f, 10, 2, {96, 66, 42, 255}, ProceduralMesh::kMatWood), MatrixIdentity(), "hilt");
        m.Append(ProceduralMesh::BuildSwordBlade(0.58f, 0.055f, 0.020f, {206, 218, 232, 255}, WHITE, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.12f, 0.0f), "blade");
        huntingKnifeMesh_ = m.UploadToRaylibMesh();
    }

    {
        // Graceful wooden recurve bow
        MeshData m;
        const std::vector<Vector2> limb = {{0.038f, 0.0f}, {0.030f, 0.26f}, {0.024f, 0.52f}, {0.016f, 0.72f}};
        const MeshData halfBow = ProceduralMesh::BuildLatheCatmullRom(limb, 16, 3, {158, 104, 58, 255}, ProceduralMesh::kMatWood);
        m.Append(halfBow, MatrixFromTRS({0.0f, 0.0f, 0.0f}, {-0.26f, 0.0f, 0.0f}, {1, 1, 1}), "bow_top");
        m.Append(halfBow, MatrixFromTRS({0.0f, 0.0f, 0.0f}, {kPi + 0.26f, 0.0f, 0.0f}, {1, 1, 1}), "bow_bot");
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.008f, 0.008f, 1.32f, 8, 2, {236, 232, 220, 255}, ProceduralMesh::kMatCloth),
                 MatrixTranslate(0.0f, 0.0f, -0.19f), "bowstring");
        recurveBowMesh_ = m.UploadToRaylibMesh();
    }

    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.036f, 0.048f, 1.52f, 16, 5, {118, 76, 46, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.54f, 0.0f), "staff_shaft");
        m.Append(ProceduralMesh::BuildLatheCatmullRom({{0.05f, 0.0f}, {0.16f, 0.14f}, {0.12f, 0.26f}, {0.20f, 0.36f}, {0.04f, 0.44f}},
                                                      24, 3, {236, 194, 78, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 1.24f, 0.0f), "staff_claw");
        crystalStaffMesh_ = m.UploadToRaylibMesh();
    }
    crystalGemMesh_ = ProceduralMesh::BuildSuperellipsoid(0.14f, 0.24f, 0.14f, 0.36f, 0.42f, 16, 10, {96, 232, 255, 255}, ProceduralMesh::kMatGlass).UploadToRaylibMesh();

    {
        // Golden winged mace for Sun Cleric
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.034f, 0.042f, 1.05f, 14, 4, {238, 194, 82, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 0.42f, 0.0f), "mace_shaft");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.15f, 2, {252, 214, 92, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 1.02f, 0.0f), "mace_head");
        const MeshData wing = ProceduralMesh::BuildSuperellipsoid(0.24f, 0.12f, 0.035f, 0.55f, 0.68f, 14, 10, {255, 224, 102, 255}, ProceduralMesh::kMatGold);
        m.Append(wing, MatrixFromTRS({-0.24f, 1.06f, 0.0f}, {0.0f, 0.0f, 0.45f}, {1, 1, 1}), "wing_l");
        m.Append(wing, MatrixFromTRS({ 0.24f, 1.06f, 0.0f}, {0.0f, 0.0f, -0.45f}, {1, 1, 1}), "wing_r");
        wingedMaceMesh_ = m.UploadToRaylibMesh();
    }
    radiantOrbMesh_ = ProceduralMesh::BuildLoopIcosphere(0.16f, 2, {255, 228, 112, 255}, ProceduralMesh::kMatGlass).UploadToRaylibMesh();

    {
        // Ornate wooden lute-wand for Skald Bard
        MeshData m;
        m.Append(ProceduralMesh::BuildSuperellipsoid(0.24f, 0.30f, 0.12f, 0.68f, 0.72f, 24, 16, {188, 126, 66, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.18f, 0.0f), "lute_body");
        m.Append(ProceduralMesh::BuildLatheCatmullRom({{0.08f, -0.02f}, {0.095f, 0.02f}, {0.08f, 0.04f}},
                                                      24, 2, {245, 206, 98, 255}, ProceduralMesh::kMatGold),
                 MatrixMultiply(MatrixRotateX(kPi * 0.5f), MatrixTranslate(0.0f, 0.22f, 0.12f)), "lute_rose");
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.035f, 0.030f, 0.58f, 12, 3, {126, 78, 42, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.68f, 0.0f), "lute_neck");
        luteWandMesh_ = m.UploadToRaylibMesh();
    }

    {
        MeshData m;
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.075f, 1, {245, 204, 88, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 0.10f, 0.0f), "rapier_cup");
        m.Append(ProceduralMesh::BuildSwordBlade(0.95f, 0.035f, 0.018f, {226, 236, 250, 255}, WHITE, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.12f, 0.0f), "rapier_blade");
        sideRapierMesh_ = m.UploadToRaylibMesh();
    }

    // 8. Additional Phase 3 Catalog Weapons: Greatsword, Polearm Halberd, Runed War-Hammer
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildLatheCatmullRom({{0.062f, -0.24f}, {0.088f, -0.18f}, {0.042f, -0.06f}, {0.048f, 0.20f}},
                                                      32, 3, {88, 52, 36, 255}, ProceduralMesh::kMatWood), MatrixIdentity(), "gs_hilt");
        m.Append(ProceduralMesh::BuildBeveledBox(0.52f, 0.085f, 0.12f, 0.26f, {242, 198, 82, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 0.22f, 0.0f), "gs_guard");
        m.Append(ProceduralMesh::BuildSwordBlade(1.48f, 0.145f, 0.042f, {224, 232, 246, 255}, WHITE, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.26f, 0.0f), "gs_blade");
        greatswordMesh_ = m.UploadToRaylibMesh();
    }
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.038f, 0.042f, 1.92f, 14, 5, {104, 70, 44, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.78f, 0.0f), "haft");
        m.Append(ProceduralMesh::BuildSwordBlade(0.46f, 0.055f, 0.022f, {224, 236, 250, 255}, WHITE, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 1.62f, 0.0f), "spear_tip");
        m.Append(ProceduralMesh::BuildBeveledBox(0.36f, 0.34f, 0.045f, 0.32f, {214, 226, 242, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.18f, 1.48f, 0.0f), "axe_blade");
        m.Append(ProceduralMesh::BuildSwordBlade(0.24f, 0.05f, 0.02f, {204, 214, 232, 255}, WHITE, ProceduralMesh::kMatSteel),
                 MatrixFromTRS({-0.06f, 1.48f, 0.0f}, {0.0f, 0.0f, kPi * 0.5f}, {1, 1, 1}), "fluke");
        const Vector3 tassel[4][4] = {
            {{-0.05f, 1.24f, 0.0f}, {0.0f, 1.24f, 0.03f}, {0.05f, 1.24f, 0.03f}, {0.09f, 1.24f, 0.0f}},
            {{-0.04f, 1.06f, 0.08f}, {0.02f, 1.06f, 0.11f}, {0.08f, 1.06f, 0.11f}, {0.14f, 1.06f, 0.08f}},
            {{ 0.02f, 0.90f, 0.16f}, {0.08f, 0.90f, 0.19f}, {0.14f, 0.90f, 0.19f}, {0.20f, 0.90f, 0.16f}},
            {{ 0.06f, 0.78f, 0.22f}, {0.12f, 0.78f, 0.24f}, {0.18f, 0.78f, 0.24f}, {0.24f, 0.78f, 0.22f}}
        };
        m.Append(ProceduralMesh::BuildCubicBezierPatch(tassel, 6, 6, 0.024f, {48, 108, 216, 255}, ProceduralMesh::kMatCloth),
                 MatrixIdentity(), "tassel");
        halberdMesh_ = m.UploadToRaylibMesh();
    }
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.045f, 0.052f, 1.38f, 14, 4, {104, 68, 42, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.54f, 0.0f), "wh_haft");
        m.Append(ProceduralMesh::BuildBeveledBox(0.58f, 0.36f, 0.34f, 0.22f, {168, 174, 188, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 1.24f, 0.0f), "wh_head");
        m.Append(ProceduralMesh::BuildBeveledBox(0.62f, 0.10f, 0.38f, 0.28f, {236, 188, 72, 255}, ProceduralMesh::kMatGold),
                 MatrixTranslate(0.0f, 1.24f, 0.0f), "wh_band");
        warHammerMesh_ = m.UploadToRaylibMesh();
        hammerRuneMesh_ = ProceduralMesh::BuildLoopIcosphere(0.085f, 1, {255, 196, 68, 255}, ProceduralMesh::kMatGlass).UploadToRaylibMesh();
    }

    // 9. Ashfang Training Raider gear (dark iron horned helm, spiked mace, wolf shield)
    {
        MeshData h = ProceduralMesh::BuildLatheCatmullRom(
            {{0.47f, -0.06f}, {0.54f, 0.10f}, {0.50f, 0.28f}, {0.32f, 0.46f}, {0.06f, 0.56f}},
            32, 4, {76, 68, 76, 255}, ProceduralMesh::kMatSteel);
        const MeshData horn = ProceduralMesh::BuildTaperedCapsule(0.075f, 0.014f, 0.36f, 10, 4, {46, 38, 42, 255}, ProceduralMesh::kMatStone);
        h.Append(horn, MatrixFromTRS({-0.38f, 0.38f, 0.04f}, {0.25f, 0.0f, 0.72f}, {1, 1, 1}), "horn_l");
        h.Append(horn, MatrixFromTRS({ 0.38f, 0.38f, 0.04f}, {0.25f, 0.0f, -0.72f}, {1, 1, 1}), "horn_r");
        raiderHelmMesh_ = h.UploadToRaylibMesh();
    }
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.04f, 0.046f, 1.05f, 12, 3, {78, 56, 44, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.42f, 0.0f), "rm_haft");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.20f, 2, {92, 86, 94, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 1.04f, 0.0f), "rm_ball");
        const MeshData spike = ProceduralMesh::BuildTaperedCapsule(0.045f, 0.008f, 0.18f, 8, 2, {188, 178, 186, 255}, ProceduralMesh::kMatSteel);
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * kTwoPi / 6.0f;
            m.Append(spike, MatrixFromTRS({std::cos(a) * 0.22f, 1.04f, std::sin(a) * 0.22f}, {0.0f, -a, kPi * 0.5f}, {1, 1, 1}), "spike");
        }
        raiderMaceMesh_ = m.UploadToRaylibMesh();
    }
    raiderShieldMesh_ = ProceduralMesh::BuildSuperellipsoid(0.36f, 0.48f, 0.08f, 0.42f, 0.62f, 20, 14, {84, 76, 82, 255}, ProceduralMesh::kMatSteel).UploadToRaylibMesh();

    // 10. Phase 4: All 6 Ashfang Legion enemy tier meshes
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.036f, 0.048f, 0.72f, 10, 2, {96, 62, 42, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.36f, 0.0f), "torch_stick");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.14f, 2, {255, 168, 42, 255}, {0.0f, 0.3f, 1.55f}),
                 MatrixTranslate(0.0f, 0.80f, 0.0f), "torch_flame");
        torchMesh_ = m.UploadToRaylibMesh();
    }
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildBeveledBox(0.10f, 0.12f, 0.72f, 0.03f, {92, 62, 44, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.25f, 0.22f), "xb_stock");
        m.Append(ProceduralMesh::BuildBeveledBox(0.82f, 0.07f, 0.10f, 0.02f, {74, 68, 76, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.27f, 0.50f), "xb_limbs");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.09f, 1, {255, 128, 32, 255}, {0.0f, 0.2f, 1.5f}),
                 MatrixTranslate(0.0f, 0.30f, 0.58f), "xb_bolt");
        crossbowMesh_ = m.UploadToRaylibMesh();
    }
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.036f, 0.044f, 1.52f, 10, 3, {54, 42, 48, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.62f, 0.0f), "bs_shaft");
        m.Append(ProceduralMesh::BuildLatheCatmullRom({{0.08f, 0.0f}, {0.20f, 0.14f}, {0.18f, 0.32f}, {0.06f, 0.36f}},
                                                      12, 2, {58, 42, 52, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 1.38f, 0.0f), "bs_cage");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.15f, 2, {255, 62, 168, 255}, {0.0f, 0.2f, 1.65f}),
                 MatrixTranslate(0.0f, 1.56f, 0.0f), "bs_flame");
        brazierStaffMesh_ = m.UploadToRaylibMesh();
    }
    {
        // Armored tusked chibi war-boar body (for Tier 5 Dread-Boar Outrider)
        MeshData m;
        const Color hide{74, 52, 44, 255};
        const Color tusk{236, 224, 198, 255};
        m.Append(ProceduralMesh::BuildSuperellipsoid(0.56f, 0.44f, 0.86f, 0.72f, 0.78f, 18, 12, hide, ProceduralMesh::kMatCloth),
                 MatrixTranslate(0.0f, 0.56f, 0.0f), "boar_torso");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.36f, 2, hide, ProceduralMesh::kMatCloth),
                 MatrixTranslate(0.0f, 0.64f, 0.76f), "boar_head");
        m.Append(ProceduralMesh::BuildSuperellipsoid(0.16f, 0.12f, 0.14f, 0.7f, 0.7f, 10, 8, {188, 122, 118, 255}, ProceduralMesh::kMatSkin),
                 MatrixTranslate(0.0f, 0.56f, 1.08f), "boar_snout");
        const MeshData tk = ProceduralMesh::BuildTaperedCapsule(0.06f, 0.012f, 0.36f, 8, 2, tusk, ProceduralMesh::kMatStone);
        m.Append(tk, MatrixFromTRS({-0.20f, 0.54f, 0.96f}, {-0.55f, 0.0f, 0.35f}, {1, 1, 1}), "tusk_l");
        m.Append(tk, MatrixFromTRS({ 0.20f, 0.54f, 0.96f}, {-0.55f, 0.0f, -0.35f}, {1, 1, 1}), "tusk_r");
        for (float lx : {-0.32f, 0.32f}) {
            for (float lz : {-0.46f, 0.46f}) {
                m.Append(ProceduralMesh::BuildTaperedCapsule(0.12f, 0.10f, 0.46f, 8, 2, {48, 36, 32, 255}, ProceduralMesh::kMatStone),
                         MatrixTranslate(lx, 0.0f, lz), "boar_leg");
            }
        }
        warBoarBodyMesh_ = m.UploadToRaylibMesh();

        MeshData a;
        a.Append(ProceduralMesh::BuildBeveledBox(0.84f, 0.42f, 0.92f, 0.14f, {82, 76, 86, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.76f, 0.12f), "boar_saddle");
        a.Append(ProceduralMesh::BuildSuperellipsoid(0.42f, 0.28f, 0.34f, 0.65f, 0.65f, 14, 8, {92, 86, 98, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.80f, 0.76f), "boar_chanfron");
        warBoarArmorMesh_ = a.UploadToRaylibMesh();
    }
    {
        // Warlord Malakor horned obsidian helm
        MeshData h = ProceduralMesh::BuildLatheCatmullRom(
            {{0.48f, -0.06f}, {0.58f, 0.10f}, {0.54f, 0.32f}, {0.36f, 0.50f}, {0.06f, 0.60f}},
            28, 4, {42, 36, 46, 255}, ProceduralMesh::kMatSteel);
        const MeshData horn = ProceduralMesh::BuildTaperedCapsule(0.11f, 0.018f, 0.68f, 10, 4, {255, 108, 28, 255}, {0.6f, 0.3f, 0.65f});
        h.Append(horn, MatrixFromTRS({-0.44f, 0.38f, 0.02f}, {0.25f, 0.0f, 0.62f}, {1, 1, 1}), "mhorn_l");
        h.Append(horn, MatrixFromTRS({ 0.44f, 0.38f, 0.02f}, {0.25f, 0.0f, -0.62f}, {1, 1, 1}), "mhorn_r");
        malakorHelmMesh_ = h.UploadToRaylibMesh();
    }
    {
        // Warlord Malakor molten cleaver greatsword
        MeshData m;
        m.Append(ProceduralMesh::BuildLatheCatmullRom({{0.07f, -0.26f}, {0.10f, -0.18f}, {0.05f, -0.04f}, {0.06f, 0.24f}},
                                                      18, 2, {58, 42, 38, 255}, ProceduralMesh::kMatSteel), MatrixIdentity(), "mc_hilt");
        m.Append(ProceduralMesh::BuildBeveledBox(0.62f, 0.12f, 0.16f, 0.22f, {255, 118, 28, 255}, {0.6f, 0.3f, 1.35f}),
                 MatrixTranslate(0.0f, 0.26f, 0.0f), "mc_guard");
        m.Append(ProceduralMesh::BuildSwordBlade(1.65f, 0.22f, 0.06f, {52, 42, 46, 255}, {255, 128, 28, 255}, {0.6f, 0.25f, 0.95f}),
                 MatrixTranslate(0.0f, 0.32f, 0.0f), "mc_blade");
        moltenCleaverMesh_ = m.UploadToRaylibMesh();
    }

    // 11. Phase 5: 6 Chibi Quest-Giving NPC meshes & overhead quest beacons
    npcBeardMesh_ = ProceduralMesh::BuildSuperellipsoid(0.30f, 0.28f, 0.16f, 0.72f, 0.76f, 14, 10, WHITE, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.042f, 0.036f, 1.56f, 10, 4, {118, 78, 46, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.72f, 0.0f), "ls_shaft");
        m.Append(ProceduralMesh::BuildBeveledBox(0.24f, 0.05f, 0.05f, 0.01f, {118, 78, 46, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.12f, 1.48f, 0.0f), "ls_hook");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.12f, 1, {255, 214, 96, 255}, {0.0f, 0.2f, 1.5f}),
                 MatrixTranslate(0.22f, 1.32f, 0.0f), "ls_lantern");
        npcLanternStaffMesh_ = m.UploadToRaylibMesh();
    }
    npcScrollMesh_ = ProceduralMesh::BuildTaperedCapsule(0.065f, 0.065f, 0.48f, 10, 2, {236, 214, 168, 255}, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildBeveledBox(0.42f, 0.08f, 0.12f, 0.03f, {92, 66, 46, 255}, ProceduralMesh::kMatCloth),
                 MatrixTranslate(0.0f, 0.0f, 0.0f), "gg_band");
        const MeshData lens = ProceduralMesh::BuildLoopIcosphere(0.085f, 1, {178, 224, 245, 255}, ProceduralMesh::kMatGold);
        m.Append(lens, MatrixTranslate(-0.12f, 0.0f, 0.08f), "gg_l");
        m.Append(lens, MatrixTranslate( 0.12f, 0.0f, 0.08f), "gg_r");
        npcGogglesMesh_ = m.UploadToRaylibMesh();
    }
    {
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.036f, 0.038f, 0.68f, 8, 2, {104, 68, 42, 255}, ProceduralMesh::kMatWood),
                 MatrixTranslate(0.0f, 0.32f, 0.0f), "fh_haft");
        m.Append(ProceduralMesh::BuildBeveledBox(0.32f, 0.18f, 0.18f, 0.04f, {88, 86, 94, 255}, ProceduralMesh::kMatSteel),
                 MatrixTranslate(0.0f, 0.68f, 0.0f), "fh_head");
        npcForgeHammerMesh_ = m.UploadToRaylibMesh();
    }
    npcHorseshoeMesh_ = ProceduralMesh::BuildLatheCatmullRom({{0.10f, 0.0f}, {0.14f, 0.08f}, {0.10f, 0.14f}},
                                                             12, 2, {255, 138, 32, 255}, {0.4f, 0.2f, 1.55f}).UploadToRaylibMesh();
    npcSpyglassMesh_ = ProceduralMesh::BuildTaperedCapsule(0.045f, 0.068f, 0.44f, 10, 2, {226, 184, 78, 255}, ProceduralMesh::kMatGold).UploadToRaylibMesh();
    {
        MeshData m;
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 6.0f);
            const Color fc = (i % 2 == 0) ? Color{255, 246, 224, 255} : Color{188, 152, 232, 255};
            m.Append(ProceduralMesh::BuildLoopIcosphere(0.08f, 1, fc, ProceduralMesh::kMatCloth),
                     MatrixTranslate(std::cos(a) * 0.42f, 0.18f, std::sin(a) * 0.42f), "flower");
        }
        npcFlowerCrownMesh_ = m.UploadToRaylibMesh();
    }
    npcHerbBasketMesh_ = ProceduralMesh::BuildSuperellipsoid(0.22f, 0.18f, 0.20f, 0.7f, 0.7f, 12, 8, {168, 128, 72, 255}, ProceduralMesh::kMatWood).UploadToRaylibMesh();
    npcGreenFlaskMesh_ = ProceduralMesh::BuildLoopIcosphere(0.14f, 2, {82, 248, 118, 255}, {0.15f, 0.15f, 1.45f}).UploadToRaylibMesh();
    npcLedgerBookMesh_ = ProceduralMesh::BuildBeveledBox(0.32f, 0.42f, 0.10f, 0.04f, {118, 56, 46, 255}, ProceduralMesh::kMatWood).UploadToRaylibMesh();
    npcCoinPouchMesh_  = ProceduralMesh::BuildLoopIcosphere(0.14f, 1, {218, 178, 86, 255}, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    npcSaddleMesh_     = ProceduralMesh::BuildSuperellipsoid(0.22f, 0.20f, 0.30f, 0.65f, 0.65f, 10, 8, {146, 86, 46, 255}, ProceduralMesh::kMatCloth).UploadToRaylibMesh();
    npcWhistleMesh_    = ProceduralMesh::BuildTaperedCapsule(0.028f, 0.036f, 0.22f, 8, 2, {236, 196, 82, 255}, ProceduralMesh::kMatGold).UploadToRaylibMesh();
    {
        // Overhead 3D ! exclamation beacon
        MeshData m;
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.06f, 0.11f, 0.46f, 10, 2, WHITE, {0.2f, 0.2f, 1.6f}),
                 MatrixTranslate(0.0f, 0.22f, 0.0f), "ex_bar");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.085f, 1, WHITE, {0.2f, 0.2f, 1.6f}),
                 MatrixTranslate(0.0f, 0.04f, 0.0f), "ex_dot");
        beaconExclaimMesh_ = m.UploadToRaylibMesh();
    }
    {
        // Overhead 3D ? turn-in beacon
        MeshData m;
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.16f, 1, WHITE, {0.2f, 0.2f, 1.6f}),
                 MatrixTranslate(0.0f, 0.48f, 0.0f), "q_top");
        m.Append(ProceduralMesh::BuildTaperedCapsule(0.055f, 0.075f, 0.22f, 8, 2, WHITE, {0.2f, 0.2f, 1.6f}),
                 MatrixTranslate(0.0f, 0.22f, 0.0f), "q_stem");
        m.Append(ProceduralMesh::BuildLoopIcosphere(0.085f, 1, WHITE, {0.2f, 0.2f, 1.6f}),
                 MatrixTranslate(0.0f, 0.04f, 0.0f), "q_dot");
        beaconQuestionMesh_ = m.UploadToRaylibMesh();
    }

    ready_ = true;
    return true;
}

void ChibiRigLibrary::Shutdown() {
    if (!ready_) return;
    Mesh* all[] = {
        &headMesh_, &cheekBlushMesh_, &eyeScleraMesh_, &eyeIrisMesh_, &eyePupilMesh_, &eyeSparkleMesh_,
        &browMesh_, &smileMesh_, &spectaclesMesh_,
        &hairShortMesh_, &hairSpikyMesh_, &hairLongBlondeMesh_, &hairBobMesh_,
        &torsoMesh_, &robeSkirtMesh_, &armMesh_, &legMesh_, &bootMesh_, &pauldronMesh_,
        &capeMesh_, &shortCapeMesh_, &crimsonScarfMesh_, &arrowQuiverMesh_,
        &silverHelmMesh_, &emeraldHoodMesh_, &wizardHatMesh_, &haloCircletMesh_, &tealBeretMesh_,
        &broadswordMesh_, &crestShieldMesh_, &curvedBladeMesh_, &huntingKnifeMesh_,
        &recurveBowMesh_, &crystalStaffMesh_, &crystalGemMesh_, &wingedMaceMesh_,
        &radiantOrbMesh_, &luteWandMesh_, &sideRapierMesh_,
        &greatswordMesh_, &halberdMesh_, &warHammerMesh_, &hammerRuneMesh_,
        &raiderHelmMesh_, &raiderMaceMesh_, &raiderShieldMesh_,
        &torchMesh_, &crossbowMesh_, &brazierStaffMesh_,
        &warBoarBodyMesh_, &warBoarArmorMesh_, &malakorHelmMesh_, &moltenCleaverMesh_,
        &npcBeardMesh_, &npcLanternStaffMesh_, &npcScrollMesh_, &npcGogglesMesh_,
        &npcForgeHammerMesh_, &npcHorseshoeMesh_, &npcSpyglassMesh_, &npcFlowerCrownMesh_,
        &npcHerbBasketMesh_, &npcGreenFlaskMesh_, &npcLedgerBookMesh_, &npcCoinPouchMesh_,
        &npcSaddleMesh_, &npcWhistleMesh_, &beaconExclaimMesh_, &beaconQuestionMesh_
    };
    for (Mesh* m : all) {
        if (m->vertexCount > 0 || m->vaoId > 0) UnloadMesh(*m);
        *m = {};
    }
    ready_ = false;
}

void ChibiRigLibrary::DrawCharacter(RenderPass pass,
                                    ShaderPipeline& pipeline,
                                    const PlayerClassDef& cls,
                                    const ChibiRigState& rig,
                                    float globalTime,
                                    WeaponId equippedWeapon) const {
    if (!ready_) return;
    const auto B = [](BoneId id) { return static_cast<size_t>(id); };
    const auto S = [](SocketId id) { return static_cast<size_t>(id); };

    const ChibiClassStyle& st = cls.style;
    const bool flash = (rig.hitFlashTimer > 0.0f) && (pass == RenderPass::Cel);
    MaterialSpec flashMat{0.05f, 0.35f, 0.72f};

    auto draw = [&](const Mesh& m, const Matrix& tr, Color tint, const MaterialSpec* matOv = nullptr) {
        Color finalTint = flash ? LerpColor(tint, rig.hitFlashColor, 0.65f) : tint;
        pipeline.DrawMeshPart(pass, m, tr, finalTint, flash ? &flashMat : matOv);
    };

    const MaterialSpec torsoMat{st.torsoMetallic, st.torsoRoughness, 0.0f};
    const MaterialSpec goldTrimMat{0.85f, 0.28f, 0.0f};
    const MaterialSpec glowMat{0.12f, 0.12f, 0.85f};

    // Torso & optional robe skirt
    draw(torsoMesh_, rig.worldBones[B(BoneId::Torso)], st.torsoColor, &torsoMat);
    if (st.hasRobeSkirt) {
        draw(robeSkirtMesh_, rig.worldBones[B(BoneId::Pelvis)], st.torsoColor);
    }

    // Pauldrons (metallic gold/steel trim)
    draw(pauldronMesh_, rig.worldBones[B(BoneId::ShoulderL)], st.trimColor, &goldTrimMat);
    draw(pauldronMesh_, rig.worldBones[B(BoneId::ShoulderR)], st.trimColor, &goldTrimMat);

    // Arms
    draw(armMesh_, rig.worldBones[B(BoneId::ArmL)], st.torsoColor, &torsoMat);
    draw(armMesh_, rig.worldBones[B(BoneId::ArmR)], st.torsoColor, &torsoMat);

    // Legs & Boots
    draw(legMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.18f, 0.0f), rig.worldBones[B(BoneId::HipL)]), st.tunicColor);
    draw(legMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.18f, 0.0f), rig.worldBones[B(BoneId::HipR)]), st.tunicColor);
    draw(bootMesh_, rig.worldBones[B(BoneId::FootL)], st.bootColor);
    draw(bootMesh_, rig.worldBones[B(BoneId::FootR)], st.bootColor);

    // Head (1:2 chibi scale) + 3D Sculpted Expressive Eyes, Brows & Smile
    const Matrix& headM = rig.worldBones[B(BoneId::Head)];
    draw(headMesh_, headM, st.skinColor);

    if (pass != RenderPass::Shadow) {
        for (int side = -1; side <= 1; side += 2) {
            const float sx = static_cast<float>(side);
            // Soft rosy cheeks
            draw(cheekBlushMesh_, MatrixMultiply(MatrixTranslate(sx * 0.25f, -0.10f, 0.39f), headM), {255, 162, 162, 255});
            // 3D sclera, iris, pupil, sparkle
            draw(eyeScleraMesh_,  MatrixMultiply(MatrixTranslate(sx * 0.155f, 0.00f, 0.438f), headM), WHITE);
            draw(eyeIrisMesh_,    MatrixMultiply(MatrixTranslate(sx * 0.155f, -0.005f, 0.456f), headM), st.irisColor);
            draw(eyePupilMesh_,   MatrixMultiply(MatrixTranslate(sx * 0.155f, -0.005f, 0.472f), headM), {24, 18, 28, 255});
            draw(eyeSparkleMesh_, MatrixMultiply(MatrixTranslate(sx * 0.130f, 0.042f, 0.486f), headM), WHITE);

            // Articulated 3D eyebrows (furrow sharply on HitFlinch or determined heroes!)
            float browTilt = st.determinedBrows ? (sx * 0.22f) : (sx * 0.06f);
            if (rig.state == ChibiAnimState::HitFlinch) browTilt = sx * 0.38f;
            draw(browMesh_, MatrixMultiply(MatrixFromTRS({sx * 0.16f, 0.145f, 0.445f}, {0.0f, 0.0f, kPi * 0.5f + browTilt}, {1, 1, 1}), headM),
                 ScaleColor(st.hairColor, 0.72f));
        }
        draw(smileMesh_, MatrixMultiply(MatrixFromTRS({0.0f, -0.165f, 0.445f}, {0.0f, 0.0f, kPi * 0.5f}, {1, 1, 1}), headM),
             {132, 68, 68, 255});

        if (st.hasSpectacles) {
            draw(spectaclesMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.005f, 0.472f), headM), WHITE);
        }
    }

    // Hair style
    if (st.headgear != HeadgearKind::SilverVisoredHelm) {
        switch (st.hair) {
            case HairStyleKind::ShortTidy:     draw(hairShortMesh_, headM, st.hairColor); break;
            case HairStyleKind::SpikyChestnut: draw(hairSpikyMesh_, headM, st.hairColor); break;
            case HairStyleKind::LongBlonde:    draw(hairLongBlondeMesh_, headM, st.hairColor); break;
            case HairStyleKind::SoftBob:       draw(hairBobMesh_, headM, st.hairColor); break;
        }
    }

    // Headgear socket
    const Matrix& headSock = rig.worldSockets[S(SocketId::HeadgearSocket)];
    switch (st.headgear) {
        case HeadgearKind::SilverVisoredHelm:  draw(silverHelmMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.05f, 0.0f), headSock), WHITE); break;
        case HeadgearKind::EmeraldHood:        draw(emeraldHoodMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.08f, -0.04f), headSock), WHITE); break;
        case HeadgearKind::StarryWizardHat:    draw(wizardHatMesh_, MatrixMultiply(MatrixFromTRS({0.0f, 0.10f, -0.02f}, {-0.14f, 0.0f, 0.08f}, {1, 1, 1}), headSock), WHITE); break;
        case HeadgearKind::GoldenHaloCirclet:  draw(haloCircletMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.04f, 0.02f), headSock), WHITE, &goldTrimMat); break;
        case HeadgearKind::TealFeatheredBeret: draw(tealBeretMesh_, MatrixMultiply(MatrixFromTRS({0.0f, 0.12f, -0.02f}, {-0.08f, 0.0f, 0.14f}, {1, 1, 1}), headSock), WHITE); break;
        default: break;
    }

    // Cape / Back gear socket
    const Matrix& capeSock = rig.worldSockets[S(SocketId::CapeRootSocket)];
    switch (st.backGear) {
        case BackGearKind::AzureCape:       draw(capeMesh_, capeSock, st.capeColor); break;
        case BackGearKind::StarryCloak:     draw(capeMesh_, capeSock, st.capeColor); break;
        case BackGearKind::WhiteGoldMantle: draw(capeMesh_, capeSock, st.capeColor); break;
        case BackGearKind::ShortBardCape:   draw(shortCapeMesh_, capeSock, st.capeColor); break;
        case BackGearKind::CrimsonScarf:    draw(crimsonScarfMesh_, capeSock, st.capeColor); break;
        case BackGearKind::ArrowQuiver:     draw(arrowQuiverMesh_, capeSock, WHITE); break;
        default: break;
    }

    // Main Hand & Offhand driven by active equipped WeaponId (hot-swappable in K menu!)
    const Matrix& weapSock = rig.worldSockets[S(SocketId::WeaponSocket)];
    const Matrix& offSock  = rig.worldSockets[S(SocketId::OffhandSocket)];
    switch (equippedWeapon) {
        case WeaponId::BroadswordAndShield:
            draw(broadswordMesh_, weapSock, WHITE);
            draw(crestShieldMesh_, offSock, WHITE);
            break;
        case WeaponId::Greatsword:
            draw(greatswordMesh_, weapSock, WHITE);
            break;
        case WeaponId::TwinCurvedSabers:
            draw(curvedBladeMesh_, weapSock, WHITE);
            draw(curvedBladeMesh_, MatrixMultiply(MatrixRotateX(1.18f), offSock), WHITE);
            break;
        case WeaponId::RecurveBow:
            draw(huntingKnifeMesh_, weapSock, WHITE);
            draw(recurveBowMesh_, MatrixMultiply(MatrixRotateZ(0.22f), offSock), WHITE);
            break;
        case WeaponId::WingedMaceAndOrb: {
            draw(wingedMaceMesh_, weapSock, WHITE);
            const float hover = std::sin(globalTime * 3.4f) * 0.09f;
            draw(radiantOrbMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.22f + hover, 0.14f), offSock),
                 {255, 228, 112, 255}, &glowMat);
            break;
        }
        case WeaponId::PolearmHalberd:
            draw(halberdMesh_, weapSock, WHITE);
            break;
        case WeaponId::CrystalStaff:
            draw(crystalStaffMesh_, weapSock, WHITE);
            draw(crystalGemMesh_, MatrixMultiply(MatrixFromTRS({0.0f, 1.56f, 0.0f}, {0.0f, globalTime * 1.4f, 0.0f}, {1, 1, 1}), weapSock),
                 {96, 232, 255, 255}, &glowMat);
            break;
        case WeaponId::LuteWandAndRapier:
            draw(luteWandMesh_, MatrixMultiply(MatrixRotateX(-0.55f), weapSock), WHITE);
            draw(sideRapierMesh_, MatrixMultiply(MatrixRotateX(1.22f), offSock), WHITE);
            break;
        case WeaponId::RunedWarHammer:
            draw(warHammerMesh_, weapSock, WHITE);
            draw(hammerRuneMesh_, MatrixMultiply(MatrixTranslate(0.0f, 1.24f, 0.18f), weapSock), {255, 198, 62, 255}, &glowMat);
            draw(hammerRuneMesh_, MatrixMultiply(MatrixTranslate(0.0f, 1.24f, -0.18f), weapSock), {255, 198, 62, 255}, &glowMat);
            break;
        default: break;
    }
}

void ChibiRigLibrary::DrawAshfangRaider(RenderPass pass,
                                        ShaderPipeline& pipeline,
                                        const ChibiRigState& rig,
                                        bool isRanged,
                                        int telegraphKind,
                                        float globalTime) const {
    if (!ready_) return;
    const auto B = [](BoneId id) { return static_cast<size_t>(id); };
    const auto S = [](SocketId id) { return static_cast<size_t>(id); };

    const bool flash = (rig.hitFlashTimer > 0.0f) && (pass == RenderPass::Cel);
    MaterialSpec ironMat{0.62f, 0.34f, 0.0f};
    MaterialSpec glowAmber{0.2f, 0.2f, 0.95f};
    MaterialSpec glowCrimson{0.2f, 0.2f, 1.15f};
    MaterialSpec flashMat{0.05f, 0.3f, 0.8f};

    auto draw = [&](const Mesh& m, const Matrix& tr, Color tint, const MaterialSpec* mp = nullptr) {
        Color c = flash ? LerpColor(tint, rig.hitFlashColor, 0.65f) : tint;
        pipeline.DrawMeshPart(pass, m, tr, c, flash ? &flashMat : mp);
    };

    const Color plate = isRanged ? Color{92, 62, 56, 255} : Color{84, 78, 86, 255};
    draw(torsoMesh_, rig.worldBones[B(BoneId::Torso)], plate, &ironMat);
    draw(pauldronMesh_, rig.worldBones[B(BoneId::ShoulderL)], {108, 92, 98, 255}, &ironMat);
    draw(pauldronMesh_, rig.worldBones[B(BoneId::ShoulderR)], {108, 92, 98, 255}, &ironMat);
    draw(armMesh_, rig.worldBones[B(BoneId::ArmL)], plate, &ironMat);
    draw(armMesh_, rig.worldBones[B(BoneId::ArmR)], plate, &ironMat);
    draw(legMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.18f, 0.0f), rig.worldBones[B(BoneId::HipL)]), {58, 52, 58, 255});
    draw(legMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.18f, 0.0f), rig.worldBones[B(BoneId::HipR)]), {58, 52, 58, 255});
    draw(bootMesh_, rig.worldBones[B(BoneId::FootL)], {44, 36, 38, 255});
    draw(bootMesh_, rig.worldBones[B(BoneId::FootR)], {44, 36, 38, 255});

    const Matrix& headM = rig.worldBones[B(BoneId::Head)];
    draw(headMesh_, headM, isRanged ? Color{246, 214, 186, 255} : Color{56, 48, 54, 255});
    if (isRanged) {
        draw(emeraldHoodMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.08f, -0.04f), headM), {96, 78, 64, 255});
    } else {
        draw(raiderHelmMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.11f, 0.0f), headM), WHITE);
    }

    if (pass != RenderPass::Shadow) {
        const Color eyeCol = (telegraphKind == 2) ? Color{255, 58, 42, 255} : Color{255, 168, 46, 255};
        draw(eyeIrisMesh_, MatrixMultiply(MatrixTranslate(-0.15f, 0.01f, 0.46f), headM), eyeCol, &glowAmber);
        draw(eyeIrisMesh_, MatrixMultiply(MatrixTranslate( 0.15f, 0.01f, 0.46f), headM), eyeCol, &glowAmber);
    }

    const MaterialSpec* weapMat = (telegraphKind == 1) ? &glowAmber : ((telegraphKind == 2) ? &glowCrimson : &ironMat);
    const Color weapTint = (telegraphKind == 1) ? Color{255, 214, 78, 255}
                         : ((telegraphKind == 2) ? Color{255, 68, 48, 255} : WHITE);
    (void)globalTime;

    const Matrix& ws = rig.worldSockets[S(SocketId::WeaponSocket)];
    const Matrix& os = rig.worldSockets[S(SocketId::OffhandSocket)];
    if (isRanged) {
        draw(huntingKnifeMesh_, ws, weapTint, weapMat);
        draw(recurveBowMesh_, MatrixMultiply(MatrixRotateZ(0.22f), os), weapTint, weapMat);
    } else {
        draw(raiderMaceMesh_, ws, weapTint, weapMat);
        draw(raiderShieldMesh_, os, WHITE, &ironMat);
    }
}

void ChibiRigLibrary::DrawAshfangEnemy(RenderPass pass,
                                       ShaderPipeline& pipeline,
                                       const ChibiRigState& rig,
                                       int tierIndex,
                                       int telegraphKind,
                                       bool enraged,
                                       int bossPhase,
                                       float scale,
                                       float globalTime) const {
    if (!ready_) return;
    const auto B = [](BoneId id) { return static_cast<size_t>(id); };
    const auto S = [](SocketId id) { return static_cast<size_t>(id); };

    const bool flash = (rig.hitFlashTimer > 0.0f) && (pass == RenderPass::Cel);
    MaterialSpec ironMat{0.62f, 0.34f, 0.0f};
    MaterialSpec glowAmber{0.2f, 0.2f, 0.95f};
    MaterialSpec glowCrimson{0.2f, 0.2f, 1.25f};
    MaterialSpec glowMagenta{0.1f, 0.2f, 1.35f};
    MaterialSpec flashMat{0.05f, 0.3f, 0.85f};
    MaterialSpec lavaPlate{0.55f, 0.32f, (bossPhase >= 2) ? 0.55f : 0.16f};

    const Matrix rootM = rig.worldBones[B(BoneId::Root)];
    const Matrix scaleM = MatrixScale(scale, scale, scale);
    // For Dread-Boar Outrider (tier 4), elevate the rider onto the boar saddle
    const Matrix riderLift = (tierIndex == 4) ? MatrixTranslate(0.0f, 0.62f, -0.08f) : MatrixIdentity();

    auto xform = [&](const Matrix& boneM) -> Matrix {
        if (std::fabs(scale - 1.0f) < 0.01f && tierIndex != 4) return boneM;
        const Matrix rel = MatrixMultiply(boneM, MatrixInvert(rootM));
        return MatrixMultiply(MatrixMultiply(MatrixMultiply(rel, riderLift), scaleM), rootM);
    };

    auto draw = [&](const Mesh& m, const Matrix& tr, Color tint, const MaterialSpec* mp = nullptr) {
        Color c = flash ? LerpColor(tint, rig.hitFlashColor, 0.65f) : tint;
        if (enraged && pass == RenderPass::Cel && !flash) {
            c = LerpColor(c, {255, 112, 86, 255}, 0.28f);
        }
        pipeline.DrawMeshPart(pass, m, xform(tr), c, flash ? &flashMat : mp);
    };

    // Tier 4: Armored tusked chibi war-boar mount beneath the Outrider!
    if (tierIndex == 4) {
        const float trot = std::sin(globalTime * 10.0f) * 0.06f * rig.moveSpeedNorm;
        const Matrix boarM = MatrixMultiply(MatrixTranslate(0.0f, trot, 0.0f), MatrixMultiply(scaleM, rootM));
        pipeline.DrawMeshPart(pass, warBoarBodyMesh_, boarM, WHITE);
        pipeline.DrawMeshPart(pass, warBoarArmorMesh_, boarM, WHITE, &ironMat);
    }

    // Archetype palette
    Color bodyCol{84, 78, 86, 255};
    Color hoodCol{96, 88, 62, 255};
    Color skinCol{246, 214, 186, 255};
    const MaterialSpec* bodyMat = &ironMat;

    switch (tierIndex) {
        case 0: bodyCol = {96, 78, 56, 255};  hoodCol = {82, 84, 58, 255};   bodyMat = &ProceduralMesh::kMatCloth; break; // Raider Scout (artwork match)
        case 1: bodyCol = {78, 58, 46, 255};  hoodCol = {54, 50, 50, 255};   bodyMat = &ProceduralMesh::kMatCloth; break; // Cinderbow Marksman
        case 2: bodyCol = {84, 76, 74, 255};  hoodCol = {72, 66, 66, 255};   break; // Ironhide Shield-Brute
        case 3: bodyCol = {96, 38, 48, 255};  hoodCol = {84, 34, 46, 255};   bodyMat = &ProceduralMesh::kMatCloth; break; // Hex-Pyre Cultist
        case 4: bodyCol = {104, 80, 62, 255}; hoodCol = {86, 78, 76, 255};   break; // Dread-Boar Outrider
        case 5: bodyCol = (bossPhase >= 2) ? Color{96, 40, 32, 255} : Color{54, 46, 48, 255};
                hoodCol = {46, 38, 42, 255}; skinCol = {54, 44, 48, 255}; bodyMat = &lavaPlate; break; // Warlord Malakor
        default: break;
    }

    draw(torsoMesh_, rig.worldBones[B(BoneId::Torso)], bodyCol, bodyMat);
    if (tierIndex == 3 || tierIndex == 5) {
        draw(robeSkirtMesh_, rig.worldBones[B(BoneId::Pelvis)], bodyCol, bodyMat);
    }
    draw(pauldronMesh_, rig.worldBones[B(BoneId::ShoulderL)], (tierIndex == 5) ? Color{255, 118, 36, 255} : Color{108, 96, 102, 255}, bodyMat);
    draw(pauldronMesh_, rig.worldBones[B(BoneId::ShoulderR)], (tierIndex == 5) ? Color{255, 118, 36, 255} : Color{108, 96, 102, 255}, bodyMat);
    draw(armMesh_, rig.worldBones[B(BoneId::ArmL)], bodyCol, bodyMat);
    draw(armMesh_, rig.worldBones[B(BoneId::ArmR)], bodyCol, bodyMat);
    draw(legMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.18f, 0.0f), rig.worldBones[B(BoneId::HipL)]), {54, 46, 52, 255});
    draw(legMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.18f, 0.0f), rig.worldBones[B(BoneId::HipR)]), {54, 46, 52, 255});
    draw(bootMesh_, rig.worldBones[B(BoneId::FootL)], {40, 32, 36, 255});
    draw(bootMesh_, rig.worldBones[B(BoneId::FootR)], {40, 32, 36, 255});

    // Head & distinct headgear per tier
    const Matrix& headM = rig.worldBones[B(BoneId::Head)];
    draw(headMesh_, headM, skinCol);
    if (tierIndex == 0 || tierIndex == 1 || tierIndex == 3) {
        draw(emeraldHoodMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.08f, -0.04f), headM), hoodCol);
        if (tierIndex == 1) {
            draw(arrowQuiverMesh_, rig.worldSockets[S(SocketId::CapeRootSocket)], WHITE);
        }
    } else if (tierIndex == 5) {
        draw(malakorHelmMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.11f, 0.0f), headM), WHITE, &lavaPlate);
        draw(capeMesh_, rig.worldSockets[S(SocketId::CapeRootSocket)], {142, 32, 34, 255});
    } else {
        draw(raiderHelmMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.11f, 0.0f), headM), WHITE, &ironMat);
    }

    // Glowing eyes
    if (pass != RenderPass::Shadow) {
        const Color eyeCol = (telegraphKind == 2 || tierIndex == 5) ? Color{255, 92, 28, 255}
                           : ((tierIndex == 3) ? Color{255, 198, 52, 255} : Color{255, 168, 46, 255});
        draw(eyeIrisMesh_, MatrixMultiply(MatrixTranslate(-0.15f, 0.01f, 0.46f), headM), eyeCol, &glowAmber);
        draw(eyeIrisMesh_, MatrixMultiply(MatrixTranslate( 0.15f, 0.01f, 0.46f), headM), eyeCol, &glowAmber);
    }

    const MaterialSpec* weapMat = (telegraphKind == 1) ? &glowAmber
                                : ((telegraphKind == 2) ? &glowCrimson : bodyMat);
    const Color weapTint = (telegraphKind == 1) ? Color{255, 214, 78, 255}
                         : ((telegraphKind == 2) ? Color{255, 68, 48, 255} : WHITE);
    const Matrix& ws = rig.worldSockets[S(SocketId::WeaponSocket)];
    const Matrix& os = rig.worldSockets[S(SocketId::OffhandSocket)];

    switch (tierIndex) {
        case 0: // Raider Scout: Dagger + Torch
            draw(huntingKnifeMesh_, ws, weapTint, weapMat);
            draw(torchMesh_, os, WHITE, &glowAmber);
            break;
        case 1: // Cinderbow Marksman: Ember Crossbow
            draw(crossbowMesh_, ws, weapTint, weapMat);
            break;
        case 2: // Ironhide Shield-Brute: Morningstar Mace + Wolf Tower Shield
            draw(raiderMaceMesh_, ws, weapTint, weapMat);
            draw(raiderShieldMesh_, MatrixMultiply(MatrixScale(1.18f, 1.32f, 1.15f), os), WHITE, &ironMat);
            break;
        case 3: // Hex-Pyre Cultist: Brazier Staff
            draw(brazierStaffMesh_, ws, weapTint, &glowMagenta);
            break;
        case 4: // Dread-Boar Outrider: Spear
            draw(halberdMesh_, ws, weapTint, weapMat);
            break;
        case 5: // Warlord Malakor: Molten Cleaver Greatsword
            draw(moltenCleaverMesh_, ws, weapTint, &lavaPlate);
            break;
        default: break;
    }
}

void ChibiRigLibrary::DrawNpc(RenderPass pass,
                              ShaderPipeline& pipeline,
                              const ChibiRigState& rig,
                              int archetypeIdx,
                              int beaconKind,
                              float globalTime) const {
    if (!ready_) return;
    const auto B = [](BoneId id) { return static_cast<size_t>(id); };
    const auto S = [](SocketId id) { return static_cast<size_t>(id); };

    auto draw = [&](const Mesh& m, const Matrix& tr, Color tint, const MaterialSpec* mp = nullptr) {
        pipeline.DrawMeshPart(pass, m, tr, tint, mp);
    };

    Color tunicCol{108, 138, 92, 255};
    Color hairCol{92, 62, 42, 255};
    Color skinCol{246, 214, 186, 255};
    Color irisCol{68, 118, 72, 255};
    switch (archetypeIdx) {
        case 0: tunicCol = {104, 128, 86, 255}; hairCol = {228, 224, 218, 255}; irisCol = {84, 98, 114, 255}; break; // Elder (artwork match)
        case 1: tunicCol = {118, 78, 48, 255};  hairCol = {92, 58, 36, 255};    irisCol = {108, 72, 44, 255}; break; // Blacksmith
        case 2: tunicCol = {104, 124, 68, 255}; hairCol = {104, 68, 42, 255};   irisCol = {84, 112, 54, 255}; break; // Wayfinder
        case 3: tunicCol = {84, 134, 74, 255};  hairCol = {164, 118, 78, 255};  irisCol = {68, 174, 82, 255}; break; // Herbalist
        case 4: tunicCol = {144, 46, 52, 255};  hairCol = {78, 48, 36, 255};    irisCol = {92, 62, 42, 255};  break; // Guildmaster
        case 5: tunicCol = {108, 84, 64, 255};  hairCol = {52, 40, 36, 255};    irisCol = {92, 118, 148, 255}; break; // Dragon-Keeper
        default: break;
    }

    draw(torsoMesh_, rig.worldBones[B(BoneId::Torso)], tunicCol, &ProceduralMesh::kMatCloth);
    if (archetypeIdx == 0 || archetypeIdx == 3) {
        draw(robeSkirtMesh_, rig.worldBones[B(BoneId::Pelvis)], tunicCol, &ProceduralMesh::kMatCloth);
    }
    draw(armMesh_, rig.worldBones[B(BoneId::ArmL)], tunicCol, &ProceduralMesh::kMatCloth);
    draw(armMesh_, rig.worldBones[B(BoneId::ArmR)], tunicCol, &ProceduralMesh::kMatCloth);
    draw(legMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.18f, 0.0f), rig.worldBones[B(BoneId::HipL)]), {78, 62, 52, 255});
    draw(legMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.18f, 0.0f), rig.worldBones[B(BoneId::HipR)]), {78, 62, 52, 255});
    draw(bootMesh_, rig.worldBones[B(BoneId::FootL)], {68, 48, 36, 255});
    draw(bootMesh_, rig.worldBones[B(BoneId::FootR)], {68, 48, 36, 255});

    const Matrix& headM = rig.worldBones[B(BoneId::Head)];
    draw(headMesh_, headM, skinCol);
    if (pass != RenderPass::Shadow) {
        for (int side = -1; side <= 1; side += 2) {
            const float sx = static_cast<float>(side);
            draw(cheekBlushMesh_, MatrixMultiply(MatrixTranslate(sx * 0.25f, -0.10f, 0.39f), headM), {245, 162, 168, 255});
            draw(eyeScleraMesh_,  MatrixMultiply(MatrixTranslate(sx * 0.155f, 0.00f, 0.438f), headM), WHITE);
            draw(eyeIrisMesh_,    MatrixMultiply(MatrixTranslate(sx * 0.155f, -0.005f, 0.456f), headM), irisCol);
            draw(eyePupilMesh_,   MatrixMultiply(MatrixTranslate(sx * 0.155f, -0.005f, 0.472f), headM), {24, 18, 28, 255});
            draw(eyeSparkleMesh_, MatrixMultiply(MatrixTranslate(sx * 0.130f, 0.042f, 0.486f), headM), WHITE);
            draw(browMesh_,       MatrixMultiply(MatrixFromTRS({sx * 0.16f, 0.145f, 0.445f}, {0.0f, 0.0f, kPi * 0.5f + sx * 0.06f}, {1, 1, 1}), headM),
                 ScaleColor(hairCol, 0.72f));
        }
        draw(smileMesh_, MatrixMultiply(MatrixFromTRS({0.0f, -0.165f, 0.445f}, {0.0f, 0.0f, kPi * 0.5f}, {1, 1, 1}), headM),
             {132, 68, 68, 255});
    }

    const Matrix& ws = rig.worldSockets[S(SocketId::WeaponSocket)];
    const Matrix& os = rig.worldSockets[S(SocketId::OffhandSocket)];
    const MaterialSpec glowMat{0.1f, 0.2f, 1.55f};

    switch (archetypeIdx) {
        case 0: // Village Elder
            draw(emeraldHoodMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.08f, -0.04f), headM), {118, 134, 96, 255});
            draw(npcBeardMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.26f, 0.36f), headM), {236, 234, 230, 255});
            draw(npcLanternStaffMesh_, ws, WHITE);
            draw(npcScrollMesh_, os, WHITE);
            break;
        case 1: // Stout Blacksmith
            draw(hairSpikyMesh_, headM, hairCol);
            draw(npcGogglesMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.24f, 0.36f), headM), WHITE, &ProceduralMesh::kMatGold);
            draw(npcBeardMesh_, MatrixMultiply(MatrixTranslate(0.0f, -0.22f, 0.36f), headM), hairCol);
            draw(npcForgeHammerMesh_, ws, WHITE);
            draw(npcHorseshoeMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.26f, 0.14f), os), {255, 138, 32, 255}, &glowMat);
            break;
        case 2: // Wayfinder Scout
            draw(tealBeretMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.22f, -0.04f), headM), {86, 126, 68, 255});
            draw(npcSpyglassMesh_, MatrixMultiply(MatrixRotateX(kPi * 0.45f), ws), WHITE, &ProceduralMesh::kMatGold);
            draw(npcScrollMesh_, os, WHITE);
            break;
        case 3: // Meadow Herbalist
            draw(hairLongBlondeMesh_, headM, hairCol);
            draw(npcFlowerCrownMesh_, headM, WHITE);
            draw(npcHerbBasketMesh_, os, WHITE);
            draw(npcGreenFlaskMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.24f, 0.12f), ws), {82, 248, 118, 255}, &glowMat);
            break;
        case 4: // Town Guildmaster
            draw(tealBeretMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.24f, -0.04f), headM), {124, 38, 52, 255});
            draw(capeMesh_, rig.worldSockets[S(SocketId::CapeRootSocket)], {142, 34, 48, 255});
            draw(npcLedgerBookMesh_, ws, WHITE);
            draw(npcCoinPouchMesh_, os, WHITE);
            break;
        case 5: // Sky-Crag Dragon-Keeper
            draw(hairSpikyMesh_, headM, hairCol);
            draw(npcGogglesMesh_, MatrixMultiply(MatrixTranslate(0.0f, 0.24f, 0.36f), headM), WHITE, &ProceduralMesh::kMatGold);
            draw(pauldronMesh_, rig.worldBones[B(BoneId::ShoulderL)], {108, 96, 88, 255}, &ProceduralMesh::kMatSteel);
            draw(npcWhistleMesh_, ws, WHITE, &ProceduralMesh::kMatGold);
            draw(npcSaddleMesh_, os, WHITE);
            break;
        default: break;
    }

    // Bobbing 3D Overhead Quest Beacon (! Gold Story, ! Silver Side, ? Turn-In)
    if (beaconKind > 0 && pass == RenderPass::Cel) {
        const float bob = std::sin(globalTime * 4.2f) * 0.14f;
        const Matrix bM = MatrixMultiply(
            MatrixFromPosYawScale({0.0f, 2.38f + bob, 0.0f}, globalTime * 1.4f, {1.15f, 1.15f, 1.15f}),
            rig.worldBones[B(BoneId::Root)]);
        const Color bCol = (beaconKind == 1) ? Color{255, 214, 62, 255}
                         : ((beaconKind == 2) ? Color{218, 226, 240, 255} : Color{255, 236, 108, 255});
        pipeline.DrawMeshPart(RenderPass::Cel, (beaconKind == 3) ? beaconQuestionMesh_ : beaconExclaimMesh_,
                              bM, bCol, &glowMat);
    }
}

} // namespace ec
