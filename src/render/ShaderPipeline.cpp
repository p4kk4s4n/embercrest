#include "render/ShaderPipeline.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include "rlgl.h"
#include "raymath.h"
#include "core/MathUtils.hpp"

namespace ec {

std::string ShaderPipeline::PrependGLSLHeader(const std::string& body, bool isFragment) {
#if defined(PLATFORM_WEB) || defined(PLATFORM_ANDROID)
    std::string header =
        "#version 300 es\n"
        "precision highp float;\n"
        "precision highp int;\n";
    if (isFragment) {
        header += "precision highp sampler2D;\n";
    }
    return header + body;
#else
    (void)isFragment;
    return std::string("#version 330 core\n") + body;
#endif
}

namespace {

constexpr const char* kChibiCelVSBody = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec2 vertexTexCoord02; // Per-vertex (metallic, roughness) material tag
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 lightVP;

out vec3 fragPosition;
out vec2 fragTexCoord;
out vec2 fragMatParams;
out vec3 fragNormal;
out vec4 fragColor;
out vec4 fragLightSpacePos;

void main()
{
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    fragPosition = worldPos.xyz;
    fragTexCoord = vertexTexCoord;
    fragMatParams = vertexTexCoord02;
    fragNormal = normalize((matNormal * vec4(vertexNormal, 0.0)).xyz);
    fragColor = vertexColor;
    fragLightSpacePos = lightVP * worldPos;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kChibiCelInstancedVSBody = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec2 vertexTexCoord02; // Per-vertex (metallic, roughness) material tag
in vec3 vertexNormal;
in vec4 vertexColor;
in mat4 instanceTransform;

uniform mat4 mvp;
uniform mat4 lightVP;

out vec3 fragPosition;
out vec2 fragTexCoord;
out vec2 fragMatParams;
out vec3 fragNormal;
out vec4 fragColor;
out vec4 fragLightSpacePos;

void main()
{
    vec4 worldPos = instanceTransform * vec4(vertexPosition, 1.0);
    fragPosition = worldPos.xyz;
    fragTexCoord = vertexTexCoord;
    fragMatParams = vertexTexCoord02;
    fragNormal = normalize(mat3(instanceTransform) * vertexNormal);
    fragColor = vertexColor;
    fragLightSpacePos = lightVP * worldPos;
    gl_Position = mvp * worldPos;
}
)";

constexpr const char* kChibiCelFSBody = R"(
in vec3 fragPosition;
in vec2 fragTexCoord;
in vec2 fragMatParams;
in vec3 fragNormal;
in vec4 fragColor;
in vec4 fragLightSpacePos;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform sampler2D shadowMap;

uniform vec3 viewPos;
uniform vec3 sunDir;
uniform float shadowRes;

uniform vec3 fogColor;
uniform float fogStart;
uniform float fogEnd;

uniform int uUseMatOverride;
uniform vec2 uOverrideMat; // x = metallic, y = roughness
uniform float uEmissive;
uniform float uTime;
uniform int uIsTerrain;

uniform int uPointLightCount;
uniform vec4 uPointLightPos[4];   // xyz = pos, w = radius
uniform vec3 uPointLightColor[4]; // rgb intensity
uniform int uDebugView;           // 0=Final,1=Albedo,2=LitNoFog,3=ShadowMask,4=FogFactor,5=Normals

out vec4 finalColor;

float TerrainHash(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float TerrainNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(TerrainHash(i + vec2(0.0, 0.0)), TerrainHash(i + vec2(1.0, 0.0)), u.x),
               mix(TerrainHash(i + vec2(0.0, 1.0)), TerrainHash(i + vec2(1.0, 1.0)), u.x), u.y);
}

float ComputeShadowPCF(vec4 lightSpacePos, vec3 normal, vec3 lDir)
{
    vec3 projCoords = lightSpacePos.xyz / max(lightSpacePos.w, 0.0001);
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0)
    {
        return 0.0;
    }

    float ndotl = max(dot(normal, lDir), 0.0);
    float bias = max(0.0028 * (1.0 - ndotl), 0.0006);
    float currentDepth = projCoords.z - bias;

