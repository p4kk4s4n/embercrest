#include "render/CameraRig.hpp"

#include <algorithm>
#include <cmath>

namespace ec {

CameraRig::CameraRig() {
    camera_.up = {0.0f, 1.0f, 0.0f};
    camera_.fovy = CAMERA_FOV_DEG;
    camera_.projection = CAMERA_PERSPECTIVE;
    currentDist_.Snap(CAMERA_DEFAULT_DIST);
}

void CameraRig::SnapTo(Vector3 targetWorldPos) {
    const Vector3 pivot = {targetWorldPos.x, targetWorldPos.y + CAMERA_PIVOT_Y, targetWorldPos.z};
    pivotSpring_.Snap(pivot);
    currentDist_.Snap(desiredDist_);
}

void CameraRig::AddOrbitInput(float deltaYawRad, float deltaPitchRad, float zoomDelta) {
    yaw_ = WrapAngle(yaw_ + deltaYawRad);
    pitch_ = ClampF(pitch_ + deltaPitchRad, -0.18f, 1.15f);
    desiredDist_ = ClampF(desiredDist_ + zoomDelta, CAMERA_MIN_DIST, CAMERA_MAX_DIST);
}

float CameraRig::ComputeSafeArmDistance(Vector3 pivot,
                                        Vector3 dirToCamera,
                                        float desiredDist,
                                        const std::function<float(float, float)>& terrainHeightFn,
                                        const std::vector<ColliderSphere>& spheres,
                                        const std::vector<ColliderAABB>& boxes) const {
    const Vector3 unitDir = SafeNormalize(dirToCamera, {0.0f, 0.0f, -1.0f});
    float safeDist = desiredDist;
    constexpr float kHitPadding = 0.42f;

    // 1. Raycast against spherical prop colliders (foliage canopies, boulders, pedestal core)
    for (const auto& s : spheres) {
        float hitT = 0.0f;
        if (RayIntersectSphere(pivot, unitDir, s.center, s.radius, safeDist, hitT)) {
            safeDist = std::min(safeDist, std::max(1.2f, hitT - kHitPadding));
        }
    }

    // 2. Raycast against AABB prop colliders (pedestal base, pillars, plinths)
    for (const auto& b : boxes) {
        float hitT = 0.0f;
        if (RayIntersectAABB(pivot, unitDir, b.min, b.max, safeDist, hitT)) {
            safeDist = std::min(safeDist, std::max(1.2f, hitT - kHitPadding));
        }
    }

    // 3. March ray against continuous terrain heightfield so camera never clips underground
    if (terrainHeightFn) {
        const int steps = 16;
        for (int i = 1; i <= steps; ++i) {
            const float t = (static_cast<float>(i) / static_cast<float>(steps)) * safeDist;
            const Vector3 samplePos = MulAdd(pivot, unitDir, t);
            const float groundY = terrainHeightFn(samplePos.x, samplePos.z) + CAMERA_GROUND_CLEAR;
            if (samplePos.y < groundY) {
                safeDist = std::min(safeDist, std::max(1.2f, t - 0.35f));
                break;
            }
        }
    }

    return safeDist;
}

void CameraRig::Update(Vector3 targetWorldPos,
                       const std::function<float(float, float)>& terrainHeightFn,
                       const std::vector<ColliderSphere>& spheres,
                       const std::vector<ColliderAABB>& boxes,
                       float dt) {
    // Forward direction projected on XZ for right-shoulder offset
    const Vector3 fwdXZ   = {std::sin(yaw_), 0.0f, std::cos(yaw_)};
    const Vector3 rightXZ = {-fwdXZ.z, 0.0f, fwdXZ.x};

    const Vector3 desiredPivot = {
        targetWorldPos.x + rightXZ.x * shoulderX_,
        targetWorldPos.y + CAMERA_PIVOT_Y,
        targetWorldPos.z + rightXZ.z * shoulderX_
    };
    const Vector3 pivot = pivotSpring_.Update(desiredPivot, 13.0f, dt);

    const float horiz = std::cos(pitch_);
    const float vert  = std::sin(pitch_);
    const Vector3 armDir = SafeNormalize({-std::sin(yaw_) * horiz, vert, -std::cos(yaw_) * horiz});

    const float safeDist = ComputeSafeArmDistance(pivot, armDir, desiredDist_, terrainHeightFn, spheres, boxes);
    const float smoothDist = currentDist_.Update(safeDist, (safeDist < currentDist_.value) ? 26.0f : 10.0f, dt);

    Vector3 camPos = MulAdd(pivot, armDir, smoothDist);
    if (terrainHeightFn) {
        const float minGround = terrainHeightFn(camPos.x, camPos.z) + CAMERA_GROUND_CLEAR;
        if (camPos.y < minGround) camPos.y = minGround;
    }

    camera_.target   = pivot;
    camera_.position = camPos;
    camera_.fovy     = CAMERA_FOV_DEG;
}

} // namespace ec
