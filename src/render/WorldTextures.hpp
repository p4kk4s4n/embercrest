#pragma once

#include "raylib.h"

namespace ec {

// Generates 4 tileable 256x256 procedural 2D world textures entirely in C++ at startup
// (zero external files) so 3D terrain, roads, cottages & Stronghold match the painted chibi sprites.
class WorldTextures {
public:
    bool Init();
    void Shutdown();
    bool IsReady() const { return ready_; }

    const Texture2D& Grass() const      { return grassTex_; }
    const Texture2D& Cobble() const     { return cobbleTex_; }
    const Texture2D& Cottage() const    { return cottageTex_; }
    const Texture2D& Stronghold() const { return strongholdTex_; }

private:
    static Texture2D FinishTileTexture(Image img);

    bool ready_ = false;
    Texture2D grassTex_{};
    Texture2D cobbleTex_{};
    Texture2D cottageTex_{};
    Texture2D strongholdTex_{};
};

} // namespace ec
