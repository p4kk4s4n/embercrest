#pragma once

#include <functional>
#include <vector>
#include "raylib.h"
#include "core/Config.hpp"
#include "core/MathUtils.hpp"

namespace ec {

struct ColliderSphere {
    Vector3 center{0.0f, 0.0f, 0.0f};
    float radius = 1.0f;
};

struct ColliderAABB {
    Vector3 min{0.0f, 0.0f, 0.0f};
    Vector3 max{0.0f, 0.0f, 0.0f};
};

// Over-the-shoulder 3rd-person orbit camera with critically damped spring follow
// and raycast collision pull-in against terrain heightfield & scene props.
class CameraRig {
public:
    CameraRig();

    void SnapTo(Vector3 targetWorldPos);
    void AddOrbitInput(float deltaYawRad, float deltaPitchRad, float zoomDelta);

    // Headless-safe raycast helper (testable without GPU/window)
    float ComputeSafeArmDistance(Vector3 pivot,
                                 Vector3 dirToCamera,
                                 float desiredDist,
                                 const std::function<float(float, float)>& terrainHeightFn,
                                 const std::vector<ColliderSphere>& spheres,
                                 const std::vector<ColliderAABB>& boxes) const;

    void Update(Vector3 targetWorldPos,
                const std::function<float(float, float)>& terrainHeightFn,
                const std::vector<ColliderSphere>& spheres,
                const std::vector<ColliderAABB>& boxes,
                float dt);

    const Camera3D& Camera() const { return camera_; }
    float Yaw() const              { return yaw_; }
    float Pitch() const            { return pitch_; }
    float DesiredDist() const      { return desiredDist_; }
    float CurrentDist() const      { return currentDist_.value; }

private:
    Camera3D camera_{};
    float yaw_         = kPi;
    float pitch_       = 0.32f;
    float desiredDist_ = CAMERA_DEFAULT_DIST;
    float shoulderX_   = CAMERA_SHOULDER_X;

    SpringDamper3 pivotSpring_{};
    SpringDamper  currentDist_{};
};

} // namespace ec
