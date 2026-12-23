#include "render/WorldTextures.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "core/MathUtils.hpp"

namespace ec {

namespace {

inline unsigned char ClampByte(float v) {
    return static_cast<unsigned char>(std::clamp(v, 0.0f, 255.0f));
}

inline float HashTile(int x, int y, int period, uint32_t seed) {
    int wx = ((x % period) + period) % period;
    int wy = ((y % period) + period) % period;
    uint32_t h = static_cast<uint32_t>(wx) * 374761393u + static_cast<uint32_t>(wy) * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h = h ^ (h >> 16);
    return static_cast<float>(h & 0xFFFFu) / 65535.0f;
}

inline float TileNoise(float x, float y, int period, uint32_t seed) {
    const int ix = static_cast<int>(std::floor(x));
    const int iy = static_cast<int>(std::floor(y));
    const float fx = x - std::floor(x);
    const float fy = y - std::floor(y);
    const float ux = fx * fx * (3.0f - 2.0f * fx);
    const float uy = fy * fy * (3.0f - 2.0f * fy);
    const float a = HashTile(ix, iy, period, seed);
    const float b = HashTile(ix + 1, iy, period, seed);
    const float c = HashTile(ix, iy + 1, period, seed);
    const float d = HashTile(ix + 1, iy + 1, period, seed);
    return LerpF(LerpF(a, b, ux), LerpF(c, d, ux), uy);
}

} // namespace

Texture2D WorldTextures::FinishTileTexture(Image img) {
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (tex.id > 0) {
        GenTextureMipmaps(&tex);
        SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    }
    return tex;
}

bool WorldTextures::Init() {
    if (ready_) return true;
    constexpr int S = 256;

    // 1. Stylized emerald meadow grass (soft blade strokes & tiny wildflower speckles)
    {
        Image img = GenImageColor(S, S, Color{226, 236, 212, 255});
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float n1 = TileNoise(x * (8.0f / S), y * (8.0f / S), 8, 11u);
                const float n2 = TileNoise(x * (24.0f / S), y * (24.0f / S), 24, 29u);
                const float shade = 0.86f + n1 * 0.14f + n2 * 0.08f;
                ImageDrawPixel(&img, x, y, Color{
                    ClampByte(208.0f * shade),
                    ClampByte(234.0f * shade),
                    ClampByte(192.0f * shade),
                    255
                });
            }
        }
        // Soft painterly grass blade strokes (tile-wrapped)
        Rng rng(0x64A55123ULL);
        for (int i = 0; i < 620; ++i) {
            const int bx = rng.RangeInt(0, S - 1);
            const int by = rng.RangeInt(0, S - 1);
            const int len = rng.RangeInt(4, 9);
            const bool light = rng.Chance(0.55f);
            const Color col = light ? Color{236, 248, 206, 255} : Color{172, 212, 152, 255};
            for (int k = 0; k < len; ++k) {
                ImageDrawPixel(&img, (bx + k / 3) % S, (by - k + S) % S, col);
            }
        }
        // Tiny warm wildflower speckles
        for (int i = 0; i < 38; ++i) {
            const int fx = rng.RangeInt(0, S - 1);
            const int fy = rng.RangeInt(0, S - 1);
            const Color fc = rng.Chance(0.6f) ? Color{255, 242, 184, 255} : Color{248, 224, 232, 255};
            ImageDrawPixel(&img, fx, fy, fc);
            ImageDrawPixel(&img, (fx + 1) % S, fy, fc);
            ImageDrawPixel(&img, fx, (fy + 1) % S, fc);
        }
        grassTex_ = FinishTileTexture(img);
    }

    // 2. Warm cobblestone village roads
    {
        Image img = GenImageColor(S, S, Color{156, 136, 110, 255});
        for (int y = 0; y < S; ++y) {
            const int row = y / 32;
            const int ry = y % 32;
            const int offset = (row % 2) * 16;
            for (int x = 0; x < S; ++x) {
                const int sx = (x + offset) % S;
                const int col = sx / 32;
                const int rx = sx % 32;
                const float dx = std::fabs(static_cast<float>(rx) - 16.0f);
                const float dy = std::fabs(static_cast<float>(ry) - 16.0f);
                const bool mortar = (dx > 13.5f || dy > 13.0f || (dx + dy) > 23.0f);
                const float grain = TileNoise(x * (16.0f / S), y * (16.0f / S), 16, 73u);
                if (mortar) {
                    const float m = 0.85f + grain * 0.16f;
                    ImageDrawPixel(&img, x, y, Color{ClampByte(126.0f * m), ClampByte(108.0f * m), ClampByte(88.0f * m), 255});
                } else {
                    const float tone = 0.86f + HashTile(col, row, 8, 97u) * 0.18f + grain * 0.10f;
                    ImageDrawPixel(&img, x, y, Color{ClampByte(208.0f * tone), ClampByte(188.0f * tone), ClampByte(156.0f * tone), 255});
                }
            }
        }
        cobbleTex_ = FinishTileTexture(img);
    }

    // 3. Timber-and-thatch cottage walls/roofs (subtle warm plaster + wood beams)
    {
        Image img = GenImageColor(S, S, Color{236, 224, 198, 255});
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float n = TileNoise(x * (12.0f / S), y * (12.0f / S), 12, 141u);
                const bool hBeam = (y < 14 || y >= S - 14 || (y >= 122 && y <= 134));
                const bool vBeam = (x < 14 || x >= S - 14 || (x >= 122 && x <= 134));
                if (hBeam || vBeam) {
                    const float w = 0.82f + TileNoise(x * (32.0f / S), y * (6.0f / S), 32, 151u) * 0.24f;
                    ImageDrawPixel(&img, x, y, Color{ClampByte(168.0f * w), ClampByte(126.0f * w), ClampByte(86.0f * w), 255});
                } else {
                    const float p = 0.90f + n * 0.14f;
                    ImageDrawPixel(&img, x, y, Color{ClampByte(242.0f * p), ClampByte(232.0f * p), ClampByte(206.0f * p), 255});
                }
            }
        }
        cottageTex_ = FinishTileTexture(img);
    }

    // 4. Cracked dark slate obsidian stone with glowing ember veins (Ashfang Stronghold)
    {
        Image img = GenImageColor(S, S, Color{102, 92, 108, 255});
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float nA = TileNoise(x * (8.0f / S), y * (8.0f / S), 8, 211u);
                const float nB = TileNoise(x * (16.0f / S), y * (16.0f / S), 16, 239u);
                const float diff = std::fabs(nA - nB);
                const float crack = 1.0f - SmoothStep(0.0f, 0.048f, diff);
                const float s = 0.72f + nA * 0.26f + nB * 0.14f;
                const float r = LerpF(112.0f * s, 255.0f, crack * 0.90f);
                const float g = LerpF(100.0f * s, 118.0f, crack * 0.85f);
                const float b = LerpF(122.0f * s,  42.0f, crack * 0.85f);
                ImageDrawPixel(&img, x, y, Color{ClampByte(r), ClampByte(g), ClampByte(b), 255});
            }
        }
        strongholdTex_ = FinishTileTexture(img);
    }

    ready_ = (grassTex_.id > 0 && cobbleTex_.id > 0 && cottageTex_.id > 0 && strongholdTex_.id > 0);
    return ready_;
}

void WorldTextures::Shutdown() {
    if (grassTex_.id > 0)      { UnloadTexture(grassTex_);      grassTex_ = {}; }
    if (cobbleTex_.id > 0)     { UnloadTexture(cobbleTex_);     cobbleTex_ = {}; }
    if (cottageTex_.id > 0)    { UnloadTexture(cottageTex_);    cottageTex_ = {}; }
    if (strongholdTex_.id > 0) { UnloadTexture(strongholdTex_); strongholdTex_ = {}; }
    ready_ = false;
}

} // namespace ec