    vec2 texelSize = vec2(1.0 / max(shadowRes, 1.0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(float(x), float(y)) * texelSize).r;
            shadow += (currentDepth > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

void main()
{
    vec4 texel = texture(texture0, fragTexCoord);
    vec4 baseSample = texel * fragColor * colDiffuse;
    if (baseSample.a < 0.05) discard;

    vec3 albedo = baseSample.rgb;
    vec3 N = normalize(fragNormal);
    vec3 V = normalize(viewPos - fragPosition);
    vec3 L = normalize(sunDir);

    // Per-pixel biome splatting for 4 km terrain (slope cliff rock, fine grain, volcanic cracks)
    float lavaCrackGlow = 0.0;
    if (uIsTerrain != 0)
    {
        float macroGrain = TerrainNoise(fragPosition.xz * 0.14);
        float microGrain = TerrainNoise(fragPosition.xz * 0.65);
        albedo *= (0.90 + 0.14 * macroGrain + 0.06 * microGrain);

        float distStronghold = length(fragPosition.xz - vec2(1350.0, -1350.0));
        float ashZone = 1.0 - smoothstep(260.0, 780.0, distStronghold);
        float slope = 1.0 - clamp(N.y, 0.0, 1.0);
        float rockMask = smoothstep(0.16, 0.36, slope + (macroGrain - 0.5) * 0.12);
        vec3 cliffColor = mix(vec3(0.45, 0.44, 0.42), vec3(0.17, 0.14, 0.16), ashZone);
        albedo = mix(albedo, cliffColor, rockMask * 0.85);

        if (ashZone > 0.15)
        {
            float nA = TerrainNoise(fragPosition.xz * 0.09 + vec2(3.1, -1.7));
            float nB = TerrainNoise(fragPosition.xz * 0.22 - vec2(5.4, 2.2));
            float crack = 1.0 - smoothstep(0.0, 0.055, abs(nA - nB));
            float pulse = 0.72 + 0.28 * sin(uTime * 2.6 + fragPosition.x * 0.05);
            lavaCrackGlow = crack * ashZone * smoothstep(0.08, 0.32, slope + 0.14) * pulse * 0.95;
        }
    }

    vec2 matMR = (uUseMatOverride != 0) ? uOverrideMat : fragMatParams;
    float metallic  = clamp(matMR.x, 0.0, 1.0);
    float roughness = clamp(matMR.y, 0.08, 1.0);

    // Smooth 3-band Half-Lambert cel shading (hue-preserving warm painterly daylight)
    float halfLambert = clamp(dot(N, L) * 0.5 + 0.5, 0.0, 1.0);
    float shadow = ComputeShadowPCF(fragLightSpacePos, N, L);
    float litFactor = halfLambert * (1.0 - shadow * 0.55);

    float bandMid  = smoothstep(0.28, 0.48, litFactor);
    float bandHigh = smoothstep(0.68, 0.85, litFactor);

    vec3 shadowTint = albedo * vec3(0.60, 0.56, 0.68);
    vec3 midTone    = albedo * vec3(0.98, 0.96, 0.94);
    vec3 sunTone    = albedo * vec3(1.12, 1.04, 0.92);
    vec3 celBase    = mix(shadowTint, midTone, bandMid);
    celBase         = mix(celBase, sunTone, bandHigh * 0.72);

    // Hemisphere ambient bounce (warm ground bounce -> cool sky fill)
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = albedo * mix(vec3(0.30, 0.34, 0.22), vec3(0.45, 0.55, 0.70), hemi);

    // Soft Blinn-Phong metallic specular highlight for armor, helms, flasks & blades
    vec3 H = normalize(L + V);
    float shininess = mix(12.0, 110.0, 1.0 - roughness);
    float specRaw = pow(max(dot(N, H), 0.0), shininess);
    float specSmooth = smoothstep(0.28, 0.58, specRaw);
    vec3 specTint = mix(vec3(1.0, 0.97, 0.90), albedo * 1.15, metallic);
    vec3 specColor = specTint * specSmooth * (0.16 + 0.90 * metallic) * (1.0 - shadow * 0.85);

    // Warm Schlick Fresnel rim lighting
    float fresnelBase = 1.0 - max(dot(N, V), 0.0);
    float rim = pow(clamp(fresnelBase, 0.0, 1.0), 3.0);
    float rimMask = smoothstep(0.36, 0.78, rim) * smoothstep(-0.25, 0.65, N.y + 0.35);
    vec3 rimLight = vec3(1.0, 0.87, 0.66) * rimMask * (0.36 + 0.28 * metallic);

    // Dynamic point lights (campfire hearth, Ashfang obsidian sigil, radiant orbs)
    vec3 pointAccum = vec3(0.0);
    int pCount = min(uPointLightCount, 4);
    for (int i = 0; i < 4; ++i)
    {
        if (i >= pCount) break;
        vec3 toLight = uPointLightPos[i].xyz - fragPosition;
        float dist = length(toLight);
        float radius = max(uPointLightPos[i].w, 0.5);
        if (dist < radius)
        {
            vec3 pL = toLight / max(dist, 0.001);
            float atten = 1.0 - clamp(dist / radius, 0.0, 1.0);
            atten = atten * atten;
            float pWrap = clamp(dot(N, pL) * 0.5 + 0.5, 0.0, 1.0);
            float pBand = smoothstep(0.14, 0.70, pWrap);
            float flicker = 0.94 + 0.06 * sin(uTime * 8.5 + float(i) * 2.13);
            pointAccum += albedo * uPointLightColor[i] * pBand * atten * flicker;
        }
    }

    vec3 litColor = celBase + ambient * 0.35 + specColor + rimLight + pointAccum + albedo * uEmissive;
    litColor += vec3(1.0, 0.36, 0.08) * lavaCrackGlow;

    // Gentle sparkle sheen on glossy metallic/glass surfaces
    float subtleSheen = 0.015 * metallic * sin(uTime * 2.0 + fragPosition.x * 1.8);
    litColor += vec3(subtleSheen);

    // Atmospheric distance horizon fog
    float viewDist = length(viewPos - fragPosition);
    float fogFactor = clamp(smoothstep(fogStart, fogEnd, viewDist), 0.0, 0.75);
    vec3 color = mix(litColor, fogColor, fogFactor);

    // Debug view modes [F11]
    if (uDebugView == 1) { finalColor = vec4(albedo, 1.0); return; }
    if (uDebugView == 2) { finalColor = vec4(clamp(litColor, 0.0, 1.6), 1.0); return; }
    if (uDebugView == 3) { finalColor = vec4(vec3(1.0 - shadow), 1.0); return; }
    if (uDebugView == 4) { finalColor = vec4(vec3(fogFactor), 1.0); return; }
    if (uDebugView == 5) { finalColor = vec4(N * 0.5 + 0.5, 1.0); return; }

    finalColor = vec4(clamp(color, 0.0, 1.6), 1.0);
}
)";

constexpr const char* kChibiOutlineVSBody = R"(
in vec3 vertexPosition;
in vec3 vertexNormal;

uniform mat4 mvp;
uniform mat4 matModel;
uniform vec3 viewPos;
uniform float uOutlineWidth;

void main()
{
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    float camDist = length(viewPos - worldPos.xyz);
    // Distance-scaled smooth-normal extrusion keeps silhouettes crisp close up & afar
    float scaledWidth = uOutlineWidth * clamp(camDist * 0.09, 0.55, 2.35);
    vec3 extruded = vertexPosition + normalize(vertexNormal) * scaledWidth;
    gl_Position = mvp * vec4(extruded, 1.0);
}
)";

constexpr const char* kChibiOutlineFSBody = R"(
uniform vec3 uOutlineColor;
out vec4 finalColor;

void main()
{
    finalColor = vec4(uOutlineColor, 1.0);
}
)";

