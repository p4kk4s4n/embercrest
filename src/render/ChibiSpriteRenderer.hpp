#pragma once

#include <array>
#include "raylib.h"

namespace ec {

// Lightweight loader for the 6 tiny 128x128 HUD hero portrait icons (~0.2 MB total).
// 3D world characters, NPCs, enemies & mounts render via recolored procedural 3D rigs.
class ChibiSpriteRenderer {
public:
    bool Init();
    void Shutdown();
    bool IsReady() const { return ready_; }

    const Texture2D* GetHeroTexture(int classIdx) const;

private:
    bool ready_ = false;
    std::array<Texture2D, 6> heroPortraits_{};
};

} // namespace ec
