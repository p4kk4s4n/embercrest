#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>

namespace ec {

// Canonical ActionBits matching ARCHITECTURE.md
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

// Frozen 20-byte packed deterministic PlayerInputFrame (ARCHITECTURE.md)
#pragma pack(push, 1)
struct PlayerInputFrame {
    uint32_t tick          = 0;
    uint8_t  slotIndex     = 0;
    uint8_t  classId       = 0; // HeroClassId [0..5]
    int16_t  moveX         = 0; // Quantized [-32767..32767] -> [-1..1]
    int16_t  moveZ         = 0;
    int16_t  aimYawDeg10   = 0; // Yaw in 0.1-degree increments
    int16_t  aimPitchDeg10 = 0; // Pitch in 0.1-degree increments
    uint16_t actionBits    = 0;
    uint32_t stateChecksum = 0;

    static int16_t QuantizeAxis(float v);
    static float DequantizeAxis(int16_t q);
    static int16_t QuantizeAngleDeg10(float rad);
    static float DequantizeAngleDeg10(int16_t q);

    void Serialize(uint8_t out[20]) const;
    static PlayerInputFrame Deserialize(const uint8_t in[20]);
};
#pragma pack(pop)

static_assert(sizeof(PlayerInputFrame) == 20, "PlayerInputFrame must be exactly 20 bytes.");

enum class PartySlotMode : uint8_t {
    Open = 0,
    LocalPlayer,
    AICompanion,
    RemotePeer
};

struct PartyVec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct PartyMemberSlot {
    uint8_t slotIndex   = 0;
    PartySlotMode mode  = PartySlotMode::Open;
    uint8_t classId     = 0;
    bool connected      = false;

    PartyVec3 pos{};
    float velY          = 0.0f;
    bool grounded       = true;
    float yaw           = 0.0f;
    float moveSpeedNorm = 0.0f;

    float hp            = 180.0f;
    float maxHp         = 180.0f;
    float stamina       = 120.0f;
    float maxStamina    = 120.0f;
    float mana          = 80.0f;
    float maxMana       = 80.0f;
    int level           = 1;

    float dodgeTimer    = 0.0f;
    float dodgeDirX     = 0.0f;
    float dodgeDirZ     = 1.0f;
    float flinchTimer   = 0.0f;

    PlayerInputFrame latestInput{};
};

// Non-blocking localhost/LAN UDP socket stub (no raylib.h included in PartySession.cpp!)
class CoopNetStub {
public:
    CoopNetStub();
    ~CoopNetStub();

    CoopNetStub(const CoopNetStub&) = delete;
    CoopNetStub& operator=(const CoopNetStub&) = delete;

    bool BindHost(uint16_t port = 27045);
    bool ConnectPeer(const std::string& ip, uint16_t port = 27045);
    bool SendFrame(const PlayerInputFrame& frame);
    bool PollFrame(PlayerInputFrame& outFrame);
    void Close();

    bool IsOpen() const { return isOpen_; }
    bool IsHost() const { return isHost_; }
    uint16_t Port() const { return port_; }
    const std::string& EndpointLabel() const { return endpointLabel_; }

private:
    struct Impl;
    Impl* impl_ = nullptr;
    bool isOpen_ = false;
    bool isHost_ = false;
    uint16_t port_ = 27045;
    std::string endpointLabel_;
};

// 4-slot D&D Co-Op Party session routing all character control through PlayerInputFrame
class PartySession {
public:
    PartySession() = default;

    // Slot 0 = LocalPlayer, Slots 1..3 = Open (assigned complementary D&D roles)
    void InitSolo(uint8_t localClassId, float spawnX, float spawnY, float spawnZ, float yaw);

    // Toggles Slots 1..3 between AICompanion and Open (preserving RemotePeer slots)
    bool ToggleAICompanions();
    void SetAICompanionsEnabled(bool enabled);
    bool HasAICompanions() const;

    // Host/Join helpers wrapping CoopNetStub
    bool HostLan(uint16_t port = 27045);
    bool JoinLan(const std::string& ip, uint16_t port = 27045);
    void StopLan();

    // Deterministic fixed-timestep update consuming serialized PlayerInputFrame for all 4 slots
    void StepParty(uint32_t tick,
                   const PlayerInputFrame& localInput,
                   const std::function<float(float, float)>& terrainHeightFn,
                   float worldHalfBound,
                   float dt);

    void TriggerFlinch(int slotIndex, float duration = 0.34f);
    uint32_t ComputePartyChecksum() const;

    const std::array<PartyMemberSlot, 4>& Slots() const { return slots_; }
    std::array<PartyMemberSlot, 4>& SlotsMutable()      { return slots_; }
    const CoopNetStub& Net() const                      { return net_; }

private:
    PlayerInputFrame BuildAICompanionInput(uint32_t tick, int slotIdx, const PartyMemberSlot& leader) const;
    void ApplyFrameToSlot(PartyMemberSlot& slot,
                          const PlayerInputFrame& frame,
                          const std::function<float(float, float)>& terrainHeightFn,
                          float worldHalfBound,
                          float dt);

    std::array<PartyMemberSlot, 4> slots_{};
    CoopNetStub net_{};
};

} // namespace ec
