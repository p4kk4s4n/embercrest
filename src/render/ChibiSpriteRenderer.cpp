#include "render/ChibiSpriteRenderer.hpp"

#include <string>

namespace ec {

namespace {

const char* kHeroKeys[6] = {
    "hero_knight", "hero_duelist", "hero_ranger",
    "hero_arcanist", "hero_cleric", "hero_bard"
};

} // namespace

bool ChibiSpriteRenderer::Init() {
    if (ready_) return true;
    bool loadedAny = false;
    for (int i = 0; i < 6; ++i) {
        const std::string path = std::string("assets/portraits/") + kHeroKeys[i] + ".png";
        if (!FileExists(path.c_str())) continue;
        Texture2D tex = LoadTexture(path.c_str());
        if (tex.id > 0) {
            SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
            heroPortraits_[static_cast<size_t>(i)] = tex;
            loadedAny = true;
        }
    }
    ready_ = loadedAny;
    return true; // Non-fatal if portraits are missing (HudRenderer falls back to vector badge)
}

void ChibiSpriteRenderer::Shutdown() {
    for (auto& t : heroPortraits_) {
        if (t.id > 0) UnloadTexture(t);
        t = {};
    }
    ready_ = false;
}

const Texture2D* ChibiSpriteRenderer::GetHeroTexture(int classIdx) const {
    if (classIdx < 0 || classIdx >= 6) return nullptr;
    const Texture2D& t = heroPortraits_[static_cast<size_t>(classIdx)];
    return (t.id > 0) ? &t : nullptr;
}

} // namespace ec
