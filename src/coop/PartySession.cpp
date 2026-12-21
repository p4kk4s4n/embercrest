#include "coop/PartySession.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#if defined(PLATFORM_WEB)
    // Browser runtimes do not expose raw UDP sockets; CoopNetStub stays a clean no-op stub.
#elif defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using SocketHandle = SOCKET;
    constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
    using SocketHandle = int;
    constexpr SocketHandle kInvalidSocket = -1;
#endif

namespace ec {

namespace {

constexpr float kPiLocal = 3.14159265358979323846f;
constexpr float kTwoPiLocal = 6.28318530717958647692f;
constexpr float kDodgeDuration = 0.42f;

inline float ClampAxis(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline float WrapAngleLocal(float a) {
    while (a > kPiLocal)  a -= kTwoPiLocal;
    while (a < -kPiLocal) a += kTwoPiLocal;
    return a;
}

inline float LerpAngleLocal(float a, float b, float t) {
    return a + WrapAngleLocal(b - a) * ClampAxis(t, 0.0f, 1.0f);
}

void WriteU16LE(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
}

void WriteU32LE(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

uint16_t ReadU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

// Keep PartySession header-free of raylib.h by duplicating lightweight class stat table
struct ClassStatPod {
    float maxHp, maxStamina, maxMana, moveSpeed;
};

constexpr std::array<ClassStatPod, 6> kClassStats = {{
    {210.0f, 140.0f,  70.0f,  8.4f}, // Vanguard Knight
    {152.0f, 150.0f,  80.0f,  9.8f}, // Duelist Striker
    {148.0f, 145.0f,  95.0f, 10.4f}, // Forest Ranger
    {128.0f, 100.0f, 165.0f,  8.9f}, // Elemental Arcanist
    {158.0f, 112.0f, 150.0f,  8.9f}, // Sun Cleric
    {146.0f, 128.0f, 125.0f,  9.5f}  // Skald Bard
}};

std::array<uint8_t, 3> ComplementaryIds(uint8_t leaderId) {
    switch (leaderId % 6) {
        case 0: return {1, 4, 3}; // Vanguard -> Striker, Cleric, Arcanist
        case 1: return {0, 4, 3}; // Striker  -> Tank, Cleric, Arcanist
        case 2: return {0, 4, 5}; // Ranger   -> Tank, Cleric, Bard
        case 3: return {0, 1, 4}; // Arcanist -> Tank, Striker, Cleric
        case 4: return {0, 1, 2}; // Cleric   -> Tank, Striker, Ranger
        default: return {0, 2, 4}; // Bard    -> Tank, Ranger, Cleric
    }
}

uint32_t Fnv1aHashBytes(uint32_t h, const void* data, size_t len) {
    const auto* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; ++i) {
        h ^= static_cast<uint32_t>(bytes[i]);
        h *= 16777619u;
    }
    return h;
}

} // namespace

// --- PlayerInputFrame serialization ---
int16_t PlayerInputFrame::QuantizeAxis(float v) {
    v = ClampAxis(v, -1.0f, 1.0f);
    return static_cast<int16_t>(std::lround(v * 32767.0f));
}

float PlayerInputFrame::DequantizeAxis(int16_t q) {
    return static_cast<float>(q) / 32767.0f;
}

int16_t PlayerInputFrame::QuantizeAngleDeg10(float rad) {
    float deg = rad * (180.0f / kPiLocal);
    while (deg > 180.0f)  deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return static_cast<int16_t>(std::lround(deg * 10.0f));
}

float PlayerInputFrame::DequantizeAngleDeg10(int16_t q) {
    return (static_cast<float>(q) * 0.1f) * (kPiLocal / 180.0f);
}

void PlayerInputFrame::Serialize(uint8_t out[20]) const {
    WriteU32LE(out + 0, tick);
    out[4] = slotIndex;
    out[5] = classId;
    WriteU16LE(out + 6,  static_cast<uint16_t>(moveX));
    WriteU16LE(out + 8,  static_cast<uint16_t>(moveZ));
    WriteU16LE(out + 10, static_cast<uint16_t>(aimYawDeg10));
    WriteU16LE(out + 12, static_cast<uint16_t>(aimPitchDeg10));
    WriteU16LE(out + 14, actionBits);
    WriteU32LE(out + 16, stateChecksum);
}

PlayerInputFrame PlayerInputFrame::Deserialize(const uint8_t in[20]) {
    PlayerInputFrame f{};
    f.tick          = ReadU32LE(in + 0);
    f.slotIndex     = in[4];
    f.classId       = in[5];
    f.moveX         = static_cast<int16_t>(ReadU16LE(in + 6));
    f.moveZ         = static_cast<int16_t>(ReadU16LE(in + 8));
    f.aimYawDeg10   = static_cast<int16_t>(ReadU16LE(in + 10));
    f.aimPitchDeg10 = static_cast<int16_t>(ReadU16LE(in + 12));
    f.actionBits    = ReadU16LE(in + 14);
    f.stateChecksum = ReadU32LE(in + 16);
    return f;
}

// --- CoopNetStub ---
struct CoopNetStub::Impl {
#if !defined(PLATFORM_WEB)
    SocketHandle sock = kInvalidSocket;
    sockaddr_in peerAddr{};
    bool hasPeer = false;
#if defined(_WIN32)
    bool wsaInit = false;
#endif
#endif
};

CoopNetStub::CoopNetStub() = default;

CoopNetStub::~CoopNetStub() {
    Close();
}

bool CoopNetStub::BindHost(uint16_t port) {
    Close();
#if defined(PLATFORM_WEB)
    port_ = port;
    endpointLabel_ = "Web (No Raw UDP)";
    return false;
#else
    impl_ = new Impl();
    port_ = port;
#if defined(_WIN32)
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) { Close(); return false; }
    impl_->wsaInit = true;
#endif
    impl_->sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (impl_->sock == kInvalidSocket) { Close(); return false; }

