#pragma once

#include <string>
#include "raylib.h"
#include "core/Config.hpp"
#include "render/ProceduralMesh.hpp"

namespace ec {

constexpr int MAX_POINT_LIGHTS = 4;

struct PointLight {
    Vector3 position{0.0f, 0.0f, 0.0f};
    Vector3 color{1.0f, 0.6f, 0.2f}; // RGB intensity
    float radius = 16.0f;
};

enum class RenderPass : uint8_t {
    Shadow = 0,
    Cel,
    Outline
};

class ShaderPipeline {
public:
    // Dual-profile GLSL preprocessor:
    //   Desktop (PLATFORM_DESKTOP): #version 330 core
    //   Web/Mobile (PLATFORM_WEB / PLATFORM_ANDROID): #version 300 es + highp precision
    static std::string PrependGLSLHeader(const std::string& body, bool isFragment);

    bool Init(int screenW, int screenH, GraphicsTier tier);
    void Shutdown();

    void ResizeTargets(int screenW, int screenH);
    void ApplyGraphicsTier(GraphicsTier tier);

    void BeginShadowPass(Vector3 focusTarget, Vector3 sunDir);
    void EndShadowPass();

    void BeginScenePass();
    void EndSceneAndPostProcess(Color clearBg, bool fxaaEnabled, bool bloomEnabled);

    void SetFrameUniforms(Vector3 viewPos, Vector3 sunDir, float timeSec);
    void SetPointLights(const PointLight* lights, int count);
    void SetFogColor(Vector3 fogRgb);
    void SetOutlineParams(Vector3 viewPos, float width, Color inkColor);
    void SetDebugView(int mode);
    int  GetDebugView() const { return debugView_; }
    static const char* DebugViewName(int mode);
    float LastFogStart() const { return lastFogStart_; }
    float LastFogEnd() const   { return lastFogEnd_; }

    void DrawMeshPart(RenderPass pass,
                      const Mesh& mesh,
                      const Matrix& transform,
                      Color tint = WHITE,
                      const MaterialSpec* uniformOverride = nullptr,
                      const Texture2D* textureOverride = nullptr,
                      bool isTerrain = false);

    // GPU-instanced draw for stylized foliage/props (uses instanceTransform attrib on Shadow & Cel passes)
    void DrawMeshInstancedPart(RenderPass pass,
                               const Mesh& mesh,
                               const Matrix* transforms,
                               int count,
                               Color tint = WHITE,
                               const MaterialSpec* uniformOverride = nullptr);

    const ThermalQualityConfig& Quality() const { return quality_; }
    const Texture2D& WhiteTex() const           { return whiteTex_; }
    const Shader& RibbonShader() const          { return ribbonShader_; }
    bool IsReady() const                        { return ready_; }

private:
    static RenderTexture2D CreateShadowDepthFBO(int resolution);
    static void UnloadShadowDepthFBO(RenderTexture2D& target);
    void RecreatePostTargets(int screenW, int screenH);

    bool ready_ = false;
    ThermalQualityConfig quality_{};
    int sceneW_ = DEFAULT_WINDOW_WIDTH;
    int sceneH_ = DEFAULT_WINDOW_HEIGHT;

    Texture2D whiteTex_{};
    RenderTexture2D shadowMap_{};
    RenderTexture2D sceneTarget_{};
    RenderTexture2D bloomTarget_{};
    Camera3D lightCam_{};
    Matrix lightVP_{};

    Shader celShader_{};
    Shader celInstancedShader_{};
    Shader outlineShader_{};
    Shader shadowShader_{};
    Shader shadowInstancedShader_{};
    Shader ribbonShader_{};
    Shader bloomExtractShader_{};
    Shader fxaaCompositeShader_{};

    // Cel shader uniform locations
    int locCelViewPos_       = -1;
    int locCelSunDir_        = -1;
    int locCelLightVP_       = -1;
    int locCelShadowMap_     = -1;
    int locCelShadowRes_     = -1;
    int locCelFogColor_      = -1;
    int locCelFogStart_      = -1;
    int locCelFogEnd_        = -1;
    int locCelUseOverride_   = -1;
    int locCelOverrideMat_   = -1;
    int locCelEmissive_      = -1;
    int locCelTime_          = -1;
    int locCelIsTerrain_     = -1;
    int locCelPointCount_    = -1;
    int locCelPointPos_      = -1;
    int locCelPointColor_    = -1;
    int locCelDebugView_     = -1;

    // Instanced Cel shader uniform locations
    int locInstViewPos_      = -1;
    int locInstSunDir_       = -1;
    int locInstLightVP_      = -1;
    int locInstShadowMap_    = -1;
    int locInstShadowRes_    = -1;
    int locInstFogColor_     = -1;
    int locInstFogStart_     = -1;
    int locInstFogEnd_       = -1;
    int locInstUseOverride_  = -1;
    int locInstOverrideMat_  = -1;
    int locInstEmissive_     = -1;
    int locInstTime_         = -1;
    int locInstIsTerrain_    = -1;
    int locInstPointCount_   = -1;
    int locInstPointPos_     = -1;
    int locInstPointColor_   = -1;
    int locInstDebugView_    = -1;
    Vector3 fogColor_{FOG_R, FOG_G, FOG_B};
    int   debugView_         = 0;
    float lastFogStart_      = FOG_START_DIST;
    float lastFogEnd_        = FOG_END_DIST;

    // Outline shader uniform locations
    int locOutlineViewPos_   = -1;
    int locOutlineWidth_     = -1;
    int locOutlineColor_     = -1;

    // Bloom & FXAA composite locations
    int locBloomThreshold_   = -1;
    int locCompResolution_   = -1;
    int locCompBloomMap_     = -1;
    int locCompBloomStrength_ = -1;
    int locCompFxaaEnabled_  = -1;

    // Persistent cached materials (eliminates per-draw LoadMaterialDefault/UnloadMaterial churn & log spam)
    Material celMat_{};
    Material celInstMat_{};
    Material outlineMat_{};
    Material shadowMat_{};
    Material shadowInstMat_{};
};

} // namespace ec
