#pragma once

#include <deque>
#include <vector>
#include "raylib.h"

namespace ec {

struct RibbonSample {
    Vector3 tip{0.0f, 0.0f, 0.0f};
    Vector3 base{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    float lifetime = 0.26f;
    Color coreColor = {168, 232, 255, 240};
    Color edgeColor = {58, 146, 248, 200};
};

struct HermiteStripVertex {
    Vector3 tip{0.0f, 0.0f, 0.0f};
    Vector3 base{0.0f, 0.0f, 0.0f};
    float u = 0.0f;
    Color coreColor = WHITE;
    Color edgeColor = WHITE;
};

// Smooth cubic Hermite-interpolated 3D glowing weapon slash ribbon trail
class RibbonTrail {
public:
    RibbonTrail() = default;
    explicit RibbonTrail(size_t maxSamples) : maxSamples_(maxSamples) {}

    void Emit(Vector3 tip, Vector3 base, Color coreColor, Color edgeColor, float lifetime = 0.24f);
    void Update(float dt);
    void Clear();

    // Pure CPU cubic Hermite spline evaluator (headless-safe for unit testing)
    void GenerateHermiteStrip(std::vector<HermiteStripVertex>& outStrip, int subdivisions = 4) const;

    void Draw(const Shader& ribbonShader) const;
    bool Empty() const { return samples_.size() < 2; }
    size_t SampleCount() const { return samples_.size(); }

private:
    static Vector3 EvalHermite(Vector3 p0, Vector3 m0, Vector3 p1, Vector3 m1, float t);

    size_t maxSamples_ = 20;
    std::deque<RibbonSample> samples_;
};

} // namespace ec