    int reuse = 1;
    setsockopt(impl_->sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    if (::bind(impl_->sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        Close();
        return false;
    }

#if defined(_WIN32)
    u_long nb = 1;
    ioctlsocket(impl_->sock, FIONBIO, &nb);
#else
    const int flags = fcntl(impl_->sock, F_GETFL, 0);
    fcntl(impl_->sock, F_SETFL, flags | O_NONBLOCK);
#endif
    isOpen_ = true;
    isHost_ = true;
    endpointLabel_ = "HOST :" + std::to_string(port);
    return true;
#endif
}

bool CoopNetStub::ConnectPeer(const std::string& ip, uint16_t port) {
    Close();
#if defined(PLATFORM_WEB)
    (void)ip;
    port_ = port;
    endpointLabel_ = "Web (No Raw UDP)";
    return false;
#else
    impl_ = new Impl();
    port_ = port;
#if defined(_WIN32)
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) { Close(); return false; }
    impl_->wsaInit = true;
#endif
    impl_->sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (impl_->sock == kInvalidSocket) { Close(); return false; }

    impl_->peerAddr.sin_family = AF_INET;
    impl_->peerAddr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &impl_->peerAddr.sin_addr) != 1) {
        Close();
        return false;
    }
    impl_->hasPeer = true;

#if defined(_WIN32)
    u_long nb = 1;
    ioctlsocket(impl_->sock, FIONBIO, &nb);
#else
    const int flags = fcntl(impl_->sock, F_GETFL, 0);
    fcntl(impl_->sock, F_SETFL, flags | O_NONBLOCK);
#endif
    isOpen_ = true;
    isHost_ = false;
    endpointLabel_ = ip + ":" + std::to_string(port);
    return true;
#endif
}

bool CoopNetStub::SendFrame(const PlayerInputFrame& frame) {
#if defined(PLATFORM_WEB)
    (void)frame;
    return false;
#else
    if (!isOpen_ || !impl_ || !impl_->hasPeer) return false;
    uint8_t tx[20];
    frame.Serialize(tx);
    const int sent = sendto(impl_->sock, reinterpret_cast<const char*>(tx), 20, 0,
                            reinterpret_cast<sockaddr*>(&impl_->peerAddr), sizeof(impl_->peerAddr));
    return sent == 20;
#endif
}

bool CoopNetStub::PollFrame(PlayerInputFrame& outFrame) {
#if defined(PLATFORM_WEB)
    (void)outFrame;
    return false;
#else
    if (!isOpen_ || !impl_) return false;
    uint8_t rx[20];
    sockaddr_in from{};
#if defined(_WIN32)
    int fromLen = sizeof(from);
#else
    socklen_t fromLen = sizeof(from);
#endif
    const int n = recvfrom(impl_->sock, reinterpret_cast<char*>(rx), 20, 0,
                           reinterpret_cast<sockaddr*>(&from), &fromLen);
    if (n != 20) return false;
    impl_->peerAddr = from;
    impl_->hasPeer = true;
    outFrame = PlayerInputFrame::Deserialize(rx);
    return true;
#endif
}

