#include "render/RibbonTrail.hpp"

#include <algorithm>
#include <cmath>
#include "rlgl.h"
#include "raymath.h"
#include "core/MathUtils.hpp"

namespace ec {

Vector3 RibbonTrail::EvalHermite(Vector3 p0, Vector3 m0, Vector3 p1, Vector3 m1, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    const float h00 =  2.0f * t3 - 3.0f * t2 + 1.0f;
    const float h10 =  t3 - 2.0f * t2 + t;
    const float h01 = -2.0f * t3 + 3.0f * t2;
    const float h11 =  t3 - t2;
    return {
        h00 * p0.x + h10 * m0.x + h01 * p1.x + h11 * m1.x,
        h00 * p0.y + h10 * m0.y + h01 * p1.y + h11 * m1.y,
        h00 * p0.z + h10 * m0.z + h01 * p1.z + h11 * m1.z
    };
}

void RibbonTrail::Emit(Vector3 tip, Vector3 base, Color coreColor, Color edgeColor, float lifetime) {
    RibbonSample s{};
    s.tip = tip;
    s.base = base;
    s.age = 0.0f;
    s.lifetime = std::max(0.05f, lifetime);
    s.coreColor = coreColor;
    s.edgeColor = edgeColor;

    samples_.push_front(s);
    while (samples_.size() > maxSamples_) {
        samples_.pop_back();
    }
}

void RibbonTrail::Update(float dt) {
    for (auto& s : samples_) s.age += dt;
    while (!samples_.empty() && samples_.back().age >= samples_.back().lifetime) {
        samples_.pop_back();
    }
}

void RibbonTrail::Clear() {
    samples_.clear();
}

void RibbonTrail::GenerateHermiteStrip(std::vector<HermiteStripVertex>& outStrip, int subdivisions) const {
    outStrip.clear();
    if (samples_.size() < 2) return;
    subdivisions = std::clamp(subdivisions, 1, 8);

    const int n = static_cast<int>(samples_.size());
    outStrip.reserve(static_cast<size_t>((n - 1) * subdivisions + 1));

    auto sampleAt = [&](int idx) -> const RibbonSample& {
        return samples_[static_cast<size_t>(std::clamp(idx, 0, n - 1))];
    };

    for (int i = 0; i < n - 1; ++i) {
        const RibbonSample& pm1 = sampleAt(i - 1);
        const RibbonSample& p0  = sampleAt(i);
        const RibbonSample& p1  = sampleAt(i + 1);
        const RibbonSample& p2  = sampleAt(i + 2);

        // Catmull-Rom tangents feed the cubic Hermite curve for silky C1 arcs
        const Vector3 tipM0  = Vector3Scale(Vector3Subtract(p1.tip, pm1.tip), 0.5f);
        const Vector3 tipM1  = Vector3Scale(Vector3Subtract(p2.tip, p0.tip), 0.5f);
        const Vector3 baseM0 = Vector3Scale(Vector3Subtract(p1.base, pm1.base), 0.5f);
        const Vector3 baseM1 = Vector3Scale(Vector3Subtract(p2.base, p0.base), 0.5f);

        const int steps = (i == n - 2) ? (subdivisions + 1) : subdivisions;
        for (int s = 0; s < steps; ++s) {
            const float localT = static_cast<float>(s) / static_cast<float>(subdivisions);
            const float u = (static_cast<float>(i) + localT) / static_cast<float>(n - 1);
            const float life0 = ClampF(1.0f - (p0.age / p0.lifetime), 0.0f, 1.0f);
            const float life1 = ClampF(1.0f - (p1.age / p1.lifetime), 0.0f, 1.0f);
            const float life  = LerpF(life0, life1, localT);

            HermiteStripVertex v{};
            v.tip  = EvalHermite(p0.tip, tipM0, p1.tip, tipM1, localT);
            v.base = EvalHermite(p0.base, baseM0, p1.base, baseM1, localT);
            v.u = u;
            v.coreColor = LerpColor(p0.coreColor, p1.coreColor, localT);
            v.edgeColor = LerpColor(p0.edgeColor, p1.edgeColor, localT);
            v.coreColor.a = static_cast<unsigned char>(v.coreColor.a * life);
            v.edgeColor.a = static_cast<unsigned char>(v.edgeColor.a * life * 0.45f);
            outStrip.push_back(v);
        }
    }
}

void RibbonTrail::Draw(const Shader& ribbonShader) const {
    std::vector<HermiteStripVertex> strip;
    GenerateHermiteStrip(strip, 4);
    if (strip.size() < 2) return;

    BeginShaderMode(ribbonShader);
    rlDisableBackfaceCulling();
    rlBegin(RL_QUADS);

    for (size_t i = 0; i + 1 < strip.size(); ++i) {
        const auto& a = strip[i];
        const auto& b = strip[i + 1];

        rlColor4ub(a.edgeColor.r, a.edgeColor.g, a.edgeColor.b, a.edgeColor.a);
        rlTexCoord2f(a.u, 0.0f);
        rlVertex3f(a.base.x, a.base.y, a.base.z);

        rlColor4ub(a.coreColor.r, a.coreColor.g, a.coreColor.b, a.coreColor.a);
        rlTexCoord2f(a.u, 1.0f);
        rlVertex3f(a.tip.x, a.tip.y, a.tip.z);

        rlColor4ub(b.coreColor.r, b.coreColor.g, b.coreColor.b, b.coreColor.a);
        rlTexCoord2f(b.u, 1.0f);
        rlVertex3f(b.tip.x, b.tip.y, b.tip.z);

        rlColor4ub(b.edgeColor.r, b.edgeColor.g, b.edgeColor.b, b.edgeColor.a);
        rlTexCoord2f(b.u, 0.0f);
        rlVertex3f(b.base.x, b.base.y, b.base.z);
    }

    rlEnd();
    rlEnableBackfaceCulling();
    EndShaderMode();
}

} // namespace ec
