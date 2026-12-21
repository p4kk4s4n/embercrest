#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "raylib.h"
#include "raymath.h"

namespace ec {

constexpr float kPi      = 3.14159265358979323846f;
constexpr float kTwoPi   = 6.28318530717958647692f;
constexpr float kDeg2Rad = kPi / 180.0f;
constexpr float kRad2Deg = 180.0f / kPi;

// --- Scalar & Angle Utilities ---
inline float ClampF(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline float LerpF(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float SmoothStep(float edge0, float edge1, float x) {
    const float t = ClampF((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float SmootherStep(float edge0, float edge1, float x) {
    const float t = ClampF((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

inline float ExpDecay(float current, float target, float decay, float dt) {
    return target + (current - target) * std::exp(-decay * dt);
}

inline float WrapAngle(float angleRad) {
    while (angleRad > kPi)  angleRad -= kTwoPi;
    while (angleRad < -kPi) angleRad += kTwoPi;
    return angleRad;
}

inline float LerpAngle(float a, float b, float t) {
    return a + WrapAngle(b - a) * t;
}

inline float Dist2D(float ax, float az, float bx, float bz) {
    const float dx = bx - ax;
    const float dz = bz - az;
    return std::sqrt(dx * dx + dz * dz);
}

inline Vector3 SafeNormalize(Vector3 v, Vector3 fallback = {0.0f, 1.0f, 0.0f}) {
    const float lenSq = v.x * v.x + v.y * v.y + v.z * v.z;
    if (lenSq < 1e-10f) return fallback;
    const float inv = 1.0f / std::sqrt(lenSq);
    return {v.x * inv, v.y * inv, v.z * inv};
}

inline Vector3 MulAdd(Vector3 a, Vector3 b, float scale) {
    return {a.x + b.x * scale, a.y + b.y * scale, a.z + b.z * scale};
}

inline Color ScaleColor(Color c, float factor) {
    return {
        static_cast<unsigned char>(ClampF(static_cast<float>(c.r) * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(ClampF(static_cast<float>(c.g) * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(ClampF(static_cast<float>(c.b) * factor, 0.0f, 255.0f)),
        c.a
    };
}

inline Color LerpColor(Color a, Color b, float t) {
    const float u = ClampF(t, 0.0f, 1.0f);
    return {
        static_cast<unsigned char>(LerpF(static_cast<float>(a.r), static_cast<float>(b.r), u)),
        static_cast<unsigned char>(LerpF(static_cast<float>(a.g), static_cast<float>(b.g), u)),
        static_cast<unsigned char>(LerpF(static_cast<float>(a.b), static_cast<float>(b.b), u)),
        static_cast<unsigned char>(LerpF(static_cast<float>(a.a), static_cast<float>(b.a), u))
    };
}

inline Matrix MatrixFromTRS(Vector3 pos, Vector3 eulerRad, Vector3 scale) {
    const Matrix s = MatrixScale(scale.x, scale.y, scale.z);
    const Matrix r = MatrixRotateXYZ(eulerRad);
    const Matrix t = MatrixTranslate(pos.x, pos.y, pos.z);
    return MatrixMultiply(MatrixMultiply(s, r), t);
}

inline Matrix MatrixFromPosYawScale(Vector3 pos, float yawRad, Vector3 scale) {
    const Matrix s = MatrixScale(scale.x, scale.y, scale.z);
    const Matrix r = MatrixRotateY(yawRad);
    const Matrix t = MatrixTranslate(pos.x, pos.y, pos.z);
    return MatrixMultiply(MatrixMultiply(s, r), t);
}

// --- Quaternions (wrapping Raylib Quaternion cleanly inside namespace ec) ---
inline Quaternion QuatFromAxisAngle(Vector3 axis, float angleRad) {
    return QuaternionFromAxisAngle(SafeNormalize(axis), angleRad);
}

inline Quaternion QuatFromEuler(float pitchRad, float yawRad, float rollRad) {
    return QuaternionFromEuler(pitchRad, yawRad, rollRad);
}

inline Quaternion QuatLookRotationY(float yawRad) {
    return QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, yawRad);
}

inline Quaternion QuatSlerp(Quaternion a, Quaternion b, float t) {
    return QuaternionSlerp(a, b, ClampF(t, 0.0f, 1.0f));
}

inline Matrix QuatToMatrix(Quaternion q) {
    return QuaternionToMatrix(QuaternionNormalize(q));
}

inline Vector3 QuatRotateVector(Quaternion q, Vector3 v) {
    return Vector3RotateByQuaternion(v, QuaternionNormalize(q));
}

inline Matrix MatrixFromPosQuatScale(Vector3 pos, Quaternion rot, Vector3 scale) {
    const Matrix s = MatrixScale(scale.x, scale.y, scale.z);
    const Matrix r = QuaternionToMatrix(QuaternionNormalize(rot));
    const Matrix t = MatrixTranslate(pos.x, pos.y, pos.z);
    return MatrixMultiply(MatrixMultiply(s, r), t);
}

// --- Critically-Damped Springs ---
struct SpringDamper {
    float value = 0.0f;
    float velocity = 0.0f;

    float Update(float target, float omega, float dt) {
        const float x = value - target;
        const float expTerm = std::exp(-omega * dt);
        const float temp = (velocity + omega * x) * dt;
        velocity = (velocity - omega * temp) * expTerm;
        value = target + (x + temp) * expTerm;
        return value;
    }

    void Snap(float v) {
        value = v;
        velocity = 0.0f;
    }
};

struct SpringDamper3 {
    SpringDamper x, y, z;

    Vector3 Update(Vector3 target, float omega, float dt) {
        return {
            x.Update(target.x, omega, dt),
            y.Update(target.y, omega, dt),
            z.Update(target.z, omega, dt)
        };
    }

    Vector3 Value() const {
        return {x.value, y.value, z.value};
    }

    void Snap(Vector3 v) {
        x.Snap(v.x);
        y.Snap(v.y);
        z.Snap(v.z);
    }
};

// --- Catmull-Rom 2D Spline & Analytical Derivative ---
inline Vector2 EvalCatmullRom(Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return {
        0.5f * ((2.0f * p1.x) +
                (-p0.x + p2.x) * t +
                (2.0f * p0.x - 5.0f * p1.x + 4.0f * p2.x - p3.x) * t2 +
                (-p0.x + 3.0f * p1.x - 3.0f * p2.x + p3.x) * t3),
        0.5f * ((2.0f * p1.y) +
                (-p0.y + p2.y) * t +
                (2.0f * p0.y - 5.0f * p1.y + 4.0f * p2.y - p3.y) * t2 +
                (-p0.y + 3.0f * p1.y - 3.0f * p2.y + p3.y) * t3)
    };
}

inline Vector2 EvalCatmullRomTangent(Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, float t) {
    const float t2 = t * t;
    return {
        0.5f * ((-p0.x + p2.x) +
                2.0f * (2.0f * p0.x - 5.0f * p1.x + 4.0f * p2.x - p3.x) * t +
                3.0f * (-p0.x + 3.0f * p1.x - 3.0f * p2.x + p3.x) * t2),
        0.5f * ((-p0.y + p2.y) +
                2.0f * (2.0f * p0.y - 5.0f * p1.y + 4.0f * p2.y - p3.y) * t +
                3.0f * (-p0.y + 3.0f * p1.y - 3.0f * p2.y + p3.y) * t2)
    };
}

// --- Cubic Bezier Curve & Bicubic Surface Patch ---
inline Vector3 EvalCubicBezier(Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, float t) {
    const float u = 1.0f - t;
    const float b0 = u * u * u;
    const float b1 = 3.0f * u * u * t;
    const float b2 = 3.0f * u * t * t;
    const float b3 = t * t * t;
    return {
        p0.x * b0 + p1.x * b1 + p2.x * b2 + p3.x * b3,
        p0.y * b0 + p1.y * b1 + p2.y * b2 + p3.y * b3,
        p0.z * b0 + p1.z * b1 + p2.z * b2 + p3.z * b3
    };
}

inline Vector3 EvalCubicBezierDeriv(Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, float t) {
    const float u = 1.0f - t;
    const float d0 = 3.0f * u * u;
    const float d1 = 6.0f * u * t;
    const float d2 = 3.0f * t * t;
    return {
        (p1.x - p0.x) * d0 + (p2.x - p1.x) * d1 + (p3.x - p2.x) * d2,
        (p1.y - p0.y) * d0 + (p2.y - p1.y) * d1 + (p3.y - p2.y) * d2,
        (p1.z - p0.z) * d0 + (p2.z - p1.z) * d1 + (p3.z - p2.z) * d2
    };
}

inline Vector3 EvalBicubicBezierPatch(const Vector3 ctrl[4][4], float u, float v) {
    Vector3 rows[4];
    for (int i = 0; i < 4; ++i) {
        rows[i] = EvalCubicBezier(ctrl[i][0], ctrl[i][1], ctrl[i][2], ctrl[i][3], v);
    }
    return EvalCubicBezier(rows[0], rows[1], rows[2], rows[3], u);
}

inline Vector3 EvalBicubicBezierNormal(const Vector3 ctrl[4][4], float u, float v) {
    Vector3 rows[4];
    Vector3 dRowsDv[4];
    for (int i = 0; i < 4; ++i) {
        rows[i]    = EvalCubicBezier(ctrl[i][0], ctrl[i][1], ctrl[i][2], ctrl[i][3], v);
        dRowsDv[i] = EvalCubicBezierDeriv(ctrl[i][0], ctrl[i][1], ctrl[i][2], ctrl[i][3], v);
    }
    const Vector3 dPdu = EvalCubicBezierDeriv(rows[0], rows[1], rows[2], rows[3], u);
    const Vector3 dPdv = EvalCubicBezier(dRowsDv[0], dRowsDv[1], dRowsDv[2], dRowsDv[3], u);
    return SafeNormalize(Vector3CrossProduct(dPdu, dPdv), {0.0f, 0.0f, 1.0f});
}

// --- Seeded Deterministic PRNG (xoshiro128++) ---
inline uint32_t SplitMix32(uint32_t& state) {
    uint32_t z = (state += 0x9E3779B9u);
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    return z ^ (z >> 16);
}

class Rng {
public:
    explicit Rng(uint64_t seed = 0x123456789ABCDEF0ULL) { Seed(seed); }

    void Seed(uint64_t seed) {
        uint32_t s = static_cast<uint32_t>(seed ^ (seed >> 32));
        if (s == 0u) s = 0xA3C59AC3u;
        s_[0] = SplitMix32(s);
        s_[1] = SplitMix32(s);
        s_[2] = SplitMix32(s);
        s_[3] = SplitMix32(s);
        if ((s_[0] | s_[1] | s_[2] | s_[3]) == 0u) s_[0] = 1u;
    }

    uint32_t NextU32() {
        const uint32_t result = RotL(s_[0] + s_[3], 7) + s_[0];
        const uint32_t t = s_[1] << 9;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = RotL(s_[3], 11);
        return result;
    }

    float Float01() {
        return static_cast<float>(NextU32() >> 8) * (1.0f / 16777216.0f);
    }

    float Range(float minVal, float maxVal) {
        return minVal + (maxVal - minVal) * Float01();
    }

    int RangeInt(int minInclusive, int maxInclusive) {
        if (maxInclusive <= minInclusive) return minInclusive;
        const uint32_t span = static_cast<uint32_t>(maxInclusive - minInclusive + 1);
        return minInclusive + static_cast<int>(NextU32() % span);
    }

    bool Chance(float probability) {
        return Float01() < probability;
    }

private:
    static uint32_t RotL(uint32_t x, int k) {
        return (x << k) | (x >> (32 - k));
    }

    uint32_t s_[4]{1u, 2u, 3u, 4u};
};

// --- Deterministic 2D Value Noise & FBM ---
inline uint32_t Hash2D(int ix, int iz, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(ix) * 374761393u +
                 static_cast<uint32_t>(iz) * 668265263u +
                 seed * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

inline float ValueNoise2D(float x, float z, uint32_t seed) {
    const int ix = static_cast<int>(std::floor(x));
    const int iz = static_cast<int>(std::floor(z));
    const float fx = x - static_cast<float>(ix);
    const float fz = z - static_cast<float>(iz);
    const float u = fx * fx * (3.0f - 2.0f * fx);
    const float v = fz * fz * (3.0f - 2.0f * fz);

    auto corner = [seed](int cx, int cz) {
        return static_cast<float>(Hash2D(cx, cz, seed) & 0xFFFFu) / 65535.0f;
    };

    const float a = corner(ix, iz);
    const float b = corner(ix + 1, iz);
    const float c = corner(ix, iz + 1);
    const float d = corner(ix + 1, iz + 1);
    return LerpF(LerpF(a, b, u), LerpF(c, d, u), v);
}

inline float Fbm2D(float x, float z, uint32_t seed, int octaves = 5) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum  += ValueNoise2D(x * freq, z * freq, seed + static_cast<uint32_t>(i * 97)) * amp;
        norm += amp;
        amp  *= 0.5f;
        freq *= 2.02f;
    }
    return (norm > 0.0f) ? (sum / norm) : 0.0f;
}

// --- Raycast Intersection Helpers (for CameraRig collision pull-in) ---
inline bool RayIntersectSphere(Vector3 origin, Vector3 unitDir, Vector3 center, float radius, float maxDist, float& outHitDist) {
    const Vector3 oc = Vector3Subtract(origin, center);
    const float b = Vector3DotProduct(oc, unitDir);
    const float c = Vector3DotProduct(oc, oc) - radius * radius;
    const float disc = b * b - c;
    if (disc < 0.0f) return false;
    const float t = -b - std::sqrt(disc);
    if (t >= 0.0f && t <= maxDist) {
        outHitDist = t;
        return true;
    }
    return false;
}

inline bool RayIntersectAABB(Vector3 origin, Vector3 unitDir, Vector3 boxMin, Vector3 boxMax, float maxDist, float& outHitDist) {
    float tmin = 0.0f;
    float tmax = maxDist;

    auto slab = [&](float o, float d, float mn, float mx) -> bool {
        if (std::fabs(d) < 1e-6f) {
            return (o >= mn && o <= mx);
        }
        const float inv = 1.0f / d;
        float t1 = (mn - o) * inv;
        float t2 = (mx - o) * inv;
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        return tmin <= tmax;
    };

    if (!slab(origin.x, unitDir.x, boxMin.x, boxMax.x)) return false;
    if (!slab(origin.y, unitDir.y, boxMin.y, boxMax.y)) return false;
    if (!slab(origin.z, unitDir.z, boxMin.z, boxMax.z)) return false;

    outHitDist = tmin;
    return true;
}

} // namespace ec