void CoopNetStub::Close() {
#if !defined(PLATFORM_WEB)
    if (impl_) {
        if (impl_->sock != kInvalidSocket) {
#if defined(_WIN32)
            closesocket(impl_->sock);
#else
            close(impl_->sock);
#endif
        }
#if defined(_WIN32)
        if (impl_->wsaInit) WSACleanup();
#endif
        delete impl_;
        impl_ = nullptr;
    }
#endif
    isOpen_ = false;
    isHost_ = false;
    endpointLabel_.clear();
}

// --- PartySession ---
void PartySession::InitSolo(uint8_t localClassId, float spawnX, float spawnY, float spawnZ, float yaw) {
    const uint8_t safeId = static_cast<uint8_t>(localClassId % 6);
    const auto comp = ComplementaryIds(safeId);

    for (uint8_t i = 0; i < 4; ++i) {
        PartyMemberSlot& s = slots_[i];
        s = PartyMemberSlot{};
        s.slotIndex = i;
        s.classId = (i == 0) ? safeId : comp[static_cast<size_t>(i - 1)];
        const auto& st = kClassStats[s.classId];
        s.maxHp = st.maxHp;         s.hp = st.maxHp;
        s.maxStamina = st.maxStamina; s.stamina = st.maxStamina;
        s.maxMana = st.maxMana;     s.mana = st.maxMana;
        s.pos = {spawnX, spawnY, spawnZ};
        s.yaw = yaw;
        s.grounded = true;
        s.mode = (i == 0) ? PartySlotMode::LocalPlayer : PartySlotMode::Open;
        s.connected = (i == 0);
    }
}

bool PartySession::HasAICompanions() const {
    for (int i = 1; i < 4; ++i) {
        if (slots_[static_cast<size_t>(i)].mode == PartySlotMode::AICompanion) return true;
    }
    return false;
}

void PartySession::SetAICompanionsEnabled(bool enabled) {
    const PartyMemberSlot& leader = slots_[0];
    const float fwdX = std::sin(leader.yaw);
    const float fwdZ = std::cos(leader.yaw);
    const float rightX = -fwdZ;
    const float rightZ = fwdX;

    // V-formation offsets relative to party leader
    constexpr float kOffX[3] = {-2.2f,  2.2f,  0.0f};
    constexpr float kOffZ[3] = {-2.0f, -2.0f, -3.5f};

    for (int i = 1; i < 4; ++i) {
        PartyMemberSlot& s = slots_[static_cast<size_t>(i)];
        if (s.mode == PartySlotMode::RemotePeer) continue;
        s.mode = enabled ? PartySlotMode::AICompanion : PartySlotMode::Open;
        s.connected = enabled;
        if (enabled) {
            const float ox = kOffX[i - 1];
            const float oz = kOffZ[i - 1];
            s.pos.x = leader.pos.x + rightX * ox + fwdX * oz;
            s.pos.z = leader.pos.z + rightZ * ox + fwdZ * oz;
            s.pos.y = leader.pos.y;
            s.yaw   = leader.yaw;
            s.hp    = s.maxHp;
            s.stamina = s.maxStamina;
            s.mana  = s.maxMana;
            s.dodgeTimer = 0.0f;
            s.flinchTimer = 0.0f;
        }
    }
}

bool PartySession::ToggleAICompanions() {
    const bool next = !HasAICompanions();
    SetAICompanionsEnabled(next);
    return next;
}

bool PartySession::HostLan(uint16_t port) {
    return net_.BindHost(port);
}

bool PartySession::JoinLan(const std::string& ip, uint16_t port) {
    const bool ok = net_.ConnectPeer(ip, port);
    if (ok) {
        slots_[1].mode = PartySlotMode::RemotePeer;
        slots_[1].connected = true;
    }
    return ok;
}

void PartySession::StopLan() {
    net_.Close();
    for (int i = 1; i < 4; ++i) {
        if (slots_[static_cast<size_t>(i)].mode == PartySlotMode::RemotePeer) {
            slots_[static_cast<size_t>(i)].mode = PartySlotMode::Open;
            slots_[static_cast<size_t>(i)].connected = false;
        }
    }
}

