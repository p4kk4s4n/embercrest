#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "raylib.h"
#include "core/Config.hpp"
#include "render/ChibiRig.hpp"
#include "render/ShaderPipeline.hpp"

namespace ec {

enum class VfxSpriteKind : uint8_t {
    Slash = 0,
    Parry,
    Arcane,
    Heal,
    Drakefire,
    Telegraph,
    Count
};

struct ActiveVfxBillboard {
    VfxSpriteKind kind = VfxSpriteKind::Slash;
    Vector3 pos{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    float maxAge = 0.35f;
    float size = 2.4f;
    bool flipX = false;
    Color tint = WHITE;
};

struct SpriteFlipState {
    bool facingRight = true;
    float turnTimer = 0.0f; // 0.08s paper-turn horizontal squash
};

// HD-2D "Paper Chibi" 3D billboard sprite renderer with dual-profile GLSL shader,
// alpha cutout depth writes, contact shadows, 2.5D procedural animation & graceful 3D fallback.
class ChibiSpriteRenderer {
public:
    bool Init();
    void Shutdown();
    bool IsReady() const { return ready_; }

    // Checks if a specific sprite texture loaded cleanly (used for graceful 3D rig fallback)
    bool HasHero(int classIdx) const;
    bool HasEnemy(int tierIdx) const;
    bool HasNpc(int archIdx) const;
    bool HasMount(int mountSlotIdx) const; // 0=horse,1=horse_ridden,2=dragon_wild,3=dragon_tamed,4=dragon_ridden

    const Texture2D* GetHeroTexture(int classIdx) const;
    const Texture2D* GetWeaponTexture(int weaponIdx) const;
    const Texture2D* GetVfxTexture(VfxSpriteKind kind) const;

    // Set shared per-frame lighting & fog uniforms
    void SetFrameUniforms(Vector3 sunDir, Vector3 fogColor, float fogStart, float fogEnd);

    // Draws a bottom-pivoted camera-yaw-aligned billboard sprite with optional hit/parry/telegraph flash
    void DrawBillboard(const Texture2D& tex,
                       const Camera3D& cam,
                       Vector3 worldFeetPos,
                       float targetHeight,
                       float groundY,
                       bool flipX,
                       float squashX,
                       float squashY,
                       float tiltRad,
                       float hopY,
                       Color flashColor,
                       float flashAmount,
                       bool alphaCutout,
                       float opacity = 1.0f,
                       bool drawShadow = true) const;

    void DrawHero(const Camera3D& cam,
                  int classIdx,
                  Vector3 worldFeetPos,
                  float groundY,
                  const ChibiRigState& rig,
                  bool flipX,
                  float squashX,
                  float globalTime) const;

    void DrawEnemy(const Camera3D& cam,
                   int tierIdx,
                   Vector3 worldFeetPos,
                   float groundY,
                   const ChibiRigState& rig,
                   int telegraphKind,
                   float scale,
                   bool flipX,
                   float squashX,
                   float globalTime) const;

    void DrawNpc(const Camera3D& cam,
                 int archIdx,
                 Vector3 worldFeetPos,
                 float groundY,
                 bool flipX,
                 float globalTime) const;

    void DrawMount(const Camera3D& cam,
                   int mountSlotIdx,
                   Vector3 worldFeetPos,
                   float groundY,
                   float targetHeight,
                   bool flipX,
                   float pitchRockRad,
                   float bankTiltRad,
                   float hopY,
                   float globalTime) const;

    // Trigger & update transient HD-2D VFX sprite bursts (slash, parry, arcane, heal, drakefire, telegraph)
    void SpawnVfx(VfxSpriteKind kind, Vector3 worldPos, float size = 2.6f, float duration = 0.34f,
                  bool flipX = false, Color tint = WHITE);
    void UpdateVfx(float dt);
    void RenderVfx(const Camera3D& cam) const;

    // Utility: compute 0.08s paper-turn squash factor from horizontal velocity relative to camera right
    static float UpdateFlipState(SpriteFlipState& st, Vector3 moveVel, const Camera3D& cam, float dt);

private:
    bool LoadSpriteFile(const std::string& key, const std::string& relPath);
    const Texture2D* FindTex(const std::string& key) const;
    void BuildUnitQuad();
    void BuildShadowTexture();
    void BuildShader();

    bool ready_ = false;
    Mesh unitQuad_{};
    Mesh shadowQuad_{};
    Texture2D shadowTex_{};
    Shader spriteShader_{};

    int locFlipX_       = -1;
    int locAlphaCutout_ = -1;
    int locOpacity_     = -1;
    int locSunDir_      = -1;
    int locFogColor_    = -1;
    int locFogStart_    = -1;
    int locFogEnd_      = -1;
    int locFlashColor_  = -1;
    int locFlashAmount_ = -1;

    Vector3 sunDir_{SUN_DIR_X, SUN_DIR_Y, SUN_DIR_Z};
    Vector3 fogColor_{FOG_R, FOG_G, FOG_B};
    float fogStart_ = FOG_START_DIST;
    float fogEnd_   = FOG_END_DIST;

    std::unordered_map<std::string, Texture2D> textures_;
    std::vector<ActiveVfxBillboard> vfxList_;
};

} // namespace ec