constexpr const char* kShadowDepthVSBody = R"(
in vec3 vertexPosition;
uniform mat4 mvp;

void main()
{
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kShadowDepthInstancedVSBody = R"(
in vec3 vertexPosition;
in mat4 instanceTransform;
uniform mat4 mvp;

void main()
{
    vec4 worldPos = instanceTransform * vec4(vertexPosition, 1.0);
    gl_Position = mvp * worldPos;
}
)";

constexpr const char* kShadowDepthFSBody = R"(
out vec4 finalColor;

void main()
{
    finalColor = vec4(1.0);
}
)";

constexpr const char* kQuadVSBody = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;

uniform mat4 mvp;

out vec2 fragTexCoord;
out vec4 fragColor;

void main()
{
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kRibbonVSBody = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;

uniform mat4 mvp;

out vec2 fragTexCoord;
out vec4 fragColor;

void main()
{
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kRibbonFSBody = R"(
in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

out vec4 finalColor;

void main()
{
    vec4 tex = texture(texture0, fragTexCoord);
    float tipGlow = smoothstep(0.05, 0.95, fragTexCoord.y);
    float fadeTail = 1.0 - smoothstep(0.45, 1.0, fragTexCoord.x);
    vec4 c = tex * fragColor * colDiffuse;
    vec3 bright = c.rgb * (1.15 + tipGlow * 0.65);
    finalColor = vec4(bright, c.a * fadeTail);
}
)";

// Quarter-res bright-pass extraction + 5-tap soft Kawase glow for subtle chibi bloom
constexpr const char* kBloomExtractFSBody = R"(
in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform float uBloomThreshold;

out vec4 finalColor;

float Luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec2 stepUv = vec2(0.0045, 0.0045);
    vec3 c0 = texture(texture0, fragTexCoord).rgb;
    vec3 c1 = texture(texture0, fragTexCoord + vec2( stepUv.x,  stepUv.y)).rgb;
    vec3 c2 = texture(texture0, fragTexCoord + vec2(-stepUv.x,  stepUv.y)).rgb;
    vec3 c3 = texture(texture0, fragTexCoord + vec2( stepUv.x, -stepUv.y)).rgb;
    vec3 c4 = texture(texture0, fragTexCoord + vec2(-stepUv.x, -stepUv.y)).rgb;
    vec3 avg = (c0 * 2.0 + c1 + c2 + c3 + c4) / 6.0;

    float bright = smoothstep(uBloomThreshold, uBloomThreshold + 0.35, Luma(avg));
    finalColor = vec4(avg * bright, 1.0) * fragColor;
}
)";

// FXAA 3.11 edge smoothing + subtle bloom composite
constexpr const char* kFxaaCompositeFSBody = R"(
in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform sampler2D bloomMap;
uniform vec2 uResolution;
uniform float uBloomStrength;
uniform int uFxaaEnabled;

out vec4 finalColor;

float Luma(vec3 rgb)
{
    return dot(rgb, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec2 uv = fragTexCoord;
    vec3 result;

    if (uFxaaEnabled != 0)
    {
        vec2 invRes = 1.0 / max(uResolution, vec2(1.0));
        vec3 rgbM  = texture(texture0, uv).rgb;
        vec3 rgbNW = texture(texture0, uv + vec2(-1.0, -1.0) * invRes).rgb;
        vec3 rgbNE = texture(texture0, uv + vec2( 1.0, -1.0) * invRes).rgb;
        vec3 rgbSW = texture(texture0, uv + vec2(-1.0,  1.0) * invRes).rgb;
        vec3 rgbSE = texture(texture0, uv + vec2( 1.0,  1.0) * invRes).rgb;

        float lumaM  = Luma(rgbM);
        float lumaNW = Luma(rgbNW);
        float lumaNE = Luma(rgbNE);
        float lumaSW = Luma(rgbSW);
        float lumaSE = Luma(rgbSE);

        float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
        float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
        float lumaRange = lumaMax - lumaMin;

        if (lumaRange < max(0.0312, lumaMax * 0.10))
        {
            result = rgbM;
        }
        else
        {
            vec2 dir;
            dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
            dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

            float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.03125, 1.0 / 128.0);
            float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
            dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * invRes;

            vec3 rgbA = 0.5 * (
                texture(texture0, uv + dir * (1.0 / 3.0 - 0.5)).rgb +
                texture(texture0, uv + dir * (2.0 / 3.0 - 0.5)).rgb
            );
            vec3 rgbB = rgbA * 0.5 + 0.25 * (
                texture(texture0, uv + dir * -0.5).rgb +
                texture(texture0, uv + dir *  0.5).rgb
            );

            float lumaB = Luma(rgbB);
            result = (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
        }
    }
    else
    {
        result = texture(texture0, uv).rgb;
    }

    if (uBloomStrength > 0.001)
    {
        vec3 bloom = texture(bloomMap, uv).rgb;
        result += bloom * uBloomStrength;
    }

    // ACES fitted tonemap + warm painterly daylight grade
    result *= 1.05;
    result = (result * (2.51 * result + vec3(0.03))) / (result * (2.43 * result + vec3(0.59)) + vec3(0.14));
    result = clamp(result, 0.0, 1.0);

    // Saturation +15% around luma
    float gradedLuma = Luma(result);
    result = mix(vec3(gradedLuma), result, 1.15);

    // Mild contrast S-curve (25% blend)
    vec3 clamped = clamp(result, 0.0, 1.0);
    vec3 sCurve = clamped * clamped * (vec3(3.0) - 2.0 * clamped);
    result = mix(clamped, sCurve, 0.25);

    // Subtle warm vignette (darken edges up to 18% with slight amber tint)
    vec2 centered = uv - vec2(0.5);
    float vig = clamp(dot(centered, centered) * 1.65, 0.0, 1.0);
    result *= mix(vec3(1.0), vec3(0.86, 0.82, 0.76), vig * 0.65);
    result *= (1.0 - vig * 0.18);

    finalColor = vec4(clamp(result, 0.0, 1.0), 1.0);
}
)";

} // namespace

