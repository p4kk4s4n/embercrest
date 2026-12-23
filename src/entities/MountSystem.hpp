#pragma once

#include <array>
#include <cstdint>
#include <string>
#include "raylib.h"
#include "combat/SkillTree.hpp"
#include "coop/PartySession.hpp"
#include "core/MathUtils.hpp"
#include "render/RibbonTrail.hpp"
#include "render/ShaderPipeline.hpp"
#include "world/WorldGen.hpp"

namespace ec {

enum class ActiveMount : uint8_t {
    None = 0,
    Horse,
    SkyDrake
};

struct ChainPylon {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float hp = 80.0f;
    float maxHp = 80.0f;
    bool shattered = false;
};

// Chibi Warhorse traversal, Beast-Stockade chain-breaking Sky-Drake taming & 3D aerial flight.
class MountSystem {
public:
    void Init(Vector3 stockadePitPos);
    void InitGpuResources();
    void Shutdown();

    bool ToggleHorse(Vector3 playerPos, float playerYaw);
    bool ToggleSkyDrake(Vector3 playerPos, float playerYaw);
    void Dismount();

    bool DamageChainPylons(Vector3 attackPos, float radius, float dmg, std::string& outToast);
    bool TryTameFreedDrake(Vector3 playerPos, std::string& outToast);

    void Update(PartyMemberSlot& leader,
                const PlayerInputFrame& input,
                bool ascendHeld,
                bool descendHeld,
                const SkillBonuses& sb,
                const WorldGen& world,
                float globalTime,
                float dt,
                bool& outStepHoof,
                bool& outWingFlap);

    void Render(RenderPass pass, ShaderPipeline& pipeline, Shader ribbonShader, float globalTime) const;

    ActiveMount CurrentMount() const { return activeMount_; }
    bool IsMounted() const           { return activeMount_ != ActiveMount::None; }
    bool IsAirborne() const          { return airborne_; }
    float FlightFovOffset() const    { return (activeMount_ == ActiveMount::SkyDrake && airborne_) ? 14.0f : 0.0f; }
    float MountAltitude() const      { return pos_.y; }
    Vector3 MountPos() const         { return pos_; }
    Vector3 DrakeStockadePos() const { return stockadePos_; }
    float RiderSeatOffsetY() const   { return (activeMount_ == ActiveMount::Horse) ? 1.05f : ((activeMount_ == ActiveMount::SkyDrake) ? 1.18f : 0.0f); }

    bool HorseUnlocked() const       { return horseUnlocked_; }
    bool DrakeFreed() const          { return drakeFreed_; }
    bool DrakeUnlocked() const       { return drakeUnlocked_; }
    void SetHorseUnlocked(bool v)    { horseUnlocked_ = v; }
    void SetDrakeFreed(bool v)       { drakeFreed_ = v; }
    void SetDrakeUnlocked(bool v)    { drakeUnlocked_ = v; }
    int PylonsRemaining() const;
    const std::array<ChainPylon, 3>& ChainPylons() const { return pylons_; }
    float DrakefireCooldown() const  { return drakefireCd_; }
    void SetDrakefireCooldown(float c) { drakefireCd_ = c; }
    float Pitch() const              { return pitch_; }
    float BankRoll() const           { return bankRoll_; }
    float Speed() const              { return speed_; }
    float GaitPhase() const          { return gaitPhase_; }

private:
    ActiveMount activeMount_ = ActiveMount::None;
    bool horseUnlocked_ = false;
    bool drakeFreed_ = false;
    bool drakeUnlocked_ = false;
    bool airborne_ = false;

    Vector3 pos_{0.0f, 0.0f, 0.0f};
    Vector3 stockadePos_{1380.0f, 20.0f, -1380.0f};
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float bankRoll_ = 0.0f;
    float speed_ = 0.0f;
    float gaitPhase_ = 0.0f;
    float wingFlapAngle_ = 0.0f;
    float hoofAccum_ = 0.0f;
    float flapAccum_ = 0.0f;
    float drakefireCd_ = 0.0f;

    std::array<ChainPylon, 3> pylons_{};
    RibbonTrail wingTrailL_{16};
    RibbonTrail wingTrailR_{16};

    bool gpuReady_ = false;
    Mesh horseBodyMesh_{};
    Mesh horseLegMesh_{};
    Mesh horseSaddleMesh_{};
    Mesh drakeBodyMesh_{};
    Mesh drakeWingMesh_{};
    Mesh drakeSaddleMesh_{};
    Mesh chainPylonMesh_{};
    Mesh chainLinkMesh_{};
};

} // namespace ec