PlayerInputFrame PartySession::BuildAICompanionInput(uint32_t tick, int slotIdx, const PartyMemberSlot& leader) const {
    PlayerInputFrame f{};
    f.tick = tick;
    f.slotIndex = static_cast<uint8_t>(slotIdx);
    const PartyMemberSlot& self = slots_[static_cast<size_t>(slotIdx)];
    f.classId = self.classId;

    const float fwdX = std::sin(leader.yaw);
    const float fwdZ = std::cos(leader.yaw);
    const float rightX = -fwdZ;
    const float rightZ = fwdX;

    constexpr float kOffX[3] = {-2.2f,  2.2f,  0.0f};
    constexpr float kOffZ[3] = {-2.0f, -2.0f, -3.5f};

    const float targetX = leader.pos.x + rightX * kOffX[slotIdx - 1] + fwdX * kOffZ[slotIdx - 1];
    const float targetZ = leader.pos.z + rightZ * kOffX[slotIdx - 1] + fwdZ * kOffZ[slotIdx - 1];

    const float dx = targetX - self.pos.x;
    const float dz = targetZ - self.pos.z;
    const float d = std::sqrt(dx * dx + dz * dz);

    if (d > 0.65f) {
        const float throttle = ClampAxis((d - 0.5f) / 1.5f, 0.35f, 1.0f);
        f.moveX = PlayerInputFrame::QuantizeAxis((dx / d) * throttle);
        f.moveZ = PlayerInputFrame::QuantizeAxis((dz / d) * throttle);
        f.aimYawDeg10 = PlayerInputFrame::QuantizeAngleDeg10(std::atan2(dx, dz));
    } else {
        f.aimYawDeg10 = PlayerInputFrame::QuantizeAngleDeg10(leader.yaw);
    }

    // Mirror leader's dodge roll playfully if leader dodges while close
    if ((leader.latestInput.actionBits & ACT_DODGE) && d < 6.0f && self.stamina >= 22.0f) {
        f.actionBits |= ACT_DODGE;
    }
    return f;
}

void PartySession::ApplyFrameToSlot(PartyMemberSlot& slot,
                                    const PlayerInputFrame& frame,
                                    const std::function<float(float, float)>& terrainHeightFn,
                                    float worldHalfBound,
                                    float dt) {
    slot.latestInput = frame;

    // Gentle regen
    slot.stamina = std::min(slot.maxStamina, slot.stamina + 18.0f * dt);
    slot.mana    = std::min(slot.maxMana, slot.mana + 8.0f * dt);
    if (slot.flinchTimer > 0.0f) slot.flinchTimer = std::max(0.0f, slot.flinchTimer - dt);
    if (slot.dodgeTimer > 0.0f)  slot.dodgeTimer  = std::max(0.0f, slot.dodgeTimer - dt);

    const float mx = PlayerInputFrame::DequantizeAxis(frame.moveX);
    const float mz = PlayerInputFrame::DequantizeAxis(frame.moveZ);
    const float mag = std::min(1.0f, std::sqrt(mx * mx + mz * mz));

    // Dodge roll trigger
    if ((frame.actionBits & ACT_DODGE) && slot.dodgeTimer <= 0.0f && slot.stamina >= 18.0f && slot.flinchTimer <= 0.0f) {
        slot.dodgeTimer = kDodgeDuration;
        slot.stamina -= 18.0f;
        if (mag > 0.08f) {
            slot.dodgeDirX = mx / mag;
            slot.dodgeDirZ = mz / mag;
            slot.yaw = std::atan2(slot.dodgeDirX, slot.dodgeDirZ);
        } else {
            slot.dodgeDirX = std::sin(slot.yaw);
            slot.dodgeDirZ = std::cos(slot.yaw);
        }
    }

    const float moveSpd = kClassStats[slot.classId % 6].moveSpeed;
    if (slot.flinchTimer > 0.0f) {
        // Brief recoil knockback during hit-flinch
        slot.pos.x -= std::sin(slot.yaw) * 2.2f * dt;
        slot.pos.z -= std::cos(slot.yaw) * 2.2f * dt;
        slot.moveSpeedNorm = 0.0f;
    } else if (slot.dodgeTimer > 0.0f) {
        slot.pos.x += slot.dodgeDirX * (moveSpd * 1.65f) * dt;
        slot.pos.z += slot.dodgeDirZ * (moveSpd * 1.65f) * dt;
        slot.moveSpeedNorm = 1.0f;
    } else if (mag > 0.05f) {
        const float nx = mx / std::max(mag, 0.01f);
        const float nz = mz / std::max(mag, 0.01f);
        slot.pos.x += nx * moveSpd * mag * dt;
        slot.pos.z += nz * moveSpd * mag * dt;
        slot.yaw = LerpAngleLocal(slot.yaw, std::atan2(nx, nz), dt * 13.0f);
        slot.moveSpeedNorm = std::min(1.0f, mag);
    } else {
        slot.moveSpeedNorm = std::max(0.0f, slot.moveSpeedNorm - dt * 8.0f);
    }

    // World bounds clamp
    slot.pos.x = ClampAxis(slot.pos.x, -worldHalfBound, worldHalfBound);
    slot.pos.z = ClampAxis(slot.pos.z, -worldHalfBound, worldHalfBound);

    // Jump & gravity
    if ((frame.actionBits & ACT_FLY_UP) && slot.grounded && slot.dodgeTimer <= 0.0f) {
        slot.velY = 9.2f;
        slot.grounded = false;
    }
    slot.velY -= 24.0f * dt;
    slot.pos.y += slot.velY * dt;
    const float groundY = terrainHeightFn ? terrainHeightFn(slot.pos.x, slot.pos.z) : 0.0f;
    if (slot.pos.y <= groundY) {
        slot.pos.y = groundY;
        slot.velY = 0.0f;
        slot.grounded = true;
    }
}

