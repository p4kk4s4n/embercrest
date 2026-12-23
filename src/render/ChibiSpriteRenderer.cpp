#include "render/ChibiSpriteRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include "raymath.h"
#include "rlgl.h"
#include "core/MathUtils.hpp"

namespace ec {

namespace {

const char* kHeroKeys[6] = {
    "hero_knight", "hero_duelist", "hero_ranger",
    "hero_arcanist", "hero_cleric", "hero_bard"
};

const char* kEnemyKeys[6] = {
    "enemy_scout", "enemy_marksman", "enemy_brute",
    "enemy_cultist", "enemy_outrider", "enemy_malakor"
};

const char* kNpcKeys[6] = {
    "npc_elder", "npc_blacksmith", "npc_cartographer",
    "npc_herbalist", "npc_guildmaster", "npc_dragonkeeper"
};

const char* kMountKeys[5] = {
    "mount_horse", "mount_horse_ridden",
    "mount_dragon_wild", "mount_dragon_tamed", "mount_dragon_ridden"
};

const char* kWeaponKeys[9] = {
    "weapon_broadsword", "weapon_greatsword", "weapon_sabers",
    "weapon_bow", "weapon_mace", "weapon_halberd",
    "weapon_staff", "weapon_lute", "weapon_hammer"
};

const char* kVfxKeys[6] = {
    "vfx_slash", "vfx_parry", "vfx_arcane",
    "vfx_heal", "vfx_drakefire", "vfx_telegraph"
};

constexpr const char* kHd2dSpriteVSBody = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;

uniform mat4 mvp;
uniform mat4 matModel;
uniform float uFlipX;

out vec2 fragTexCoord;
out vec3 fragWorldPos;

void main()
{
    vec2 uv = vertexTexCoord;
    if (uFlipX > 0.5)
    {
        uv.x = 1.0 - uv.x;
    }
    fragTexCoord = uv;
    fragWorldPos = (matModel * vec4(vertexPosition, 1.0)).xyz;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kHd2dSpriteFSBody = R"(
in vec2 fragTexCoord;
in vec3 fragWorldPos;

uniform sampler2D texture0;
uniform int uAlphaCutout;
uniform float uOpacity;
uniform vec3 sunDir;
uniform vec3 fogColor;
uniform float fogStart;
uniform float fogEnd;
uniform vec3 uFlashColor;
uniform float uFlashAmount;
uniform vec3 viewPos;

out vec4 finalColor;

void main()
{
    vec4 texColor = texture(texture0, fragTexCoord);
    if (uAlphaCutout != 0)
    {
        if (texColor.a < 0.5) discard;
    }
    else
    {
        if (texColor.a < 0.02) discard;
    }

    vec3 rgb = texColor.rgb;
    if (uAlphaCutout != 0)
    {
        // Warm painterly daylight tint that preserves painted sprite highlights & richness
        float sunHeight = clamp(sunDir.y, 0.0, 1.0);
        vec3 sunTint = mix(vec3(0.86, 0.80, 0.88), vec3(1.06, 1.02, 0.96), sunHeight);
        rgb *= sunTint;
    }

    // Hit-flash / Golden parry glint / Crimson unblockable telegraph
    rgb = mix(rgb, uFlashColor, clamp(uFlashAmount, 0.0, 1.0));

    // Atmospheric distance horizon fog matching 3D world
    float viewDist = length(viewPos - fragWorldPos);
    float fogFactor = clamp(smoothstep(fogStart, fogEnd, viewDist), 0.0, 0.72);
    if (uAlphaCutout != 0)
    {
        rgb = mix(rgb, fogColor, fogFactor);
    }

    float outA = (uAlphaCutout != 0) ? 1.0 : (texColor.a * uOpacity);
    finalColor = vec4(rgb, outA);
}
)";

} // namespace

bool ChibiSpriteRenderer::LoadSpriteFile(const std::string& key, const std::string& relPath) {
    if (!FileExists(relPath.c_str())) return false;
    Texture2D tex = LoadTexture(relPath.c_str());
    if (tex.id == 0) return false;
    GenTextureMipmaps(&tex);
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    textures_[key] = tex;
    return true;
}

const Texture2D* ChibiSpriteRenderer::FindTex(const std::string& key) const {
    const auto it = textures_.find(key);
    if (it == textures_.end() || it->second.id == 0) return nullptr;
    return &it->second;
}

void ChibiSpriteRenderer::BuildUnitQuad() {
    // Bottom-pivoted unit quad: x in [-0.5, 0.5], y in [0.0, 1.0], facing +Z
    Mesh m{};
    m.vertexCount   = 4;
    m.triangleCount = 2;
    m.vertices  = static_cast<float*>(MemAlloc(4 * 3 * sizeof(float)));
    m.texcoords = static_cast<float*>(MemAlloc(4 * 2 * sizeof(float)));
    m.normals   = static_cast<float*>(MemAlloc(4 * 3 * sizeof(float)));
    m.indices   = static_cast<unsigned short*>(MemAlloc(6 * sizeof(unsigned short)));

    const float v[12] = {
        -0.5f, 0.0f, 0.0f,
         0.5f, 0.0f, 0.0f,
         0.5f, 1.0f, 0.0f,
        -0.5f, 1.0f, 0.0f
    };
    const float uv[8] = {
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f
    };
    const float n[12] = {
        0.0f, 0.0f, 1.0f,
        0.0f, 0.0f, 1.0f,
        0.0f, 0.0f, 1.0f,
        0.0f, 0.0f, 1.0f
    };
    const unsigned short idx[6] = {0, 1, 2, 0, 2, 3};

    std::memcpy(m.vertices, v, sizeof(v));
    std::memcpy(m.texcoords, uv, sizeof(uv));
    std::memcpy(m.normals, n, sizeof(n));
    std::memcpy(m.indices, idx, sizeof(idx));
    UploadMesh(&m, false);
    unitQuad_ = m;

    // Flat horizontal quad for soft elliptical contact shadows (XZ plane, y=0)
    Mesh sm{};
    sm.vertexCount   = 4;
    sm.triangleCount = 2;
    sm.vertices  = static_cast<float*>(MemAlloc(4 * 3 * sizeof(float)));
    sm.texcoords = static_cast<float*>(MemAlloc(4 * 2 * sizeof(float)));
    sm.indices   = static_cast<unsigned short*>(MemAlloc(6 * sizeof(unsigned short)));
    const float sv[12] = {
        -0.5f, 0.0f,  0.5f,
         0.5f, 0.0f,  0.5f,
         0.5f, 0.0f, -0.5f,
        -0.5f, 0.0f, -0.5f
    };
    std::memcpy(sm.vertices, sv, sizeof(sv));
    std::memcpy(sm.texcoords, uv, sizeof(uv));
    std::memcpy(sm.indices, idx, sizeof(idx));
    UploadMesh(&sm, false);
    shadowQuad_ = sm;
}

void ChibiSpriteRenderer::BuildShadowTexture() {
    const int sz = 64;
    Image img = GenImageColor(sz, sz, BLANK);
    const float half = static_cast<float>(sz) * 0.5f;
    for (int y = 0; y < sz; ++y) {
        for (int x = 0; x < sz; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f - half) / half;
            const float dy = (static_cast<float>(y) + 0.5f - half) / half;
            const float r = std::sqrt(dx * dx + dy * dy);
            const float a = ClampF(1.0f - SmoothStep(0.18f, 0.96f, r), 0.0f, 1.0f);
            const unsigned char alpha = static_cast<unsigned char>(a * a * 128.0f);
            ImageDrawPixel(&img, x, y, Color{24, 20, 32, alpha});
        }
    }
    shadowTex_ = LoadTextureFromImage(img);
    SetTextureFilter(shadowTex_, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(shadowTex_, TEXTURE_WRAP_CLAMP);
    UnloadImage(img);
}

void ChibiSpriteRenderer::BuildShader() {
    const std::string vs = ShaderPipeline::PrependGLSLHeader(kHd2dSpriteVSBody, false);
    const std::string fs = ShaderPipeline::PrependGLSLHeader(kHd2dSpriteFSBody, true);
    spriteShader_ = LoadShaderFromMemory(vs.c_str(), fs.c_str());

    spriteShader_.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(spriteShader_, "matModel");
    spriteShader_.locs[SHADER_LOC_VECTOR_VIEW]  = GetShaderLocation(spriteShader_, "viewPos");

    locFlipX_       = GetShaderLocation(spriteShader_, "uFlipX");
    locAlphaCutout_ = GetShaderLocation(spriteShader_, "uAlphaCutout");
    locOpacity_     = GetShaderLocation(spriteShader_, "uOpacity");
    locSunDir_      = GetShaderLocation(spriteShader_, "sunDir");
    locFogColor_    = GetShaderLocation(spriteShader_, "fogColor");
    locFogStart_    = GetShaderLocation(spriteShader_, "fogStart");
    locFogEnd_      = GetShaderLocation(spriteShader_, "fogEnd");
    locFlashColor_  = GetShaderLocation(spriteShader_, "uFlashColor");
    locFlashAmount_ = GetShaderLocation(spriteShader_, "uFlashAmount");
}

bool ChibiSpriteRenderer::Init() {
    if (ready_) return true;
    BuildUnitQuad();
    BuildShadowTexture();
    BuildShader();

    for (const char* k : kHeroKeys)   LoadSpriteFile(k, std::string("assets/sprites/") + k + ".png");
    for (const char* k : kEnemyKeys)  LoadSpriteFile(k, std::string("assets/sprites/") + k + ".png");
    for (const char* k : kNpcKeys)    LoadSpriteFile(k, std::string("assets/sprites/") + k + ".png");
    for (const char* k : kMountKeys)  LoadSpriteFile(k, std::string("assets/sprites/") + k + ".png");
    for (const char* k : kWeaponKeys) LoadSpriteFile(k, std::string("assets/sprites/") + k + ".png");
    for (const char* k : kVfxKeys)    LoadSpriteFile(k, std::string("assets/sprites/") + k + ".png");

    ready_ = (spriteShader_.id > 0 && unitQuad_.vaoId > 0);
    return ready_;
}

void ChibiSpriteRenderer::Shutdown() {
    for (auto& kv : textures_) {
        if (kv.second.id > 0) UnloadTexture(kv.second);
    }
    textures_.clear();
    vfxList_.clear();
    if (shadowTex_.id > 0) { UnloadTexture(shadowTex_); shadowTex_ = {}; }
    if (unitQuad_.vertexCount > 0 || unitQuad_.vaoId > 0) { UnloadMesh(unitQuad_); unitQuad_ = {}; }
    if (shadowQuad_.vertexCount > 0 || shadowQuad_.vaoId > 0) { UnloadMesh(shadowQuad_); shadowQuad_ = {}; }
    if (spriteShader_.id > 0) { UnloadShader(spriteShader_); spriteShader_ = {}; }
    ready_ = false;
}

bool ChibiSpriteRenderer::HasHero(int classIdx) const {
    return classIdx >= 0 && classIdx < 6 && FindTex(kHeroKeys[classIdx]) != nullptr;
}
bool ChibiSpriteRenderer::HasEnemy(int tierIdx) const {
    return tierIdx >= 0 && tierIdx < 6 && FindTex(kEnemyKeys[tierIdx]) != nullptr;
}
bool ChibiSpriteRenderer::HasNpc(int archIdx) const {
    return archIdx >= 0 && archIdx < 6 && FindTex(kNpcKeys[archIdx]) != nullptr;
}
bool ChibiSpriteRenderer::HasMount(int mountSlotIdx) const {
    return mountSlotIdx >= 0 && mountSlotIdx < 5 && FindTex(kMountKeys[mountSlotIdx]) != nullptr;
}

const Texture2D* ChibiSpriteRenderer::GetHeroTexture(int classIdx) const {
    return (classIdx >= 0 && classIdx < 6) ? FindTex(kHeroKeys[classIdx]) : nullptr;
}
const Texture2D* ChibiSpriteRenderer::GetWeaponTexture(int weaponIdx) const {
    return (weaponIdx >= 0 && weaponIdx < 9) ? FindTex(kWeaponKeys[weaponIdx]) : nullptr;
}
const Texture2D* ChibiSpriteRenderer::GetVfxTexture(VfxSpriteKind kind) const {
    const int idx = static_cast<int>(kind);
    return (idx >= 0 && idx < 6) ? FindTex(kVfxKeys[idx]) : nullptr;
}

void ChibiSpriteRenderer::SetFrameUniforms(Vector3 sunDir, Vector3 fogColor, float fogStart, float fogEnd) {
    sunDir_   = SafeNormalize(sunDir, {SUN_DIR_X, SUN_DIR_Y, SUN_DIR_Z});
    fogColor_ = fogColor;
    fogStart_ = fogStart;
    fogEnd_   = fogEnd;
}

float ChibiSpriteRenderer::UpdateFlipState(SpriteFlipState& st, Vector3 moveVel, const Camera3D& cam, float dt) {
    const Vector3 fwd = SafeNormalize({cam.target.x - cam.position.x, 0.0f, cam.target.z - cam.position.z}, {0.0f, 0.0f, -1.0f});
    const Vector3 right = SafeNormalize(Vector3CrossProduct(fwd, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    const float lateral = Vector3DotProduct({moveVel.x, 0.0f, moveVel.z}, right);
    if (std::fabs(lateral) > 0.35f) {
        const bool wantRight = (lateral > 0.0f);
        if (wantRight != st.facingRight) {
            st.facingRight = wantRight;
            st.turnTimer = 0.08f; // Brief 0.08s paper-turn horizontal squash
        }
    }
    if (st.turnTimer > 0.0f) {
        st.turnTimer = std::max(0.0f, st.turnTimer - dt);
        const float p = st.turnTimer / 0.08f;
        return 0.25f + 0.75f * std::fabs(std::cos(p * kPi));
    }
    return 1.0f;
}

void ChibiSpriteRenderer::DrawBillboard(const Texture2D& tex,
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
                                        float opacity,
                                        bool drawShadow) const {
    if (!ready_ || tex.id == 0 || tex.height <= 0) return;

    const float aspect = static_cast<float>(tex.width) / static_cast<float>(tex.height);
    const float quadH = targetHeight * squashY;
    const float quadW = targetHeight * aspect * squashX;

    // 1. Soft elliptical ground contact shadow directly beneath feet
    if (drawShadow && shadowTex_.id > 0) {
        const float heightAbove = std::max(0.0f, worldFeetPos.y + hopY - groundY);
        const float shScale = ClampF(1.0f - heightAbove * 0.07f, 0.35f, 1.0f);
        const float shW = std::max(0.75f, targetHeight * aspect * 0.72f) * shScale;
        const float shD = shW * 0.56f;
        const Matrix sm = MatrixMultiply(MatrixScale(shW, 1.0f, shD),
                                         MatrixTranslate(worldFeetPos.x, groundY + 0.04f, worldFeetPos.z));
        Material smat = LoadMaterialDefault();
        smat.maps[MATERIAL_MAP_DIFFUSE].texture = shadowTex_;
        smat.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
        rlDisableDepthMask();
        DrawMesh(shadowQuad_, smat, sm);
        rlEnableDepthMask();
        smat.maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
        UnloadMaterial(smat);
    }

    // 2. Yaw-only camera-facing orientation so paper chibis stand upright
    const float camYaw = std::atan2(cam.position.x - worldFeetPos.x, cam.position.z - worldFeetPos.z);
    const Matrix scaleM = MatrixScale(quadW, quadH, 1.0f);
    const Matrix tiltM  = MatrixRotateZ(tiltRad);
    const Matrix yawM   = MatrixRotateY(camYaw);
    const Matrix transM = MatrixTranslate(worldFeetPos.x, worldFeetPos.y + hopY, worldFeetPos.z);
    const Matrix model  = MatrixMultiply(MatrixMultiply(MatrixMultiply(scaleM, tiltM), yawM), transM);

    const float flipVal = flipX ? 1.0f : 0.0f;
    const int cutVal = alphaCutout ? 1 : 0;
    const float sd[3] = {sunDir_.x, sunDir_.y, sunDir_.z};
    const float fc[3] = {fogColor_.x, fogColor_.y, fogColor_.z};
    const float flC[3] = {static_cast<float>(flashColor.r) / 255.0f,
                          static_cast<float>(flashColor.g) / 255.0f,
                          static_cast<float>(flashColor.b) / 255.0f};
    const float vp[3] = {cam.position.x, cam.position.y, cam.position.z};

    SetShaderValue(spriteShader_, locFlipX_, &flipVal, SHADER_UNIFORM_FLOAT);
    SetShaderValue(spriteShader_, locAlphaCutout_, &cutVal, SHADER_UNIFORM_INT);
    SetShaderValue(spriteShader_, locOpacity_, &opacity, SHADER_UNIFORM_FLOAT);
    SetShaderValue(spriteShader_, locSunDir_, sd, SHADER_UNIFORM_VEC3);
    SetShaderValue(spriteShader_, locFogColor_, fc, SHADER_UNIFORM_VEC3);
    SetShaderValue(spriteShader_, locFogStart_, &fogStart_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(spriteShader_, locFogEnd_, &fogEnd_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(spriteShader_, locFlashColor_, flC, SHADER_UNIFORM_VEC3);
    SetShaderValue(spriteShader_, locFlashAmount_, &flashAmount, SHADER_UNIFORM_FLOAT);
    SetShaderValue(spriteShader_, spriteShader_.locs[SHADER_LOC_VECTOR_VIEW], vp, SHADER_UNIFORM_VEC3);

    Material mat = LoadMaterialDefault();
    mat.shader = spriteShader_;
    mat.maps[MATERIAL_MAP_DIFFUSE].texture = tex;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;

    rlDisableBackfaceCulling();
    if (!alphaCutout) rlDisableDepthMask();
    DrawMesh(unitQuad_, mat, model);
    if (!alphaCutout) rlEnableDepthMask();
    rlEnableBackfaceCulling();

    mat.shader = Shader{};
    mat.maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
    UnloadMaterial(mat);
}

void ChibiSpriteRenderer::DrawHero(const Camera3D& cam,
                                   int classIdx,
                                   Vector3 worldFeetPos,
                                   float groundY,
                                   const ChibiRigState& rig,
                                   bool flipX,
                                   float squashX,
                                   float globalTime) const {
    const Texture2D* tex = GetHeroTexture(classIdx);
    if (!tex) return;

    float hopY = 0.0f;
    float sqY = 1.0f + std::sin(globalTime * 3.0f) * 0.018f;
    float sqX = squashX * (1.0f - std::sin(globalTime * 3.0f) * 0.014f);
    float tilt = 0.0f;
    float flashAmt = (rig.hitFlashTimer > 0.0f) ? ClampF(rig.hitFlashTimer * 4.0f, 0.0f, 0.72f) : 0.0f;
    Color flashCol = rig.hitFlashColor;
    Vector3 drawPos = worldFeetPos;

    if (rig.state == ChibiAnimState::Run) {
        const float wave = std::fabs(std::sin(rig.stateTime * 11.8f));
        hopY = wave * 0.24f * ClampF(rig.moveSpeedNorm, 0.2f, 1.0f);
        sqY = 0.94f + wave * 0.10f;
        sqX = squashX * (1.06f - wave * 0.08f);
        tilt = (flipX ? -1.0f : 1.0f) * 0.08f * ClampF(rig.moveSpeedNorm, 0.0f, 1.0f);
    } else if (rig.state == ChibiAnimState::ComboLight1 || rig.state == ChibiAnimState::ComboLight2 ||
               rig.state == ChibiAnimState::ComboLight3 || rig.state == ChibiAnimState::ComboHeavy ||
               rig.state == ChibiAnimState::Riposte) {
        tilt = (flipX ? 1.0f : -1.0f) * 0.16f;
        sqX = squashX * 1.10f;
        sqY = 0.94f;
    } else if (rig.state == ChibiAnimState::Parry) {
        flashCol = GOLD;
        flashAmt = std::max(flashAmt, 0.45f);
        tilt = (flipX ? -1.0f : 1.0f) * 0.10f;
    } else if (rig.state == ChibiAnimState::HitFlinch) {
        drawPos.x += std::sin(globalTime * 58.0f) * 0.12f;
        tilt = (flipX ? -1.0f : 1.0f) * 0.18f;
        flashCol = {255, 240, 232, 255};
        flashAmt = std::max(flashAmt, 0.55f);
    } else if (rig.state == ChibiAnimState::DodgeRoll) {
        tilt = (flipX ? -1.0f : 1.0f) * rig.stateTime * 14.0f;
        hopY = 0.28f;
    }

    DrawBillboard(*tex, cam, drawPos, 2.35f, groundY, flipX, sqX, sqY, tilt, hopY, flashCol, flashAmt, true, 1.0f, true);
}

void ChibiSpriteRenderer::DrawEnemy(const Camera3D& cam,
                                    int tierIdx,
                                    Vector3 worldFeetPos,
                                    float groundY,
                                    const ChibiRigState& rig,
                                    int telegraphKind,
                                    float scale,
                                    bool flipX,
                                    float squashX,
                                    float globalTime) const {
    if (tierIdx < 0 || tierIdx >= 6) return;
    const Texture2D* tex = FindTex(kEnemyKeys[tierIdx]);
    if (!tex) return;

    float hopY = 0.0f;
    float sqY = 1.0f + std::sin(globalTime * 2.6f + static_cast<float>(tierIdx)) * 0.02f;
    float sqX = squashX;
    float tilt = 0.0f;
    Vector3 drawPos = worldFeetPos;

    if (rig.state == ChibiAnimState::Run) {
        hopY = std::fabs(std::sin(rig.stateTime * 10.5f)) * 0.18f;
        tilt = (flipX ? -1.0f : 1.0f) * 0.06f;
    } else if (rig.state == ChibiAnimState::HitFlinch) {
        drawPos.x += std::sin(globalTime * 62.0f) * 0.14f;
    }

    Color flashCol = rig.hitFlashColor;
    float flashAmt = (rig.hitFlashTimer > 0.0f) ? 0.65f : 0.0f;
    if (telegraphKind == 1) {
        flashCol = {255, 206, 72, 255};
        flashAmt = std::max(flashAmt, 0.35f + 0.20f * std::sin(globalTime * 20.0f));
    } else if (telegraphKind == 2) {
        flashCol = {255, 58, 42, 255};
        flashAmt = std::max(flashAmt, 0.45f + 0.25f * std::sin(globalTime * 24.0f));
    }

    const float baseH = (tierIdx == 5) ? 3.55f : ((tierIdx == 4) ? 2.85f : 2.30f);
    DrawBillboard(*tex, cam, drawPos, baseH * scale, groundY, flipX, sqX, sqY, tilt, hopY, flashCol, flashAmt, true, 1.0f, true);
}

void ChibiSpriteRenderer::DrawNpc(const Camera3D& cam,
                                  int archIdx,
                                  Vector3 worldFeetPos,
                                  float groundY,
                                  bool flipX,
                                  float globalTime) const {
    if (archIdx < 0 || archIdx >= 6) return;
    const Texture2D* tex = FindTex(kNpcKeys[archIdx]);
    if (!tex) return;
    const float breath = std::sin(globalTime * 2.4f + static_cast<float>(archIdx) * 1.3f);
    DrawBillboard(*tex, cam, worldFeetPos, 2.25f, groundY, flipX,
                  1.0f - breath * 0.012f, 1.0f + breath * 0.018f, 0.0f, 0.0f, WHITE, 0.0f, true, 1.0f, true);
}

void ChibiSpriteRenderer::DrawMount(const Camera3D& cam,
                                    int mountSlotIdx,
                                    Vector3 worldFeetPos,
                                    float groundY,
                                    float targetHeight,
                                    bool flipX,
                                    float pitchRockRad,
                                    float bankTiltRad,
                                    float hopY,
                                    float globalTime) const {
    if (mountSlotIdx < 0 || mountSlotIdx >= 5) return;
    const Texture2D* tex = FindTex(kMountKeys[mountSlotIdx]);
    if (!tex) return;
    const float breath = std::sin(globalTime * 2.8f) * 0.015f;
    DrawBillboard(*tex, cam, worldFeetPos, targetHeight, groundY, flipX,
                  1.0f - breath, 1.0f + breath, pitchRockRad + bankTiltRad, hopY, WHITE, 0.0f, true, 1.0f, true);
}

void ChibiSpriteRenderer::SpawnVfx(VfxSpriteKind kind, Vector3 worldPos, float size, float duration,
                                   bool flipX, Color tint) {
    ActiveVfxBillboard v;
    v.kind = kind;
    v.pos = worldPos;
    v.size = size;
    v.maxAge = std::max(0.08f, duration);
    v.flipX = flipX;
    v.tint = tint;
    vfxList_.push_back(v);
}

void ChibiSpriteRenderer::UpdateVfx(float dt) {
    for (size_t i = 0; i < vfxList_.size();) {
        vfxList_[i].age += dt;
        if (vfxList_[i].age >= vfxList_[i].maxAge) {
            vfxList_.erase(vfxList_.begin() + static_cast<long>(i));
        } else {
            ++i;
        }
    }
}

void ChibiSpriteRenderer::RenderVfx(const Camera3D& cam) const {
    if (!ready_) return;
    for (const auto& v : vfxList_) {
        const Texture2D* tex = GetVfxTexture(v.kind);
        if (!tex) continue;
        const float p = ClampF(v.age / v.maxAge, 0.0f, 1.0f);
        const float sc = LerpF(0.72f, 1.24f, p);
        const float alpha = 1.0f - SmoothStep(0.35f, 1.0f, p);
        Vector3 feetPos = {v.pos.x, v.pos.y - v.size * sc * 0.5f, v.pos.z};
        DrawBillboard(*tex, cam, feetPos, v.size * sc, v.pos.y, v.flipX, 1.0f, 1.0f, 0.0f, 0.0f,
                      v.tint, 0.25f, false, alpha, false);
    }
}

} // namespace ec