RenderTexture2D ShaderPipeline::CreateShadowDepthFBO(int resolution) {
    RenderTexture2D target{};
    target.id = rlLoadFramebuffer(); // raylib 5.5: 0-arg rlLoadFramebuffer()
    if (target.id == 0) return target;

    rlEnableFramebuffer(target.id);
    target.texture.width  = resolution;
    target.texture.height = resolution;

    target.depth.id      = rlLoadTextureDepth(resolution, resolution, false);
    target.depth.width   = resolution;
    target.depth.height  = resolution;
    target.depth.format  = 19; // DEPTH_COMPONENT_24BIT
    target.depth.mipmaps = 1;

    rlTextureParameters(target.depth.id, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP);
    rlTextureParameters(target.depth.id, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);
    rlTextureParameters(target.depth.id, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_NEAREST);
    rlTextureParameters(target.depth.id, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_NEAREST);

    rlFramebufferAttach(target.id, target.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    rlFramebufferComplete(target.id);
    rlDisableFramebuffer();
    return target;
}

void ShaderPipeline::UnloadShadowDepthFBO(RenderTexture2D& target) {
    if (target.id > 0) {
        if (target.depth.id > 0) rlUnloadTexture(target.depth.id);
        rlUnloadFramebuffer(target.id);
    }
    target = {};
}

void ShaderPipeline::RecreatePostTargets(int screenW, int screenH) {
    if (sceneTarget_.id > 0) UnloadRenderTexture(sceneTarget_);
    if (bloomTarget_.id > 0) UnloadRenderTexture(bloomTarget_);

    sceneW_ = (screenW > 16) ? screenW : DEFAULT_WINDOW_WIDTH;
    sceneH_ = (screenH > 16) ? screenH : DEFAULT_WINDOW_HEIGHT;

    sceneTarget_ = LoadRenderTexture(sceneW_, sceneH_);
    SetTextureFilter(sceneTarget_.texture, TEXTURE_FILTER_BILINEAR);

    const int bw = std::max(16, sceneW_ / 4);
    const int bh = std::max(16, sceneH_ / 4);
    bloomTarget_ = LoadRenderTexture(bw, bh);
    SetTextureFilter(bloomTarget_.texture, TEXTURE_FILTER_BILINEAR);
}

bool ShaderPipeline::Init(int screenW, int screenH, GraphicsTier tier) {
    quality_ = GetQualityConfig(tier);
    whiteTex_ = ProceduralMesh::CreateWhitePixelTexture();

    const std::string celVS     = PrependGLSLHeader(kChibiCelVSBody, false);
    const std::string celInstVS = PrependGLSLHeader(kChibiCelInstancedVSBody, false);
    const std::string celFS     = PrependGLSLHeader(kChibiCelFSBody, true);
    const std::string outVS     = PrependGLSLHeader(kChibiOutlineVSBody, false);
    const std::string outFS     = PrependGLSLHeader(kChibiOutlineFSBody, true);
    const std::string shdVS     = PrependGLSLHeader(kShadowDepthVSBody, false);
    const std::string shdInstVS = PrependGLSLHeader(kShadowDepthInstancedVSBody, false);
    const std::string shdFS     = PrependGLSLHeader(kShadowDepthFSBody, true);
    const std::string ribVS     = PrependGLSLHeader(kRibbonVSBody, false);
    const std::string ribFS     = PrependGLSLHeader(kRibbonFSBody, true);
    const std::string quadVS    = PrependGLSLHeader(kQuadVSBody, false);
    const std::string bloomFS   = PrependGLSLHeader(kBloomExtractFSBody, true);
    const std::string compFS    = PrependGLSLHeader(kFxaaCompositeFSBody, true);

    celShader_             = LoadShaderFromMemory(celVS.c_str(), celFS.c_str());
    celInstancedShader_    = LoadShaderFromMemory(celInstVS.c_str(), celFS.c_str());
    outlineShader_         = LoadShaderFromMemory(outVS.c_str(), outFS.c_str());
    shadowShader_          = LoadShaderFromMemory(shdVS.c_str(), shdFS.c_str());
    shadowInstancedShader_ = LoadShaderFromMemory(shdInstVS.c_str(), shdFS.c_str());
    ribbonShader_          = LoadShaderFromMemory(ribVS.c_str(), ribFS.c_str());
    bloomExtractShader_    = LoadShaderFromMemory(quadVS.c_str(), bloomFS.c_str());
    fxaaCompositeShader_   = LoadShaderFromMemory(quadVS.c_str(), compFS.c_str());

    // Bind standard raylib matrix/view/material attribute locations
    celShader_.locs[SHADER_LOC_MATRIX_MODEL]       = GetShaderLocation(celShader_, "matModel");
    celShader_.locs[SHADER_LOC_MATRIX_NORMAL]      = GetShaderLocation(celShader_, "matNormal");
    celShader_.locs[SHADER_LOC_VECTOR_VIEW]        = GetShaderLocation(celShader_, "viewPos");
    celShader_.locs[SHADER_LOC_VERTEX_TEXCOORD02]  = GetShaderLocationAttrib(celShader_, "vertexTexCoord02");

    // Instanced shaders: bind raylib's DrawMeshInstanced matrix attribute
    celInstancedShader_.locs[SHADER_LOC_MATRIX_MVP]       = GetShaderLocation(celInstancedShader_, "mvp");
    celInstancedShader_.locs[SHADER_LOC_MATRIX_MODEL]     = GetShaderLocationAttrib(celInstancedShader_, "instanceTransform");
    celInstancedShader_.locs[SHADER_LOC_VECTOR_VIEW]      = GetShaderLocation(celInstancedShader_, "viewPos");
    celInstancedShader_.locs[SHADER_LOC_VERTEX_TEXCOORD02] = GetShaderLocationAttrib(celInstancedShader_, "vertexTexCoord02");

    shadowInstancedShader_.locs[SHADER_LOC_MATRIX_MVP]    = GetShaderLocation(shadowInstancedShader_, "mvp");
    shadowInstancedShader_.locs[SHADER_LOC_MATRIX_MODEL]  = GetShaderLocationAttrib(shadowInstancedShader_, "instanceTransform");

    outlineShader_.locs[SHADER_LOC_MATRIX_MODEL]   = GetShaderLocation(outlineShader_, "matModel");
    outlineShader_.locs[SHADER_LOC_VECTOR_VIEW]    = GetShaderLocation(outlineShader_, "viewPos");

    locCelViewPos_     = GetShaderLocation(celShader_, "viewPos");
    locCelSunDir_      = GetShaderLocation(celShader_, "sunDir");
    locCelLightVP_     = GetShaderLocation(celShader_, "lightVP");
    locCelShadowMap_   = GetShaderLocation(celShader_, "shadowMap");
    locCelShadowRes_   = GetShaderLocation(celShader_, "shadowRes");
    locCelFogColor_    = GetShaderLocation(celShader_, "fogColor");
    locCelFogStart_    = GetShaderLocation(celShader_, "fogStart");
    locCelFogEnd_      = GetShaderLocation(celShader_, "fogEnd");
    locCelUseOverride_ = GetShaderLocation(celShader_, "uUseMatOverride");
    locCelOverrideMat_ = GetShaderLocation(celShader_, "uOverrideMat");
    locCelEmissive_    = GetShaderLocation(celShader_, "uEmissive");
    locCelTime_        = GetShaderLocation(celShader_, "uTime");
    locCelIsTerrain_   = GetShaderLocation(celShader_, "uIsTerrain");
    locCelPointCount_  = GetShaderLocation(celShader_, "uPointLightCount");
    locCelPointPos_    = GetShaderLocation(celShader_, "uPointLightPos");
    locCelPointColor_  = GetShaderLocation(celShader_, "uPointLightColor");
    locCelDebugView_   = GetShaderLocation(celShader_, "uDebugView");

    locInstViewPos_     = GetShaderLocation(celInstancedShader_, "viewPos");
    locInstSunDir_      = GetShaderLocation(celInstancedShader_, "sunDir");
    locInstLightVP_     = GetShaderLocation(celInstancedShader_, "lightVP");
    locInstShadowMap_   = GetShaderLocation(celInstancedShader_, "shadowMap");
    locInstShadowRes_   = GetShaderLocation(celInstancedShader_, "shadowRes");
    locInstFogColor_    = GetShaderLocation(celInstancedShader_, "fogColor");
    locInstFogStart_    = GetShaderLocation(celInstancedShader_, "fogStart");
    locInstFogEnd_      = GetShaderLocation(celInstancedShader_, "fogEnd");
    locInstUseOverride_ = GetShaderLocation(celInstancedShader_, "uUseMatOverride");
    locInstOverrideMat_ = GetShaderLocation(celInstancedShader_, "uOverrideMat");
    locInstEmissive_    = GetShaderLocation(celInstancedShader_, "uEmissive");
    locInstTime_        = GetShaderLocation(celInstancedShader_, "uTime");
    locInstIsTerrain_   = GetShaderLocation(celInstancedShader_, "uIsTerrain");
    locInstPointCount_  = GetShaderLocation(celInstancedShader_, "uPointLightCount");
    locInstPointPos_    = GetShaderLocation(celInstancedShader_, "uPointLightPos");
    locInstPointColor_  = GetShaderLocation(celInstancedShader_, "uPointLightColor");
    locInstDebugView_   = GetShaderLocation(celInstancedShader_, "uDebugView");

    locOutlineViewPos_ = GetShaderLocation(outlineShader_, "viewPos");
    locOutlineWidth_   = GetShaderLocation(outlineShader_, "uOutlineWidth");
    locOutlineColor_   = GetShaderLocation(outlineShader_, "uOutlineColor");

    locBloomThreshold_    = GetShaderLocation(bloomExtractShader_, "uBloomThreshold");
    locCompResolution_    = GetShaderLocation(fxaaCompositeShader_, "uResolution");
    locCompBloomMap_      = GetShaderLocation(fxaaCompositeShader_, "bloomMap");
    locCompBloomStrength_ = GetShaderLocation(fxaaCompositeShader_, "uBloomStrength");
    locCompFxaaEnabled_   = GetShaderLocation(fxaaCompositeShader_, "uFxaaEnabled");

    const float thresh = 0.88f;
    SetShaderValue(bloomExtractShader_, locBloomThreshold_, &thresh, SHADER_UNIFORM_FLOAT);

    shadowMap_ = CreateShadowDepthFBO(quality_.shadowResolution);
    const float shdRes = static_cast<float>(quality_.shadowResolution);
    SetShaderValue(celShader_, locCelShadowRes_, &shdRes, SHADER_UNIFORM_FLOAT);
    SetShaderValue(celInstancedShader_, locInstShadowRes_, &shdRes, SHADER_UNIFORM_FLOAT);

    RecreatePostTargets(screenW, screenH);
    lightVP_ = MatrixIdentity();

    // Allocate persistent cached materials once (no per-draw heap/log churn!)
    auto makeMat = [&](const Shader& sh) {
        Material m = LoadMaterialDefault();
        m.shader = sh;
        m.maps[MATERIAL_MAP_DIFFUSE].texture = whiteTex_;
        m.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
        return m;
    };
    celMat_        = makeMat(celShader_);
    celInstMat_    = makeMat(celInstancedShader_);
    outlineMat_    = makeMat(outlineShader_);
    shadowMat_     = makeMat(shadowShader_);
    shadowInstMat_ = makeMat(shadowInstancedShader_);

    ready_ = (celShader_.id > 0 && celInstancedShader_.id > 0 &&
              outlineShader_.id > 0 && shadowShader_.id > 0 && shadowInstancedShader_.id > 0 &&
              ribbonShader_.id > 0 && bloomExtractShader_.id > 0 && fxaaCompositeShader_.id > 0 &&
              shadowMap_.id > 0 && sceneTarget_.id > 0 && bloomTarget_.id > 0);
    return ready_;
}

void ShaderPipeline::Shutdown() {
    if (!ready_) return;
    auto freeCachedMat = [](Material& m) {
        if (m.maps) {
            m.shader = Shader{};
            m.maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
            UnloadMaterial(m);
        }
        m = {};
    };
    freeCachedMat(celMat_);
    freeCachedMat(celInstMat_);
    freeCachedMat(outlineMat_);
    freeCachedMat(shadowMat_);
    freeCachedMat(shadowInstMat_);

    UnloadShadowDepthFBO(shadowMap_);
    if (sceneTarget_.id > 0) UnloadRenderTexture(sceneTarget_);
    if (bloomTarget_.id > 0) UnloadRenderTexture(bloomTarget_);
    UnloadTexture(whiteTex_);
    UnloadShader(celShader_);
    UnloadShader(celInstancedShader_);
    UnloadShader(outlineShader_);
    UnloadShader(shadowShader_);
    UnloadShader(shadowInstancedShader_);
    UnloadShader(ribbonShader_);
    UnloadShader(bloomExtractShader_);
    UnloadShader(fxaaCompositeShader_);
    ready_ = false;
}

void ShaderPipeline::ResizeTargets(int screenW, int screenH) {
    if (!ready_) return;
    const int w = (screenW > 16) ? screenW : 16;
    const int h = (screenH > 16) ? screenH : 16;
    if (w == sceneW_ && h == sceneH_) return;
    RecreatePostTargets(w, h);
}

void ShaderPipeline::ApplyGraphicsTier(GraphicsTier tier) {
    const ThermalQualityConfig next = GetQualityConfig(tier);
    if (next.shadowResolution != quality_.shadowResolution) {
        UnloadShadowDepthFBO(shadowMap_);
        shadowMap_ = CreateShadowDepthFBO(next.shadowResolution);
        const float resF = static_cast<float>(next.shadowResolution);
        SetShaderValue(celShader_, locCelShadowRes_, &resF, SHADER_UNIFORM_FLOAT);
        SetShaderValue(celInstancedShader_, locInstShadowRes_, &resF, SHADER_UNIFORM_FLOAT);
    }
    quality_ = next;
}

void ShaderPipeline::BeginShadowPass(Vector3 focusTarget, Vector3 sunDir) {
    const Vector3 sunN = SafeNormalize(sunDir, {SUN_DIR_X, SUN_DIR_Y, SUN_DIR_Z});
    const float worldUnitsPerTexel = (SHADOW_ORTHO_HALF * 2.0f) / static_cast<float>(quality_.shadowResolution);
    const Vector3 snapped = {
        std::floor(focusTarget.x / worldUnitsPerTexel) * worldUnitsPerTexel,
        std::floor(focusTarget.y / worldUnitsPerTexel) * worldUnitsPerTexel,
        std::floor(focusTarget.z / worldUnitsPerTexel) * worldUnitsPerTexel
    };

    lightCam_.position   = MulAdd(snapped, sunN, 70.0f);
    lightCam_.target     = snapped;
    lightCam_.up         = {0.0f, 1.0f, 0.0f};
    lightCam_.fovy       = SHADOW_ORTHO_HALF * 2.0f;
    lightCam_.projection = CAMERA_ORTHOGRAPHIC;

    BeginTextureMode(shadowMap_);
    ClearBackground(WHITE);
    BeginMode3D(lightCam_);
    lightVP_ = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
}

void ShaderPipeline::EndShadowPass() {
    EndMode3D();
    EndTextureMode();
}

void ShaderPipeline::BeginScenePass() {
    BeginTextureMode(sceneTarget_);
}

void ShaderPipeline::EndSceneAndPostProcess(Color clearBg, bool fxaaEnabled, bool bloomEnabled) {
    EndTextureMode();

    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const Rectangle sceneSrc = {0.0f, 0.0f,
                                static_cast<float>(sceneTarget_.texture.width),
                                -static_cast<float>(sceneTarget_.texture.height)};

    // Pass A: Quarter-resolution bright-pass bloom extraction
    if (bloomEnabled && ready_) {
        BeginTextureMode(bloomTarget_);
        ClearBackground(BLACK);
        BeginShaderMode(bloomExtractShader_);
        DrawTexturePro(sceneTarget_.texture, sceneSrc,
                       {0.0f, 0.0f, static_cast<float>(bloomTarget_.texture.width), static_cast<float>(bloomTarget_.texture.height)},
                       {0.0f, 0.0f}, 0.0f, WHITE);
        EndShaderMode();
        EndTextureMode();
    }

    // Pass B: Fullscreen FXAA 3.11 edge smoothing + subtle bloom + ACES grade (opaque blit)
    ClearBackground(clearBg);
    rlDisableColorBlend();
    if (ready_) {
        const float res[2] = {static_cast<float>(sceneTarget_.texture.width),
                              static_cast<float>(sceneTarget_.texture.height)};
        const float bloomStr = bloomEnabled ? quality_.bloomIntensity : 0.0f;
        const int fxaaFlag   = fxaaEnabled ? 1 : 0;

        SetShaderValue(fxaaCompositeShader_, locCompResolution_, res, SHADER_UNIFORM_VEC2);
        SetShaderValue(fxaaCompositeShader_, locCompBloomStrength_, &bloomStr, SHADER_UNIFORM_FLOAT);
        SetShaderValue(fxaaCompositeShader_, locCompFxaaEnabled_, &fxaaFlag, SHADER_UNIFORM_INT);

        BeginShaderMode(fxaaCompositeShader_);
        SetShaderValueTexture(fxaaCompositeShader_, locCompBloomMap_, bloomTarget_.texture);
        DrawTexturePro(sceneTarget_.texture, sceneSrc,
                       {0.0f, 0.0f, static_cast<float>(sw), static_cast<float>(sh)},
                       {0.0f, 0.0f}, 0.0f, WHITE);
        EndShaderMode();
    } else {
        DrawTexturePro(sceneTarget_.texture, sceneSrc,
                       {0.0f, 0.0f, static_cast<float>(sw), static_cast<float>(sh)},
                       {0.0f, 0.0f}, 0.0f, WHITE);
        rlDrawRenderBatchActive();
    }
    rlEnableColorBlend();
}

void ShaderPipeline::SetFrameUniforms(Vector3 viewPos, Vector3 sunDir, float timeSec) {
    if (!ready_) return;
    const Vector3 sunN = SafeNormalize(sunDir, {SUN_DIR_X, SUN_DIR_Y, SUN_DIR_Z});
    const float vp[3]  = {viewPos.x, viewPos.y, viewPos.z};
    const float sd[3]  = {sunN.x, sunN.y, sunN.z};
    const float fc[3]  = {fogColor_.x, fogColor_.y, fogColor_.z};
    const float fogE   = std::max(FOG_END_DIST, quality_.drawDistance);
    const float fogS   = FOG_START_DIST;
    lastFogStart_ = fogS;
    lastFogEnd_   = fogE;

    SetShaderValue(celShader_, locCelViewPos_, vp, SHADER_UNIFORM_VEC3);
    SetShaderValue(celShader_, locCelSunDir_, sd, SHADER_UNIFORM_VEC3);
    SetShaderValueMatrix(celShader_, locCelLightVP_, lightVP_);
    SetShaderValue(celShader_, locCelFogColor_, fc, SHADER_UNIFORM_VEC3);
    SetShaderValue(celShader_, locCelFogStart_, &fogS, SHADER_UNIFORM_FLOAT);
    SetShaderValue(celShader_, locCelFogEnd_, &fogE, SHADER_UNIFORM_FLOAT);
    SetShaderValue(celShader_, locCelTime_, &timeSec, SHADER_UNIFORM_FLOAT);
    SetShaderValue(celShader_, locCelDebugView_, &debugView_, SHADER_UNIFORM_INT);

    SetShaderValue(celInstancedShader_, locInstViewPos_, vp, SHADER_UNIFORM_VEC3);
    SetShaderValue(celInstancedShader_, locInstSunDir_, sd, SHADER_UNIFORM_VEC3);
    SetShaderValueMatrix(celInstancedShader_, locInstLightVP_, lightVP_);
    SetShaderValue(celInstancedShader_, locInstFogColor_, fc, SHADER_UNIFORM_VEC3);
    SetShaderValue(celInstancedShader_, locInstFogStart_, &fogS, SHADER_UNIFORM_FLOAT);
    SetShaderValue(celInstancedShader_, locInstFogEnd_, &fogE, SHADER_UNIFORM_FLOAT);
    SetShaderValue(celInstancedShader_, locInstTime_, &timeSec, SHADER_UNIFORM_FLOAT);
    SetShaderValue(celInstancedShader_, locInstDebugView_, &debugView_, SHADER_UNIFORM_INT);

    // Bind shadow depth texture on slot 10 (keeps default material slots 0..9 free)
    if (shadowMap_.depth.id > 0) {
        const int slot = 10;
        if (locCelShadowMap_ >= 0) {
            rlEnableShader(celShader_.id);
            rlActiveTextureSlot(slot);
            rlEnableTexture(shadowMap_.depth.id);
            rlSetUniform(locCelShadowMap_, &slot, SHADER_UNIFORM_INT, 1);
            rlActiveTextureSlot(0);
        }
        if (locInstShadowMap_ >= 0) {
            rlEnableShader(celInstancedShader_.id);
            rlActiveTextureSlot(slot);
            rlEnableTexture(shadowMap_.depth.id);
            rlSetUniform(locInstShadowMap_, &slot, SHADER_UNIFORM_INT, 1);
            rlActiveTextureSlot(0);
        }
    }
}

void ShaderPipeline::SetPointLights(const PointLight* lights, int count) {
    if (!ready_) return;
    const int n = std::clamp(count, 0, MAX_POINT_LIGHTS);
    std::array<float, MAX_POINT_LIGHTS * 4> posArr{};
    std::array<float, MAX_POINT_LIGHTS * 3> colArr{};
    for (int i = 0; i < n; ++i) {
        posArr[static_cast<size_t>(i * 4 + 0)] = lights[i].position.x;
        posArr[static_cast<size_t>(i * 4 + 1)] = lights[i].position.y;
        posArr[static_cast<size_t>(i * 4 + 2)] = lights[i].position.z;
        posArr[static_cast<size_t>(i * 4 + 3)] = lights[i].radius;
        colArr[static_cast<size_t>(i * 3 + 0)] = lights[i].color.x;
        colArr[static_cast<size_t>(i * 3 + 1)] = lights[i].color.y;
        colArr[static_cast<size_t>(i * 3 + 2)] = lights[i].color.z;
    }
    SetShaderValue(celShader_, locCelPointCount_, &n, SHADER_UNIFORM_INT);
    SetShaderValueV(celShader_, locCelPointPos_, posArr.data(), SHADER_UNIFORM_VEC4, MAX_POINT_LIGHTS);
    SetShaderValueV(celShader_, locCelPointColor_, colArr.data(), SHADER_UNIFORM_VEC3, MAX_POINT_LIGHTS);
    SetShaderValue(celInstancedShader_, locInstPointCount_, &n, SHADER_UNIFORM_INT);
    SetShaderValueV(celInstancedShader_, locInstPointPos_, posArr.data(), SHADER_UNIFORM_VEC4, MAX_POINT_LIGHTS);
    SetShaderValueV(celInstancedShader_, locInstPointColor_, colArr.data(), SHADER_UNIFORM_VEC3, MAX_POINT_LIGHTS);
}

void ShaderPipeline::SetFogColor(Vector3 fogRgb) {
    fogColor_ = fogRgb;
}

void ShaderPipeline::SetDebugView(int mode) {
    debugView_ = ((mode % 6) + 6) % 6;
}

const char* ShaderPipeline::DebugViewName(int mode) {
    switch (((mode % 6) + 6) % 6) {
        case 0: return "Final";
        case 1: return "Albedo";
        case 2: return "Lit (No Fog)";
        case 3: return "Shadow Mask";
        case 4: return "Fog Factor";
        case 5: return "Normals";
        default: return "Final";
    }
}

void ShaderPipeline::SetOutlineParams(Vector3 viewPos, float width, Color inkColor) {
    if (!ready_) return;
    const float vp[3] = {viewPos.x, viewPos.y, viewPos.z};
    const float ic[3] = {static_cast<float>(inkColor.r) / 255.0f,
                         static_cast<float>(inkColor.g) / 255.0f,
                         static_cast<float>(inkColor.b) / 255.0f};
    SetShaderValue(outlineShader_, locOutlineViewPos_, vp, SHADER_UNIFORM_VEC3);
    SetShaderValue(outlineShader_, locOutlineWidth_, &width, SHADER_UNIFORM_FLOAT);
    SetShaderValue(outlineShader_, locOutlineColor_, ic, SHADER_UNIFORM_VEC3);
}

void ShaderPipeline::DrawMeshPart(RenderPass pass,
                                  const Mesh& mesh,
                                  const Matrix& transform,
                                  Color tint,
                                  const MaterialSpec* uniformOverride,
                                  const Texture2D* textureOverride,
                                  bool isTerrain) {
    if (!ready_ || mesh.vertexCount == 0) return;

    if (pass == RenderPass::Shadow) {
        DrawMesh(mesh, shadowMat_, transform);
    } else if (pass == RenderPass::Outline) {
        DrawMesh(mesh, outlineMat_, transform);
    } else {
        const int useOverride = uniformOverride ? 1 : 0;
        const int terrainFlag = isTerrain ? 1 : 0;
        const float mr[2] = {
            uniformOverride ? uniformOverride->metallic : 0.08f,
            uniformOverride ? uniformOverride->roughness : 0.56f
        };
        const float em = uniformOverride ? uniformOverride->emissive : 0.0f;
        SetShaderValue(celShader_, locCelUseOverride_, &useOverride, SHADER_UNIFORM_INT);
        SetShaderValue(celShader_, locCelOverrideMat_, mr, SHADER_UNIFORM_VEC2);
        SetShaderValue(celShader_, locCelEmissive_, &em, SHADER_UNIFORM_FLOAT);
        SetShaderValue(celShader_, locCelIsTerrain_, &terrainFlag, SHADER_UNIFORM_INT);

        celMat_.maps[MATERIAL_MAP_DIFFUSE].texture = textureOverride ? *textureOverride : whiteTex_;
        celMat_.maps[MATERIAL_MAP_DIFFUSE].color = tint;
        DrawMesh(mesh, celMat_, transform);
    }
}

void ShaderPipeline::DrawMeshInstancedPart(RenderPass pass,
                                           const Mesh& mesh,
                                           const Matrix* transforms,
                                           int count,
                                           Color tint,
                                           const MaterialSpec* uniformOverride) {
    if (!ready_ || mesh.vertexCount == 0 || !transforms || count <= 0) return;
    if (pass == RenderPass::Outline) return; // Skip outlines on dense foliage for mobile/PC 60 FPS

    if (pass == RenderPass::Shadow) {
        DrawMeshInstanced(mesh, shadowInstMat_, transforms, count);
    } else {
        const int useOverride = uniformOverride ? 1 : 0;
        const int terrainFlag = 0;
        const float mr[2] = {
            uniformOverride ? uniformOverride->metallic : 0.0f,
            uniformOverride ? uniformOverride->roughness : 0.85f
        };
        const float em = uniformOverride ? uniformOverride->emissive : 0.0f;
        SetShaderValue(celInstancedShader_, locInstUseOverride_, &useOverride, SHADER_UNIFORM_INT);
        SetShaderValue(celInstancedShader_, locInstOverrideMat_, mr, SHADER_UNIFORM_VEC2);
        SetShaderValue(celInstancedShader_, locInstEmissive_, &em, SHADER_UNIFORM_FLOAT);
        SetShaderValue(celInstancedShader_, locInstIsTerrain_, &terrainFlag, SHADER_UNIFORM_INT);

        celInstMat_.maps[MATERIAL_MAP_DIFFUSE].color = tint;
        DrawMeshInstanced(mesh, celInstMat_, transforms, count);
    }
}

} // namespace ec