void PartySession::StepParty(uint32_t tick,
                             const PlayerInputFrame& localInput,
                             const std::function<float(float, float)>& terrainHeightFn,
                             float worldHalfBound,
                             float dt) {
    const uint32_t checksum = ComputePartyChecksum();

    PlayerInputFrame stamped = localInput;
    stamped.tick = tick;
    stamped.slotIndex = 0;
    stamped.classId = slots_[0].classId;
    stamped.stateChecksum = checksum;

    if (net_.IsOpen()) {
        net_.SendFrame(stamped);
        PlayerInputFrame remote{};
        if (net_.PollFrame(remote)) {
            slots_[1].mode = PartySlotMode::RemotePeer;
            slots_[1].connected = true;
            slots_[1].classId = static_cast<uint8_t>(remote.classId % 6);
            slots_[1].latestInput = remote;
        }
    }

    ApplyFrameToSlot(slots_[0], stamped, terrainHeightFn, worldHalfBound, dt);

    for (int i = 1; i < 4; ++i) {
        PartyMemberSlot& s = slots_[static_cast<size_t>(i)];
        if (s.mode == PartySlotMode::AICompanion) {
            const PlayerInputFrame aiFrame = BuildAICompanionInput(tick, i, slots_[0]);
            ApplyFrameToSlot(s, aiFrame, terrainHeightFn, worldHalfBound, dt);
        } else if (s.mode == PartySlotMode::RemotePeer) {
            ApplyFrameToSlot(s, s.latestInput, terrainHeightFn, worldHalfBound, dt);
        }
    }
}

void PartySession::TriggerFlinch(int slotIndex, float duration) {
    if (slotIndex < 0 || slotIndex >= 4) return;
    PartyMemberSlot& s = slots_[static_cast<size_t>(slotIndex)];
    s.flinchTimer = duration;
    s.hp = std::max(10.0f, s.hp - 12.0f);
}

uint32_t PartySession::ComputePartyChecksum() const {
    uint32_t h = 2166136261u;
    for (const auto& s : slots_) {
        const uint32_t m = static_cast<uint32_t>(s.mode);
        const int32_t qx = static_cast<int32_t>(std::lround(s.pos.x * 100.0f));
        const int32_t qz = static_cast<int32_t>(std::lround(s.pos.z * 100.0f));
        const int32_t qhp = static_cast<int32_t>(std::lround(s.hp));
        h = Fnv1aHashBytes(h, &m, sizeof(m));
        h = Fnv1aHashBytes(h, &qx, sizeof(qx));
        h = Fnv1aHashBytes(h, &qz, sizeof(qz));
        h = Fnv1aHashBytes(h, &qhp, sizeof(qhp));
    }
    return h;
}

} // namespace ec
