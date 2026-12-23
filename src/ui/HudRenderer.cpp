#include "ui/HudRenderer.hpp"

#include <algorithm>
#include <cmath>
#include "combat/SkillTree.hpp"
#include "combat/WeaponCatalog.hpp"
#include "core/MathUtils.hpp"
#include "render/ShaderPipeline.hpp"

namespace ec {

inline Vector3 ToVec3(PartyVec3 v) { return {v.x, v.y, v.z}; }

bool HudRenderer::DrawFantasyButton(Rectangle rect, const char* label, Color bg, Color hover,
                                    Color border, int fontSize) {
    const bool over = CheckCollisionPointRec(GetMousePosition(), rect);
    DrawRectangleRounded(rect, 0.22f, 8, over ? hover : bg);
    DrawRectangleRoundedLinesEx(rect, 0.22f, 8, 1.8f, over ? GOLD : border);
    const int tw = MeasureText(label, fontSize);
    DrawText(label, static_cast<int>(rect.x + (rect.width - tw) * 0.5f),
             static_cast<int>(rect.y + (rect.height - fontSize) * 0.5f), fontSize, RAYWHITE);
    return over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void HudRenderer::DrawBar(float x, float y, float w, float h, float ratio, Color fill, Color bg) {
    const float r = ClampF(ratio, 0.0f, 1.0f);
    DrawRectangleRounded({x, y, w, h}, 0.45f, 6, bg);
    if (r > 0.01f) {
        DrawRectangleRounded({x + 1.5f, y + 1.5f, (w - 3.0f) * r, h - 3.0f}, 0.45f, 6, fill);
    }
    DrawRectangleRoundedLinesEx({x, y, w, h}, 0.45f, 6, 1.2f, {235, 212, 162, 165});
}

void HudRenderer::DrawChibiPortraitBadge(float cx, float cy, float radius, const PlayerClassDef& cls,
                                         const Texture2D* portrait) {
    const ChibiClassStyle& st = cls.style;
    DrawCircle(static_cast<int>(cx), static_cast<int>(cy), radius + 4.0f, {218, 184, 108, 255});
    DrawCircle(static_cast<int>(cx), static_cast<int>(cy), radius, {32, 38, 54, 245});

    if (portrait && portrait->id > 0 && portrait->width > 0 && portrait->height > 0) {
        // Crop upper-body / head region neatly into the medallion badge
        const float srcH = static_cast<float>(portrait->height) * 0.60f;
        const float srcW = static_cast<float>(portrait->width);
        const float sq = std::min(srcW, srcH);
        const Rectangle src{(srcW - sq) * 0.5f, 0.0f, sq, sq};
        const float pad = radius * 0.90f;
        const Rectangle dst{cx - pad, cy - pad, pad * 2.0f, pad * 2.0f};
        DrawTexturePro(*portrait, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), radius + 4.0f, {255, 234, 162, 255});
        return;
    }

    DrawCircle(static_cast<int>(cx), static_cast<int>(cy + radius * 0.58f), radius * 0.52f, st.torsoColor);
    DrawCircle(static_cast<int>(cx), static_cast<int>(cy - radius * 0.02f), radius * 0.44f, st.skinColor);
    DrawCircleSector({cx, cy - radius * 0.08f}, radius * 0.48f, 180.0f, 360.0f, 18,
                     st.headgear == HeadgearKind::SilverVisoredHelm ? Color{212, 222, 238, 255}
                     : (st.headgear == HeadgearKind::EmeraldHood ? Color{68, 146, 68, 255}
                     : (st.headgear == HeadgearKind::StarryWizardHat ? Color{78, 70, 152, 255}
                     : (st.headgear == HeadgearKind::TealFeatheredBeret ? Color{56, 154, 150, 255}
                     : st.hairColor))));
    if (st.headgear == HeadgearKind::SilverVisoredHelm) {
        DrawCircle(static_cast<int>(cx + 2), static_cast<int>(cy - radius * 0.58f), radius * 0.22f, st.capeColor);
    } else if (st.headgear == HeadgearKind::GoldenHaloCirclet) {
        DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy - radius * 0.24f), radius * 0.46f, GOLD);
    }
    DrawCircle(static_cast<int>(cx - radius * 0.16f), static_cast<int>(cy + radius * 0.04f), 4.0f, st.irisColor);
    DrawCircle(static_cast<int>(cx + radius * 0.16f), static_cast<int>(cy + radius * 0.04f), 4.0f, st.irisColor);
    DrawCircle(static_cast<int>(cx - radius * 0.18f), static_cast<int>(cy + radius * 0.02f), 1.5f, WHITE);
    DrawCircle(static_cast<int>(cx + radius * 0.14f), static_cast<int>(cy + radius * 0.02f), 1.5f, WHITE);
    DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), radius + 4.0f, {255, 234, 162, 255});
}

void HudRenderer::DrawRoleIcon(Rectangle box, const PlayerClassDef& cls, const Texture2D* portrait) {
    Color bg = {52, 46, 62, 235};
    switch (cls.role) {
        case PartyRole::Tank:     bg = {44, 86, 152, 240}; break;
        case PartyRole::Striker:  bg = {164, 58, 44, 240}; break;
        case PartyRole::Scout:    bg = {58, 126, 62, 240}; break;
        case PartyRole::Arcanist: bg = {104, 62, 156, 240}; break;
        case PartyRole::Cleric:   bg = {178, 138, 48, 240}; break;
        case PartyRole::Bard:     bg = {48, 132, 132, 240}; break;
    }
    DrawRectangleRounded(box, 0.22f, 6, bg);
    DrawRectangleRoundedLinesEx(box, 0.22f, 6, 1.5f, {245, 214, 136, 220});

    if (portrait && portrait->id > 0 && portrait->width > 0 && portrait->height > 0) {
        const float srcH = static_cast<float>(portrait->height) * 0.56f;
        const float srcW = static_cast<float>(portrait->width);
        const float sq = std::min(srcW, srcH);
        const Rectangle src{(srcW - sq) * 0.5f, 0.0f, sq, sq};
        const Rectangle dst{box.x + 2.0f, box.y + 2.0f, box.width - 4.0f, box.height - 4.0f};
        DrawTexturePro(*portrait, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
        return;
    }

    const float cx = box.x + box.width * 0.5f;
    const float cy = box.y + box.height * 0.5f;
    switch (cls.role) {
        case PartyRole::Tank:
            DrawCircle(static_cast<int>(cx), static_cast<int>(cy), 9.0f, RAYWHITE);
            DrawRectangle(static_cast<int>(cx - 2), static_cast<int>(cy - 7), 4, 14, bg);
            DrawRectangle(static_cast<int>(cx - 6), static_cast<int>(cy - 2), 12, 4, bg);
            break;
        case PartyRole::Striker:
            DrawLineEx({cx - 8, cy + 8}, {cx + 8, cy - 8}, 3.0f, RAYWHITE);
            DrawLineEx({cx - 6, cy - 4}, {cx + 4, cy + 6}, 2.5f, GOLD);
            break;
        case PartyRole::Scout:
            DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), 8.0f, RAYWHITE);
            DrawLineEx({cx - 9, cy + 5}, {cx + 9, cy - 5}, 2.5f, GOLD);
            break;
        case PartyRole::Arcanist:
            DrawPoly({cx, cy}, 6, 9.0f, 30.0f, {148, 232, 255, 255});
            DrawPolyLines({cx, cy}, 6, 9.0f, 30.0f, WHITE);
            break;
        case PartyRole::Cleric:
            DrawCircle(static_cast<int>(cx), static_cast<int>(cy), 7.5f, {255, 236, 128, 255});
            DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), 10.5f, WHITE);
            break;
        case PartyRole::Bard:
            DrawCircle(static_cast<int>(cx - 3), static_cast<int>(cy + 4), 5.0f, RAYWHITE);
            DrawLineEx({cx + 1, cy + 4}, {cx + 1, cy - 8}, 2.5f, RAYWHITE);
            DrawLineEx({cx + 1, cy - 8}, {cx + 8, cy - 5}, 2.5f, GOLD);
            break;
    }
}

HudActions HudRenderer::DrawCampfirePrologue(int selectedClass,
                                             const PartySession& party,
                                             float globalTime) {
    HudActions act{};
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();

    DrawRectangleGradientV(0, 0, sw, 140, {16, 10, 24, 215}, {16, 10, 24, 0});
    DrawRectangleGradientV(0, sh - 210, sw, 210, {16, 10, 24, 0}, {16, 10, 24, 230});

    const char* title = "EMBERCREST";
    const char* sub   = "Oakhaven Ruins  —  Choose Your Hero";
    DrawText(title, (sw - MeasureText(title, 48)) / 2 + 2, 22 + 2, 48, {18, 10, 20, 230});
    DrawText(title, (sw - MeasureText(title, 48)) / 2, 22, 48, {255, 214, 112, 255});
    DrawText(sub, (sw - MeasureText(sub, 20)) / 2, 74, 20, {244, 224, 198, 235});

    const PlayerClassDef& sel = GetHeroClassDef(static_cast<uint8_t>(selectedClass));
    const Rectangle info = {static_cast<float>(sw) - 318.0f, 116.0f, 296.0f, 222.0f};
    DrawRectangleRounded(info, 0.08f, 8, {24, 18, 32, 220});
    DrawRectangleRoundedLinesEx(info, 0.08f, 8, 2.0f, {245, 208, 118, 210});
    DrawChibiPortraitBadge(info.x + 42.0f, info.y + 44.0f, 26.0f, sel);
    DrawText(sel.name, static_cast<int>(info.x + 82), static_cast<int>(info.y + 22), 20, GOLD);
    DrawText(sel.roleTitle, static_cast<int>(info.x + 82), static_cast<int>(info.y + 46), 14, {168, 224, 255, 240});
    DrawText(sel.tagline, static_cast<int>(info.x + 18), static_cast<int>(info.y + 84), 13, RAYWHITE);
    DrawBar(info.x + 18, info.y + 112, 260, 12, sel.maxHp / 220.0f, {92, 202, 74, 255}, {18, 14, 24, 230});
    DrawText(TextFormat("HP %.0f", sel.maxHp), static_cast<int>(info.x + 24), static_cast<int>(info.y + 128), 11, LIGHTGRAY);
    DrawBar(info.x + 18, info.y + 146, 260, 10, sel.maxStamina / 160.0f, {242, 198, 68, 255}, {18, 14, 24, 230});
    DrawText(TextFormat("Stamina %.0f  |  Crit %.0f%%", sel.maxStamina, sel.critChance * 100.0f),
             static_cast<int>(info.x + 24), static_cast<int>(info.y + 160), 11, LIGHTGRAY);
    DrawBar(info.x + 18, info.y + 178, 260, 10, sel.maxMana / 170.0f, {78, 168, 242, 255}, {18, 14, 24, 230});
    DrawText(TextFormat("Mana %.0f  |  Speed %.1f", sel.maxMana, sel.moveSpeed),
             static_cast<int>(info.x + 24), static_cast<int>(info.y + 193), 11, LIGHTGRAY);

    const auto& classes = GetAllHeroClasses();
    const float gap = 10.0f;
    const float maxTotal = static_cast<float>(sw) - 36.0f;
    const float cardW = std::min(168.0f, (maxTotal - gap * 5.0f) / 6.0f);
    const float cardH = 82.0f;
    const float totalW = cardW * 6.0f + gap * 5.0f;
    const float startX = (static_cast<float>(sw) - totalW) * 0.5f;
    const float startY = static_cast<float>(sh) - 166.0f;

    for (int i = 0; i < HERO_CLASS_COUNT; ++i) {
        const auto& c = classes[static_cast<size_t>(i)];
        const Rectangle r = {startX + i * (cardW + gap), startY, cardW, cardH};
        const bool isSel = (i == selectedClass);
        const bool over = CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRounded(r, 0.14f, 8, isSel ? Color{68, 46, 38, 238} : (over ? Color{48, 36, 52, 224} : Color{26, 20, 34, 208}));
        DrawRectangleRoundedLinesEx(r, 0.14f, 8, isSel ? 2.8f : 1.4f, isSel ? GOLD : Color{182, 162, 138, 135});
        DrawRoleIcon({r.x + 10.0f, r.y + 12.0f, 34.0f, 34.0f}, c);
        DrawText(TextFormat("%d", i + 1), static_cast<int>(r.x + r.width - 18), static_cast<int>(r.y + 8), 12, GOLD);
        DrawText(c.shortRoleTag, static_cast<int>(r.x + 52), static_cast<int>(r.y + 18), 13, isSel ? GOLD : RAYWHITE);
        DrawText(c.name, static_cast<int>(r.x + 10), static_cast<int>(r.y + 56), 12, {236, 226, 210, 235});
        if (over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) act.selectClass = i;
    }

    const float btnY = static_cast<float>(sh) - 68.0f;
    if (DrawFantasyButton({sw * 0.5f - 235.0f, btnY, 220.0f, 46.0f},
                          party.HasAICompanions() ? "Party: 3 AI Allies [F2]" : "Party: Solo [F2]",
                          {44, 52, 74, 235}, {64, 76, 108, 245})) {
        act.toggleAiParty = true;
    }

    const float pulse = 0.90f + 0.10f * std::sin(globalTime * 4.2f);
    if (DrawFantasyButton({sw * 0.5f + 15.0f, btnY, 220.0f, 46.0f},
                          "BEGIN VENGEANCE [Enter]",
                          ScaleColor({196, 78, 38, 245}, pulse), {232, 104, 54, 255}, GOLD, 15)) {
        act.startVengeance = true;
    }

    DrawText("A/D or 1-6: Rotate Class  |  F2: Toggle AI Party  |  Esc: Settings",
             16, sh - 22, 12, {212, 200, 188, 195});
    return act;
}

HudActions HudRenderer::DrawExplorationHud(const Camera3D& cam,
                                           const PartySession& party,
                                           const CombatSystem& combat,
                                           float cameraYawRad,
                                           float strongholdDistanceMeters,
                                           Vector3 strongholdPos,
                                           const HudSettingsState& settings,
                                           size_t heroTriCount,
                                           bool netActive) {
    HudActions act{};
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();

    const PartyMemberSlot& leader = party.Slots()[0];
    const PlayerClassDef& lDef = GetHeroClassDef(leader.classId);
    const HeroCombatState& hs = combat.HeroStates()[0];
    const WeaponDef& weap = GetWeaponDef(hs.weaponId);

    // --- 3D-Projected Enemy Health/Posture Bars & Telegraph Alerts ---
    for (const auto& r : combat.Raiders()) {
        if (r.state == RaiderState::Dead || r.isBoss) continue;
        if (Dist2D(leader.pos.x, leader.pos.z, r.pos.x, r.pos.z) > 65.0f) continue;
        const Vector2 sp = GetWorldToScreen({r.pos.x, r.pos.y + 2.25f * r.scale, r.pos.z}, cam);
        if (sp.x < -50 || sp.x > sw + 50 || sp.y < -50 || sp.y > sh + 50) continue;

        const char* tag = TextFormat("%s [Lv %d]%s", r.name.c_str(), r.level, r.enraged ? " *" : "");
        DrawText(tag, static_cast<int>(sp.x - MeasureText(tag, 12) * 0.5f), static_cast<int>(sp.y - 26), 12,
                 r.enraged ? Color{255, 118, 198, 255} : RAYWHITE);
        DrawBar(sp.x - 44.0f, sp.y - 12.0f, 88.0f, 8.0f, r.hp / r.maxHp, {220, 62, 58, 255}, {20, 14, 22, 225});
        DrawBar(sp.x - 44.0f, sp.y - 2.0f, 88.0f, 5.0f, r.posture / r.maxPosture, {245, 206, 78, 255}, {20, 14, 22, 210});

        if (r.state == RaiderState::Staggered) {
            const char* s = "STAGGERED [LMB RIPOSTE]";
            DrawText(s, static_cast<int>(sp.x - MeasureText(s, 14) * 0.5f), static_cast<int>(sp.y - 44), 14, GOLD);
        } else if (r.telegraph == TelegraphKind::AmberParriable) {
            const char* s = "PARRY [RMB]!";
            DrawText(s, static_cast<int>(sp.x - MeasureText(s, 15) * 0.5f), static_cast<int>(sp.y - 44), 15, {255, 216, 66, 255});
        } else if (r.telegraph == TelegraphKind::CrimsonUnblockable) {
            const char* s = "DODGE [SPACE]!";
            DrawText(s, static_cast<int>(sp.x - MeasureText(s, 16) * 0.5f), static_cast<int>(sp.y - 46), 16, {255, 76, 56, 255});
        }
    }

    // Floating combat popups (damage, PARRY!, RIPOSTE!, EVADE!, LEVEL UP!)
    for (const auto& fp : combat.Popups()) {
        const Vector2 sp = GetWorldToScreen(fp.worldPos, cam);
        if (sp.x < 0 || sp.x > sw || sp.y < 0 || sp.y > sh) continue;
        const float alpha = ClampF(1.0f - (fp.age / fp.lifetime), 0.0f, 1.0f);
        Color col = fp.color; col.a = static_cast<unsigned char>(alpha * 255.0f);
        const int fs = fp.big ? 21 : 15;
        const int tw = MeasureText(fp.text.c_str(), fs);
        DrawText(fp.text.c_str(), static_cast<int>(sp.x - tw * 0.5f) + 1, static_cast<int>(sp.y) + 1, fs, {18, 12, 22, col.a});
        DrawText(fp.text.c_str(), static_cast<int>(sp.x - tw * 0.5f), static_cast<int>(sp.y), fs, col);
    }

    // Phase 6: World-space floating chibi speech bark bubbles
    if (settings.dialogue) {
        for (const auto& bk : settings.dialogue->ActiveBarks()) {
            const Vector2 sp = GetWorldToScreen({bk.worldPos.x, bk.worldPos.y + 2.55f, bk.worldPos.z}, cam);
            if (sp.x < 20 || sp.x > sw - 20 || sp.y < 20 || sp.y > sh - 60) continue;
            const float alpha = ClampF(1.0f - std::max(0.0f, (bk.age - (bk.duration - 0.7f)) / 0.7f), 0.0f, 1.0f);
            const unsigned char a = static_cast<unsigned char>(alpha * 235.0f);
            const int bw = std::min(340, MeasureText(bk.text.c_str(), 12) + 20);
            const float bx = ClampF(sp.x - bw * 0.5f, 12.0f, static_cast<float>(sw - bw - 12));
            DrawRectangleRounded({bx, sp.y - 26.0f, static_cast<float>(bw), 24.0f}, 0.45f, 6,
                                 bk.isHero ? Color{252, 246, 228, a} : Color{48, 22, 32, a});
            DrawRectangleRoundedLinesEx({bx, sp.y - 26.0f, static_cast<float>(bw), 24.0f}, 0.45f, 6, 1.2f,
                                        bk.isHero ? Color{212, 168, 72, a} : Color{255, 96, 56, a});
            DrawText(bk.text.c_str(), static_cast<int>(bx + 10), static_cast<int>(sp.y - 20), 11,
                     bk.isHero ? Color{36, 26, 38, a} : Color{255, 228, 212, a});
        }
        // Compact bottom subtitle ticker
        if (settings.subtitlesEnabled) {
            if (const ActiveBark* sub = settings.dialogue->LatestSubtitle()) {
                const char* st = TextFormat("%s: \"%s\"", sub->speaker.c_str(), sub->text.c_str());
                const int stw = MeasureText(st, 13);
                DrawRectangleRounded({sw * 0.5f - stw * 0.5f - 14.0f, static_cast<float>(sh) - 156.0f,
                                      static_cast<float>(stw + 28), 24.0f}, 0.4f, 6, {18, 14, 24, 200});
                DrawText(st, static_cast<int>(sw * 0.5f - stw * 0.5f), sh - 151, 13,
                         sub->isHero ? Color{255, 232, 168, 245} : Color{255, 162, 138, 245});
            }
        }
    }

    // --- Top-Left: Circular Portrait Medallion + HP / Stamina / Mana / XP ---
    const Texture2D* heroPort = settings.sprites ? settings.sprites->GetHeroTexture(leader.classId) : nullptr;
    DrawChibiPortraitBadge(52.0f, 52.0f, 32.0f, lDef, heroPort);
    DrawRectangleRounded({24.0f, 82.0f, 56.0f, 20.0f}, 0.45f, 6, {28, 24, 34, 240});
    DrawRectangleRoundedLinesEx({24.0f, 82.0f, 56.0f, 20.0f}, 0.45f, 6, 1.5f, GOLD);
    const char* lvTxt = TextFormat("LV %d", leader.level);
    DrawText(lvTxt, static_cast<int>(52.0f - MeasureText(lvTxt, 12) * 0.5f), 86, 12, RAYWHITE);

    DrawRectangleRounded({92.0f, 20.0f, 214.0f, 82.0f}, 0.16f, 6, {24, 20, 32, 185});
    DrawText(lDef.name, 102, 24, 16, RAYWHITE);
    DrawBar(102, 44, 192, 12, leader.hp / leader.maxHp, {96, 204, 72, 255}, {20, 18, 24, 230});
    DrawBar(102, 60, 174, 10, leader.stamina / leader.maxStamina, {244, 198, 66, 255}, {20, 18, 24, 230});
    DrawBar(102, 74, 156, 9, leader.mana / leader.maxMana, {76, 168, 238, 255}, {20, 18, 24, 230});
    DrawBar(102, 87, 138, 6, static_cast<float>(hs.xp) / static_cast<float>(std::max(1, hs.xpToNext)), {178, 128, 255, 255}, {20, 18, 24, 210});
    DrawText(TextFormat("SP:%d", hs.skillPoints), 248, 84, 11, GOLD);

    // --- Left-Side: 3 D&D Co-Op Party Role Slots ---
    for (int i = 1; i < 4; ++i) {
        const PartyMemberSlot& slot = party.Slots()[static_cast<size_t>(i)];
        const PlayerClassDef& cls = GetHeroClassDef(slot.classId);
        const float sy = 118.0f + static_cast<float>(i - 1) * 52.0f;
        DrawRectangleRounded({18.0f, sy, 188.0f, 44.0f}, 0.18f, 6,
                             slot.mode == PartySlotMode::Open ? Color{26, 22, 34, 165} : Color{28, 24, 38, 220});
        DrawRoleIcon({22.0f, sy + 4.0f, 36.0f, 36.0f}, cls,
                     settings.sprites ? settings.sprites->GetHeroTexture(slot.classId) : nullptr);
        DrawText(cls.shortRoleTag, 66, static_cast<int>(sy + 5), 14, RAYWHITE);
        if (slot.mode == PartySlotMode::Open) {
            DrawText("[Open]", 66, static_cast<int>(sy + 23), 12, {202, 200, 208, 210});
        } else {
            DrawBar(66, sy + 23, 128, 8, slot.hp / slot.maxHp, {96, 204, 72, 255}, {18, 14, 22, 230});
            DrawBar(66, sy + 33, 114, 6, slot.mana / slot.maxMana, {76, 168, 238, 255}, {18, 14, 22, 230});
        }
    }

    // --- Top-Center: Compass Strip w/ Ashfang Stronghold Bearing Pin ---
    const float compW = 410.0f;
    const float compX = (static_cast<float>(sw) - compW) * 0.5f;
    DrawRectangleRounded({compX, 14.0f, compW, 30.0f}, 0.35f, 8, {26, 22, 36, 195});
    DrawRectangleRoundedLinesEx({compX, 14.0f, compW, 30.0f}, 0.35f, 8, 1.3f, {236, 204, 128, 175});
    struct Mark { const char* label; float deg; };
    const Mark marks[8] = {{"N",0},{"NE",45},{"E",90},{"SE",135},{"S",180},{"SW",-135},{"W",-90},{"NW",-45}};
    const float camDeg = std::atan2(std::sin(cameraYawRad), -std::cos(cameraYawRad)) * kRad2Deg;
    auto angleDiffDeg = [](float targetDeg, float curDeg) {
        float d = targetDeg - curDeg;
        while (d > 180.0f) d -= 360.0f;
        while (d < -180.0f) d += 360.0f;
        return d;
    };
    for (const auto& m : marks) {
        const float diff = angleDiffDeg(m.deg, camDeg);
        if (std::fabs(diff) <= 78.0f) {
            const float mx = compX + compW * 0.5f + (diff / 78.0f) * (compW * 0.44f);
            DrawText(m.label, static_cast<int>(mx - MeasureText(m.label, 14) * 0.5f), 22, 14, RAYWHITE);
        }
    }
    // Stronghold diamond marker projected on compass (exact pin unlocked at 6 Clues!)
    const int cluesGot = settings.story ? settings.story->CollectedClueCount() : 0;
    const bool pinpointed = settings.story ? settings.story->IsStrongholdPinpointed() : true;
    if (pinpointed) {
        const float shDeg = std::atan2(strongholdPos.x - leader.pos.x, -(strongholdPos.z - leader.pos.z)) * kRad2Deg;
        const float shDiff = ClampF(angleDiffDeg(shDeg, camDeg), -78.0f, 78.0f);
        const float shX = compX + compW * 0.5f + (shDiff / 78.0f) * (compW * 0.44f);
        DrawPoly({shX, 29.0f}, 4, 7.0f, 0.0f, {255, 118, 42, 255});
        DrawPolyLines({shX, 29.0f}, 4, 7.0f, 0.0f, GOLD);
    }

    const char* distTxt = pinpointed
        ? TextFormat("Ashfang Stronghold: %.0fm  |  Clues %d/9  |  %s", strongholdDistanceMeters, cluesGot, weap.shortName)
        : TextFormat("Oakhaven Investigation: Clues %d/9  |  %dg  |  %s", cluesGot, settings.story ? settings.story->Gold() : 0, weap.shortName);
    const int dtw = MeasureText(distTxt, 12);
    DrawRectangleRounded({sw * 0.5f - dtw * 0.5f - 14.0f, 48.0f, static_cast<float>(dtw + 28), 22.0f}, 0.4f, 6, {26, 20, 32, 200});
    DrawText(distTxt, static_cast<int>(sw * 0.5f - dtw * 0.5f), 53, 12, GOLD);

    // Boss HP / Posture Bar when fighting Warlord Malakor
    if (const EnemyUnit* boss = combat.GetActiveBoss(ToVec3(leader.pos))) {
        const float bw = 460.0f;
        const float bx = (static_cast<float>(sw) - bw) * 0.5f;
        DrawRectangleRounded({bx - 12.0f, 78.0f, bw + 24.0f, 54.0f}, 0.16f, 6, {24, 14, 22, 232});
        DrawRectangleRoundedLinesEx({bx - 12.0f, 78.0f, bw + 24.0f, 54.0f}, 0.16f, 6, 1.8f,
                                    boss->bossPhase >= 2 ? Color{255, 108, 32, 255} : GOLD);
        const char* bTitle = (boss->bossPhase >= 2) ? "WARLORD MALAKOR  —  PHASE 2: EMBER FURY" : "WARLORD MALAKOR  [Lv 18]";
        DrawText(bTitle, static_cast<int>(sw * 0.5f - MeasureText(bTitle, 14) * 0.5f), 83, 14,
                 boss->bossPhase >= 2 ? Color{255, 146, 56, 255} : RAYWHITE);
        DrawBar(bx, 102.0f, bw, 13.0f, boss->hp / boss->maxHp, {218, 48, 38, 255}, {20, 12, 16, 240});
        DrawBar(bx, 118.0f, bw, 7.0f, boss->posture / boss->maxPosture, {252, 206, 72, 255}, {20, 12, 16, 225});
    } else if (settings.toastAlpha > 0.02f && settings.toastText && settings.toastText[0] != '\0') {
        const unsigned char ta = static_cast<unsigned char>(ClampF(settings.toastAlpha, 0.0f, 1.0f) * 255.0f);
        const int tw = MeasureText(settings.toastText, 18);
        DrawRectangleRounded({sw * 0.5f - tw * 0.5f - 18.0f, 80.0f, static_cast<float>(tw + 36), 34.0f},
                             0.28f, 6, {28, 20, 36, static_cast<unsigned char>(ta * 0.85f)});
        DrawText(settings.toastText, static_cast<int>(sw * 0.5f - tw * 0.5f), 88, 18, {255, 222, 112, ta});
    }

    // Riposte ready banner
    if (hs.riposteReadyTimer > 0.0f) {
        const char* rTxt = "RIPOSTE / COUNTER-CAST READY [LMB]!";
        const int rtw = MeasureText(rTxt, 18);
        DrawRectangleRounded({sw * 0.5f - rtw * 0.5f - 14.0f, 136.0f, static_cast<float>(rtw + 28), 32.0f}, 0.3f, 6, {186, 124, 24, 235});
        DrawText(rTxt, static_cast<int>(sw * 0.5f - rtw * 0.5f), 143, 18, WHITE);
    }

    // --- Top-Right: Buttons & Stats ---
    if (DrawFantasyButton({static_cast<float>(sw) - 134.0f, 14.0f, 118.0f, 32.0f},
                          settings.open ? "Close" : "Settings",
                          {36, 30, 48, 220}, {64, 52, 86, 240}, GOLD, 14)) act.toggleSettings = true;
    if (DrawFantasyButton({static_cast<float>(sw) - 134.0f, 52.0f, 118.0f, 28.0f},
                          "Map [M]",
                          settings.worldMapOpen ? Color{68, 96, 138, 240} : Color{42, 54, 78, 225},
                          {78, 108, 152, 245}, GOLD, 13)) act.toggleWorldMap = true;
    if (DrawFantasyButton({static_cast<float>(sw) - 134.0f, 84.0f, 118.0f, 28.0f},
                          "Journal [J]",
                          settings.journalOpen ? Color{98, 72, 42, 240} : Color{62, 48, 36, 225},
                          {124, 92, 52, 245}, GOLD, 13)) act.toggleJournal = true;
    if (DrawFantasyButton({static_cast<float>(sw) - 134.0f, 116.0f, 118.0f, 28.0f},
                          "Skills [K]",
                          {68, 52, 34, 220}, {108, 82, 48, 240}, GOLD, 13)) act.toggleSkillMenu = true;
    if (DrawFantasyButton({static_cast<float>(sw) - 134.0f, 148.0f, 118.0f, 26.0f},
                          combat.RaidersActive() ? "Raiders [F3]:ON" : "Raiders [F3]",
                          combat.RaidersActive() ? Color{154, 48, 42, 235} : Color{48, 38, 52, 220},
                          {184, 62, 52, 245}, GOLD, 11)) act.toggleRaiders = true;
    DrawText(TextFormat("FPS %d | %s", GetFPS(), netActive ? "UDP" : "Local"), sw - 134, 180, 11, LIGHTGRAY);
    DrawText(TextFormat("Chk:%zu Trees:%d", settings.residentChunks, settings.instancedTrees), sw - 134, 194, 10, {212, 198, 172, 195});
    DrawText(TextFormat("Rig: %zu tris", heroTriCount), sw - 134, 206, 10, {212, 198, 172, 175});
    if (DrawFantasyButton({static_cast<float>(sw) - 134.0f, 222.0f, 118.0f, 26.0f},
                          settings.diagPanelOpen ? "Audio [F6]: ON" : "Audio/Diag [F6]",
                          settings.diagPanelOpen ? Color{68, 96, 142, 240} : Color{42, 48, 66, 220},
                          {78, 112, 168, 245}, GOLD, 11)) act.toggleDiagPanel = true;

    // Active Mount / Beast-Stockade Status Pill
    if (settings.mounts) {
        if (settings.mounts->CurrentMount() == ActiveMount::SkyDrake) {
            const char* mt = settings.mounts->IsAirborne()
                ? TextFormat("SKY-DRAKE  ALT %.0fm  |  LMB: Drakefire  |  Ctrl: Land  |  E: Dismount", settings.mounts->MountAltitude())
                : "SKY-DRAKE (Ground)  |  Space: Launch!  |  LMB: Drakefire  |  E: Dismount";
            DrawRectangleRounded({18.0f, 286.0f, static_cast<float>(MeasureText(mt, 12) + 22), 26.0f}, 0.35f, 6, {24, 58, 62, 225});
            DrawText(mt, 29, 293, 12, {138, 248, 232, 255});
        } else if (settings.mounts->CurrentMount() == ActiveMount::Horse) {
            const char* mt = "CINDERHOOF (Warhorse)  |  Roads +25% Speed  |  H/E: Dismount";
            DrawRectangleRounded({18.0f, 286.0f, static_cast<float>(MeasureText(mt, 12) + 22), 26.0f}, 0.35f, 6, {68, 44, 28, 225});
            DrawText(mt, 29, 293, 12, {255, 222, 158, 255});
        } else if (Dist2D(leader.pos.x, leader.pos.z, settings.mounts->DrakeStockadePos().x, settings.mounts->DrakeStockadePos().z) < 28.0f &&
                   !settings.mounts->DrakeUnlocked()) {
            const char* pt = settings.mounts->DrakeFreed()
                ? "[E] Calm & Saddle Ember-Teal Sky-Drake!"
                : TextFormat("Beast-Stockade Chain Pylons: %d / 3 remaining (Attack to shatter!)", settings.mounts->PylonsRemaining());
            DrawRectangleRounded({sw * 0.5f - MeasureText(pt, 14) * 0.5f - 14.0f, 178.0f,
                                  static_cast<float>(MeasureText(pt, 14) + 28), 28.0f}, 0.35f, 6, {54, 28, 32, 235});
            DrawText(pt, static_cast<int>(sw * 0.5f - MeasureText(pt, 14) * 0.5f), 185, 14, GOLD);
        }
    }

    // Proximity [E] Talk prompt above action bar
    if (settings.nearbyNpc && !settings.open && !settings.skillMenuOpen && !settings.worldMapOpen &&
        !settings.journalOpen && settings.activeDialogueNpcId < 0) {
        const char* pTxt = TextFormat("[E] Talk to %s  (%s)", settings.nearbyNpc->name.c_str(), settings.nearbyNpc->title.c_str());
        const int ptw = MeasureText(pTxt, 15);
        DrawRectangleRounded({sw * 0.5f - ptw * 0.5f - 16.0f, static_cast<float>(sh) - 124.0f,
                              static_cast<float>(ptw + 32), 30.0f}, 0.35f, 8, {26, 20, 34, 225});
        DrawRectangleRoundedLinesEx({sw * 0.5f - ptw * 0.5f - 16.0f, static_cast<float>(sh) - 124.0f,
                                     static_cast<float>(ptw + 32), 30.0f}, 0.35f, 8, 1.5f, GOLD);
        DrawText(pTxt, static_cast<int>(sw * 0.5f - ptw * 0.5f), sh - 116, 15, GOLD);
    }

    // --- Bottom-Center: Fantasy Combat Action Bar w/ Live Cooldowns & Q Potion Flask ---
    const float slotW = 68.0f, gap = 8.0f;
    const int numSlots = 7; // 1..4 skills, Q Potion, F2 AI, K Skills
    const float dockW = slotW * numSlots + gap * (numSlots - 1) + 24.0f;
    const float dockX = (static_cast<float>(sw) - dockW) * 0.5f;
    const float dockY = static_cast<float>(sh) - 82.0f;
    DrawRectangleRounded({dockX, dockY, dockW, 64.0f}, 0.22f, 8, {26, 20, 32, 208});
    DrawRectangleRoundedLinesEx({dockX, dockY, dockW, 64.0f}, 0.22f, 8, 1.5f, {236, 204, 128, 190});

    for (int i = 0; i < 4; ++i) {
        const float sx = dockX + 12.0f + i * (slotW + gap);
        const float cd = hs.skillCooldowns[static_cast<size_t>(i)];
        DrawRectangleRounded({sx, dockY + 8.0f, slotW, 48.0f}, 0.2f, 6, {48, 38, 56, 230});
        DrawRectangleRoundedLinesEx({sx, dockY + 8.0f, slotW, 48.0f}, 0.2f, 6, 1.4f, lDef.style.trimColor);
        DrawText(TextFormat("%d", i + 1), static_cast<int>(sx + slotW - 14), static_cast<int>(dockY + 12), 11, GOLD);
        DrawText(lDef.skillNames[static_cast<size_t>(i)], static_cast<int>(sx + 6), static_cast<int>(dockY + 32), 11, RAYWHITE);
        if (cd > 0.05f) {
            DrawRectangleRounded({sx, dockY + 8.0f, slotW, 48.0f}, 0.2f, 6, {12, 10, 16, 185});
            const char* cdt = TextFormat("%.1f", cd);
            DrawText(cdt, static_cast<int>(sx + (slotW - MeasureText(cdt, 16)) * 0.5f), static_cast<int>(dockY + 24), 16, WHITE);
        }
    }
    const int pCharges = settings.story ? settings.story->PotionCharges() : 3;
    const int pMax = settings.story ? settings.story->MaxPotionCharges() : 3;
    if (DrawFantasyButton({dockX + 12.0f + 4.0f * (slotW + gap), dockY + 8.0f, slotW, 48.0f},
                          TextFormat("Q:%d/%d", pCharges, pMax),
                          pCharges > 0 ? Color{36, 108, 66, 235} : Color{48, 42, 48, 220},
                          {52, 148, 88, 245}, {126, 246, 168, 230}, 12)) act.drinkPotion = true;
    if (DrawFantasyButton({dockX + 12.0f + 5.0f * (slotW + gap), dockY + 8.0f, slotW, 48.0f},
                          party.HasAICompanions() ? "AI ON" : "AI OFF",
                          party.HasAICompanions() ? Color{54, 108, 72, 235} : Color{56, 48, 68, 235},
                          {82, 124, 96, 245}, GOLD, 12)) act.toggleAiParty = true;
    if (DrawFantasyButton({dockX + 12.0f + 6.0f * (slotW + gap), dockY + 8.0f, slotW, 48.0f},
                          TextFormat("K:%dSP", hs.skillPoints),
                          {78, 56, 36, 235}, {114, 84, 52, 245}, GOLD, 12)) act.toggleSkillMenu = true;

    DrawText("LMB Combo | Shift+LMB/R Heavy | RMB Parry/Block | Q Potion | E Talk | J Journal | M Map | K Skills | F2 AI | F3 Raiders | F4 Scout",
             14, sh - 16, 10, {212, 204, 196, 195});

    // --- Full-Screen World Map Overlay [M] ---
    if (settings.worldMapOpen) {
        DrawRectangle(0, 0, sw, sh, {10, 8, 18, 195});
        const float mapSz = std::min(static_cast<float>(sh) - 120.0f, 540.0f);
        const float mx = sw * 0.5f - mapSz * 0.5f - 110.0f;
        const float my = sh * 0.5f - mapSz * 0.5f + 10.0f;
        const Rectangle mapRect{mx, my, mapSz, mapSz};

        DrawRectangleRounded({mx - 16.0f, my - 46.0f, mapSz + 260.0f, mapSz + 84.0f}, 0.04f, 8, {24, 18, 34, 248});
        DrawRectangleRoundedLinesEx({mx - 16.0f, my - 46.0f, mapSz + 260.0f, mapSz + 84.0f}, 0.04f, 8, 2.0f, GOLD);
        DrawText("EMBERCREST  —  4 km x 4 km REALM MAP", static_cast<int>(mx), static_cast<int>(my - 32), 20, GOLD);

        if (settings.worldMapTex && settings.worldMapTex->id > 0) {
            DrawTexturePro(*settings.worldMapTex,
                           {0.0f, 0.0f, static_cast<float>(settings.worldMapTex->width), static_cast<float>(settings.worldMapTex->height)},
                           mapRect, {0.0f, 0.0f}, 0.0f, WHITE);
        } else {
            DrawRectangleRec(mapRect, {42, 74, 48, 255});
        }
        DrawRectangleLinesEx(mapRect, 2.0f, GOLD);

        auto toMap = [&](float wx, float wz) -> Vector2 {
            const float u = ClampF((wx + WORLD_HALF_EXTENT) / WORLD_SIZE_METERS, 0.0f, 1.0f);
            const float v = ClampF((wz + WORLD_HALF_EXTENT) / WORLD_SIZE_METERS, 0.0f, 1.0f);
            return {mx + u * mapSz, my + v * mapSz};
        };

        // Oakhaven Ruins (SW)
        const Vector2 oakP = toMap(OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z);
        DrawCircle(static_cast<int>(oakP.x), static_cast<int>(oakP.y), 6.0f, {255, 168, 56, 255});
        DrawText("Oakhaven", static_cast<int>(oakP.x + 8), static_cast<int>(oakP.y - 6), 11, {255, 224, 152, 255});

        // 3-5 Clues: Translucent NE Triangulation Sector Cone pointing toward Ashfang Stronghold!
        if (settings.story && settings.story->HasTriangulationCone() && !settings.story->IsStrongholdPinpointed()) {
            DrawCircleSector(oakP, mapSz * 0.88f, -68.0f, -22.0f, 24, {255, 186, 62, 62});
            DrawCircleSectorLines(oakP, mapSz * 0.88f, -68.0f, -22.0f, 24, {255, 214, 96, 190});
            DrawText("Triangulated NE Sector", static_cast<int>(oakP.x + mapSz * 0.30f), static_cast<int>(oakP.y - mapSz * 0.42f), 11, GOLD);
        }

        // Ashfang Camps (revealed after Wayfinder Scout service or cleared/perimeter)
        const bool showCamps = settings.story ? settings.story->RegionalCampsRevealed() : true;
        int clearedCount = 0, totalCamps = 0;
        if (settings.camps) {
            for (const auto& c : *settings.camps) {
                ++totalCamps;
                if (c.cleared) ++clearedCount;
                const Vector2 cp = toMap(c.center.x, c.center.z);
                if (c.zone == CampZone::AshfangStronghold) {
                    if (pinpointed) {
                        DrawPoly(cp, 4, 11.0f, 0.0f, {255, 76, 36, 255});
                        DrawPolyLines(cp, 4, 11.0f, 0.0f, GOLD);
                        DrawText("Stronghold", static_cast<int>(cp.x - 32), static_cast<int>(cp.y + 13), 11, {255, 168, 92, 255});
                    }
                } else if (showCamps || c.cleared || c.zone == CampZone::OuterScout) {
                    const float sz = (c.zone == CampZone::PerimeterWarCamp) ? 6.0f : ((c.zone == CampZone::MidPalisade) ? 5.0f : 4.0f);
                    DrawCircle(static_cast<int>(cp.x), static_cast<int>(cp.y), sz,
                               c.cleared ? Color{68, 224, 128, 235} : Color{236, 62, 58, 235});
                }
            }
        }

        // 9 Settlements across 3 tiers (click discovered icon to fast-travel!)
        int discCount = 0;
        if (settings.settlements) {
            for (const auto& s : *settings.settlements) {
                if (s.discovered) ++discCount;
                const Vector2 sp = toMap(s.center.x, s.center.z);
                const bool isHub = (s.tier == SettlementTier::WalledBastion || s.tier == SettlementTier::SkyCragSanctuary);
                const Color col = s.discovered
                    ? (isHub ? Color{96, 214, 255, 255} : Color{255, 234, 138, 255})
                    : Color{156, 152, 164, 150};
                DrawCircle(static_cast<int>(sp.x), static_cast<int>(sp.y), isHub ? 7.0f : 5.0f, col);
                DrawCircleLines(static_cast<int>(sp.x), static_cast<int>(sp.y), isHub ? 7.0f : 5.0f, BLACK);
                if (s.discovered) {
                    DrawText(s.name.c_str(), static_cast<int>(sp.x + 8), static_cast<int>(sp.y - 6), 10, WHITE);
                    if (CheckCollisionPointCircle(GetMousePosition(), sp, 10.0f) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                        act.fastTravelVillage = s.id;
                    }
                }
            }
        }

        // Player live directional arrow
        const Vector2 pp = toMap(leader.pos.x, leader.pos.z);
        const float pxF = std::sin(leader.yaw);
        const float pzF = std::cos(leader.yaw);
        DrawCircle(static_cast<int>(pp.x), static_cast<int>(pp.y), 6.0f, WHITE);
        DrawLineEx(pp, {pp.x + pxF * 13.0f, pp.y + pzF * 13.0f}, 3.0f, GOLD);

        // Right-hand Legend & Quick Travel Buttons
        const float lx = mx + mapSz + 22.0f;
        DrawText("LEGEND", static_cast<int>(lx), static_cast<int>(my + 6), 16, GOLD);
        DrawCircle(static_cast<int>(lx + 8), static_cast<int>(my + 36), 6.0f, {96, 214, 255, 255});
        DrawText("Major Hub (Bastion / Sky-Crag)", static_cast<int>(lx + 22), static_cast<int>(my + 30), 11, RAYWHITE);
        DrawCircle(static_cast<int>(lx + 8), static_cast<int>(my + 58), 5.0f, {255, 234, 138, 255});
        DrawText("Village / Hamlet (Click to Travel)", static_cast<int>(lx + 22), static_cast<int>(my + 52), 11, RAYWHITE);
        DrawCircle(static_cast<int>(lx + 8), static_cast<int>(my + 80), 5.0f, {236, 62, 58, 235});
        DrawText("Active Ashfang Camp", static_cast<int>(lx + 22), static_cast<int>(my + 74), 11, RAYWHITE);
        DrawCircle(static_cast<int>(lx + 8), static_cast<int>(my + 102), 5.0f, {68, 224, 128, 235});
        DrawText("Cleared Ashfang Camp", static_cast<int>(lx + 22), static_cast<int>(my + 96), 11, RAYWHITE);
        DrawPoly({lx + 8, my + 124}, 4, 7.0f, 0.0f, {255, 76, 36, 255});
        DrawText("Ashfang Stronghold", static_cast<int>(lx + 22), static_cast<int>(my + 118), 11, RAYWHITE);

        DrawText(TextFormat("Villages: %d / 9 Discovered", discCount), static_cast<int>(lx), static_cast<int>(my + 152), 13, GOLD);
        DrawText(TextFormat("Camps: %d / %d Cleared", clearedCount, totalCamps), static_cast<int>(lx), static_cast<int>(my + 174), 13, {168, 232, 168, 255});
        DrawText(TextFormat("Clues: %d / 9 Relics", cluesGot), static_cast<int>(lx), static_cast<int>(my + 196), 13, {255, 206, 98, 255});

        if (DrawFantasyButton({lx, my + 224.0f, 204.0f, 34.0f}, "Travel: Oakhaven Ruins",
                              {62, 82, 56, 235}, {84, 114, 76, 245}, GOLD, 12)) act.fastTravelOakhaven = true;
        if (DrawFantasyButton({lx, my + 266.0f, 204.0f, 34.0f}, "Scout: Stronghold Gate [F4]",
                              {132, 48, 42, 235}, {172, 64, 56, 245}, GOLD, 12)) act.fastTravelStronghold = true;
        if (DrawFantasyButton({lx, my + mapSz - 40.0f, 204.0f, 36.0f}, "Close Map [M]",
                              {64, 54, 78, 240}, {94, 78, 114, 245}, GOLD, 14)) act.toggleWorldMap = true;
    }

    // --- NPC Dialogue & Archetype Services Modal [E] ---
    if (settings.activeDialogueNpcId >= 0 && settings.npcs && settings.story) {
        if (const NpcUnit* npc = settings.npcs->FindById(settings.activeDialogueNpcId)) {
            DrawRectangle(0, 0, sw, sh, {10, 8, 18, 165});
            const Rectangle dp{sw * 0.5f - 310.0f, sh * 0.5f - 190.0f, 620.0f, 380.0f};
            DrawRectangleRounded(dp, 0.06f, 8, {26, 20, 36, 248});
            DrawRectangleRoundedLinesEx(dp, 0.06f, 8, 2.0f, GOLD);

            DrawText(npc->name.c_str(), static_cast<int>(dp.x + 26), static_cast<int>(dp.y + 20), 22, GOLD);
            DrawText(npc->title.c_str(), static_cast<int>(dp.x + 26), static_cast<int>(dp.y + 46), 14, {168, 224, 255, 240});
            DrawText(TextFormat("Gold: %dg   |   Blueprints: %d   |   Clues: %d/9",
                                settings.story->Gold(), settings.story->WeaponBlueprints(), settings.story->CollectedClueCount()),
                     static_cast<int>(dp.x + 26), static_cast<int>(dp.y + 68), 12, {255, 224, 138, 235});

            if (const QuestState* q = settings.story->FindQuestForNpc(*npc)) {
                DrawRectangleRounded({dp.x + 22, dp.y + 96, dp.width - 44, 118.0f}, 0.08f, 6, {38, 30, 50, 230});
                DrawText(q->title.c_str(), static_cast<int>(dp.x + 36), static_cast<int>(dp.y + 106), 16, GOLD);
                const char* body = (q->status == QuestStatus::ReadyToTurnIn || q->status == QuestStatus::Completed)
                    ? q->turnInDialogue.c_str() : q->giverDialogue.c_str();
                DrawText(body, static_cast<int>(dp.x + 36), static_cast<int>(dp.y + 132), 12, RAYWHITE);
                DrawText(TextFormat("Objective: %d / %d   |   Reward: %d XP, %dg%s",
                                    q->currentCount, q->requiredCount, q->rewardXp, q->rewardGold,
                                    q->rewardBlueprint ? " + Blueprint" : ""),
                         static_cast<int>(dp.x + 36), static_cast<int>(dp.y + 184), 12, {198, 224, 168, 240});

                if (q->status == QuestStatus::Available) {
                    if (DrawFantasyButton({dp.x + 26, dp.y + 228, 270.0f, 40.0f}, "Accept Quest",
                                          {54, 118, 68, 240}, {74, 152, 92, 255}, GOLD, 15)) {
                        act.acceptQuestId = q->id;
                    }
                } else if (q->status == QuestStatus::ReadyToTurnIn) {
                    if (DrawFantasyButton({dp.x + 26, dp.y + 228, 270.0f, 40.0f}, "Turn In & Claim Reward",
                                          {188, 128, 28, 245}, {228, 164, 42, 255}, GOLD, 14)) {
                        act.turnInQuestId = q->id;
                    }
                } else if (q->status == QuestStatus::Locked) {
                    DrawText("Gather more Vengeance Clues to unlock this quest.",
                             static_cast<int>(dp.x + 30), static_cast<int>(dp.y + 240), 12, LIGHTGRAY);
                } else if (q->status == QuestStatus::Active) {
                    DrawText("Quest In Progress — check Journal [J].",
                             static_cast<int>(dp.x + 30), static_cast<int>(dp.y + 240), 12, {148, 224, 255, 240});
                }
            }

            // Archetype Service Button (Blacksmith Forge / Herbalist Potion / Wayfinder Map)
            if (npc->archetype == NpcArchetype::StoutBlacksmith) {
                const int ft = settings.story->GetWeaponForgeTier(hs.weaponId);
                const int fCost = settings.story->GetForgeUpgradeCostGold(hs.weaponId);
                if (DrawFantasyButton({dp.x + 314, dp.y + 228, 280.0f, 40.0f},
                                      ft >= 3 ? "Weapon Maxed (Tier III)" : TextFormat("Forge %s -> T%d (%dg+1BP)", weap.shortName, ft + 1, fCost),
                                      {146, 78, 34, 240}, {188, 102, 46, 255}, GOLD, 12)) {
                    act.forgeEquippedWeapon = true;
                }
            } else if (npc->archetype == NpcArchetype::MeadowHerbalist) {
                const int pCost = settings.story->GetPotionUpgradeCostGold();
                const int lvl = settings.story->PotionUpgradeLevel();
                if (DrawFantasyButton({dp.x + 314, dp.y + 228, 280.0f, 40.0f},
                                      lvl >= 3 ? "Refill Flask (Maxed)" : TextFormat("Upgrade Q Potion (%dg)", pCost),
                                      {44, 126, 72, 240}, {62, 162, 92, 255}, GOLD, 13)) {
                    act.upgradePotion = true;
                }
            } else if (npc->archetype == NpcArchetype::WayfinderScout) {
                if (DrawFantasyButton({dp.x + 314, dp.y + 228, 280.0f, 40.0f},
                                      settings.story->RegionalCampsRevealed() ? "All Camps Marked" : "Reveal Ashfang Camps on Map",
                                      {48, 86, 124, 240}, {68, 118, 168, 255}, GOLD, 12)) {
                    act.revealCamps = true;
                }
            }

            if (DrawFantasyButton({dp.x + dp.width * 0.5f - 90.0f, dp.y + 322, 180.0f, 38.0f},
                                  "Farewell [Esc]", {64, 54, 78, 240}, {94, 78, 114, 245}, GOLD, 14)) {
                act.closeDialogue = true;
            }
        }
    }

    // --- Vengeance Journal & Clue Ledger Overlay [J] ---
    if (settings.journalOpen && settings.story) {
        DrawRectangle(0, 0, sw, sh, {10, 8, 18, 185});
        const Rectangle jp{sw * 0.5f - 440.0f, sh * 0.5f - 255.0f, 880.0f, 510.0f};
        DrawRectangleRounded(jp, 0.05f, 8, {24, 18, 34, 248});
        DrawRectangleRoundedLinesEx(jp, 0.05f, 8, 2.0f, GOLD);

        DrawText(TextFormat("VENGEANCE JOURNAL & CLUE LEDGER   (Clues: %d/9  |  Gold: %dg  |  BP: %d)",
                            settings.story->CollectedClueCount(), settings.story->Gold(), settings.story->WeaponBlueprints()),
                 static_cast<int>(jp.x + 24), static_cast<int>(jp.y + 18), 18, GOLD);

        // Left Column: 7 Quests
        DrawText("QUESTS", static_cast<int>(jp.x + 24), static_cast<int>(jp.y + 52), 14, {245, 206, 118, 255});
        int qIdx = 0;
        for (const auto& q : settings.story->Quests()) {
            const float qy = jp.y + 76.0f + qIdx * 54.0f;
            const Color stCol = (q.status == QuestStatus::Completed) ? Color{88, 224, 128, 255}
                              : ((q.status == QuestStatus::ReadyToTurnIn) ? GOLD
                              : ((q.status == QuestStatus::Active) ? Color{118, 214, 255, 255}
                              : ((q.status == QuestStatus::Locked) ? GRAY : RAYWHITE)));
            const char* stLbl = (q.status == QuestStatus::Completed) ? "[DONE]"
                              : ((q.status == QuestStatus::ReadyToTurnIn) ? "[TURN IN]"
                              : ((q.status == QuestStatus::Active) ? "[ACTIVE]"
                              : ((q.status == QuestStatus::Locked) ? "[LOCKED]" : "[OPEN]")));
            DrawRectangleRounded({jp.x + 24, qy, 430.0f, 48.0f}, 0.12f, 6, {36, 28, 48, 220});
            DrawText(TextFormat("%s %s", stLbl, q.title.c_str()), static_cast<int>(jp.x + 34), static_cast<int>(qy + 6), 13, stCol);
            DrawText(TextFormat("%d/%d  |  %s", q.currentCount, q.requiredCount, GetNpcArchetypeName(q.giverArchetype)),
                     static_cast<int>(jp.x + 34), static_cast<int>(qy + 26), 11, LIGHTGRAY);
            ++qIdx;
        }

        // Right Column: 9 Clue Relics & 3/6/9 Milestones
        const float rx = jp.x + 478.0f;
        DrawText("CLUE RELICS & TRIANGULATION", static_cast<int>(rx), static_cast<int>(jp.y + 52), 14, {245, 206, 118, 255});
        for (size_t i = 0; i < settings.story->Clues().size(); ++i) {
            const auto& cl = settings.story->Clues()[i];
            const float cy = jp.y + 76.0f + static_cast<float>(i) * 32.0f;
            DrawCircle(static_cast<int>(rx + 8), static_cast<int>(cy + 9), 5.0f, cl.collected ? GOLD : Color{72, 64, 78, 255});
            DrawText(cl.collected ? cl.name.c_str() : "Undiscovered Clue Relic...",
                     static_cast<int>(rx + 22), static_cast<int>(cy + 2), 12, cl.collected ? RAYWHITE : GRAY);
        }
        DrawText(settings.story->HasTriangulationCone() ? "[X] 3 Clues: NE Sector Triangulated" : "[ ] 3 Clues: Identify Ashfang Legion",
                 static_cast<int>(rx), static_cast<int>(jp.y + 378), 12, settings.story->HasTriangulationCone() ? GREEN : LIGHTGRAY);
        DrawText(settings.story->IsStrongholdPinpointed() ? "[X] 6 Clues: Stronghold Pinpointed + Drake Quest" : "[ ] 6 Clues: Locate Stronghold",
                 static_cast<int>(rx), static_cast<int>(jp.y + 400), 12, settings.story->IsStrongholdPinpointed() ? GREEN : LIGHTGRAY);
        DrawText(settings.story->IsStrongholdSealBroken() ? "[X] 9 Clues: Stronghold Seal Shattered!" : "[ ] 9 Clues: Forge Vengeance Sigil",
                 static_cast<int>(rx), static_cast<int>(jp.y + 422), 12, settings.story->IsStrongholdSealBroken() ? GOLD : LIGHTGRAY);

        if (DrawFantasyButton({jp.x + jp.width * 0.5f - 85.0f, jp.y + 462.0f, 170.0f, 36.0f},
                              "Close Journal [J]", {64, 54, 78, 240}, {94, 78, 114, 245}, GOLD, 14)) {
            act.toggleJournal = true;
        }
    }

    // --- Epilogue Banner: Oakhaven Avenged & Rebuilt! ---
    if (settings.story && settings.story->EpilogueTriggered() && !settings.story->EpilogueDismissed()) {
        DrawRectangle(0, 0, sw, sh, {12, 8, 16, 200});
        const Rectangle ep{sw * 0.5f - 310.0f, sh * 0.5f - 150.0f, 620.0f, 300.0f};
        DrawRectangleRounded(ep, 0.08f, 8, {36, 24, 38, 250});
        DrawRectangleRoundedLinesEx(ep, 0.08f, 8, 3.0f, GOLD);

        const char* t1 = "OAKHAVEN AVENGED & REBUILT";
        DrawText(t1, static_cast<int>(sw * 0.5f - MeasureText(t1, 28) * 0.5f), static_cast<int>(ep.y + 34), 28, GOLD);
        const char* t2 = "Warlord Malakor has fallen. The Ashfang Legion scatters before the dawn!";
        DrawText(t2, static_cast<int>(sw * 0.5f - MeasureText(t2, 14) * 0.5f), static_cast<int>(ep.y + 84), 14, RAYWHITE);
        const char* t3 = TextFormat("Clues Recovered: %d/9   |   Gold: %dg   |   Hero Level: %d",
                                    settings.story->CollectedClueCount(), settings.story->Gold(), leader.level);
        DrawText(t3, static_cast<int>(sw * 0.5f - MeasureText(t3, 15) * 0.5f), static_cast<int>(ep.y + 128), 15, {168, 232, 178, 255});
        const char* t4 = "The realm remains open for free-roam exploration and Phase 6 Dragon Flight.";
        DrawText(t4, static_cast<int>(sw * 0.5f - MeasureText(t4, 12) * 0.5f), static_cast<int>(ep.y + 168), 12, LIGHTGRAY);

        if (DrawFantasyButton({sw * 0.5f - 120.0f, ep.y + 218.0f, 240.0f, 44.0f},
                              "Continue Free-Roam", {58, 122, 68, 245}, {78, 158, 92, 255}, GOLD, 16)) {
            act.dismissEpilogue = true;
        }
    }

    // --- Live In-Game Audio & Procedural Dialogue Diagnostics Panel [F6] ---
    if (settings.diagPanelOpen && settings.audio && settings.dialogue) {
        const Rectangle dp{static_cast<float>(sw) - 392.0f, 254.0f, 376.0f, 384.0f};
        DrawRectangleRounded(dp, 0.06f, 8, {20, 18, 32, 245});
        DrawRectangleRoundedLinesEx(dp, 0.06f, 8, 2.0f, GOLD);

        const auto& prof = settings.audio->Profile();
        const float bp = settings.audio->BeatPhase01();
        const bool ledOn = (bp < 0.28f);
        DrawCircle(static_cast<int>(dp.x + 22), static_cast<int>(dp.y + 22), 7.0f, ledOn ? GOLD : Color{72, 62, 78, 255});
        DrawText(TextFormat("F6 AUDIO & DIALOGUE  (%.1f BPM%s)", prof.tempo.bpm, prof.analyzedFromFile ? " [Analyzed]" : " [Baseline]"),
                 static_cast<int>(dp.x + 36), static_cast<int>(dp.y + 15), 13, GOLD);

        const char* layerName = (settings.audio->ActiveLayer() == MusicLayer::Exploration) ? "Exploration"
                              : ((settings.audio->ActiveLayer() == MusicLayer::Combat) ? "Combat" : "Boss");
        DrawText(TextFormat("Layer: %s | Amb/Cmb RMS: %.2f/%.2f", layerName, prof.ambientRms, prof.combatRms),
                 static_cast<int>(dp.x + 14), static_cast<int>(dp.y + 40), 11, LIGHTGRAY);

        if (DrawFantasyButton({dp.x + 12, dp.y + 62, 112, 28}, "Explore", {44, 78, 56, 235}, {62, 112, 78, 245}, GOLD, 12)) act.diagForceLayer = 0;
        if (DrawFantasyButton({dp.x + 132, dp.y + 62, 112, 28}, "Combat", {124, 52, 42, 235}, {168, 72, 56, 245}, GOLD, 12)) act.diagForceLayer = 1;
        if (DrawFantasyButton({dp.x + 252, dp.y + 62, 112, 28}, "Boss", {76, 36, 86, 235}, {112, 54, 128, 245}, GOLD, 12)) act.diagForceLayer = 2;

        if (DrawFantasyButton({dp.x + 12, dp.y + 98, 68, 26}, "Sword", {48, 48, 66, 230}, {72, 72, 98, 245}, GOLD, 11)) act.diagPlaySfx = static_cast<int>(SfxKind::SwordSlash);
        if (DrawFantasyButton({dp.x + 84, dp.y + 98, 68, 26}, "Parry", {96, 78, 34, 230}, {136, 112, 48, 245}, GOLD, 11)) act.diagPlaySfx = static_cast<int>(SfxKind::ParryPing);
        if (DrawFantasyButton({dp.x + 156, dp.y + 98, 68, 26}, "Spell", {44, 76, 112, 230}, {64, 108, 158, 245}, GOLD, 11)) act.diagPlaySfx = static_cast<int>(SfxKind::SpellBurst);
        if (DrawFantasyButton({dp.x + 228, dp.y + 98, 64, 26}, "Hoof", {78, 56, 38, 230}, {112, 82, 54, 245}, GOLD, 11)) act.diagPlaySfx = static_cast<int>(SfxKind::HorseHoof);
        if (DrawFantasyButton({dp.x + 296, dp.y + 98, 68, 26}, "Drake", {138, 58, 28, 230}, {188, 78, 38, 245}, GOLD, 11)) act.diagPlaySfx = static_cast<int>(SfxKind::DrakefireRoar);

        if (DrawFantasyButton({dp.x + 12, dp.y + 132, 112, 28}, "Hero Quip", {46, 86, 98, 235}, {68, 122, 138, 245}, GOLD, 11)) act.diagHeroBark = true;
        if (DrawFantasyButton({dp.x + 132, dp.y + 132, 112, 28}, "Enemy Call", {112, 42, 46, 235}, {158, 58, 62, 245}, GOLD, 11)) act.diagEnemyBark = true;
        if (DrawFantasyButton({dp.x + 252, dp.y + 132, 112, 28}, "Roll Quest", {92, 68, 34, 235}, {132, 98, 48, 245}, GOLD, 11)) act.diagRollQuest = true;

        // Volume step controls + F9 Mute
        DrawText(TextFormat("Music: %.0f%%", settings.audio->MusicVolume() * 100.0f), static_cast<int>(dp.x + 14), static_cast<int>(dp.y + 174), 12, RAYWHITE);
        if (DrawFantasyButton({dp.x + 114, dp.y + 170, 32, 22}, "-", {44, 40, 56, 230}, {74, 68, 92, 245}, GOLD, 12)) act.diagMusicDelta = -0.1f;
        if (DrawFantasyButton({dp.x + 150, dp.y + 170, 32, 22}, "+", {44, 40, 56, 230}, {74, 68, 92, 245}, GOLD, 12)) act.diagMusicDelta = +0.1f;

        DrawText(TextFormat("SFX: %.0f%%", settings.audio->SfxVolume() * 100.0f), static_cast<int>(dp.x + 196), static_cast<int>(dp.y + 174), 12, RAYWHITE);
        if (DrawFantasyButton({dp.x + 278, dp.y + 170, 32, 22}, "-", {44, 40, 56, 230}, {74, 68, 92, 245}, GOLD, 12)) act.diagSfxDelta = -0.1f;
        if (DrawFantasyButton({dp.x + 314, dp.y + 170, 32, 22}, "+", {44, 40, 56, 230}, {74, 68, 92, 245}, GOLD, 12)) act.diagSfxDelta = +0.1f;

        DrawText(TextFormat("Voice: %.0f%%", settings.audio->VoiceVolume() * 100.0f), static_cast<int>(dp.x + 14), static_cast<int>(dp.y + 204), 12, RAYWHITE);
        if (DrawFantasyButton({dp.x + 114, dp.y + 200, 32, 22}, "-", {44, 40, 56, 230}, {74, 68, 92, 245}, GOLD, 12)) act.diagVoiceDelta = -0.1f;
        if (DrawFantasyButton({dp.x + 150, dp.y + 200, 32, 22}, "+", {44, 40, 56, 230}, {74, 68, 92, 245}, GOLD, 12)) act.diagVoiceDelta = +0.1f;
        if (DrawFantasyButton({dp.x + 196, dp.y + 198, 168, 26}, settings.audio->IsMuted() ? "UNMUTE [F9]" : "MUTE ALL [F9]",
                              settings.audio->IsMuted() ? Color{154, 46, 46, 240} : Color{48, 66, 92, 235},
                              {178, 72, 72, 245}, GOLD, 11)) act.toggleMute = true;

        const char* regName = (settings.audio->LastVoiceRegister() == VoiceRegisterKind::Hero) ? "Hero (Bright)"
                            : ((settings.audio->LastVoiceRegister() == VoiceRegisterKind::Npc) ? "NPC (Baritone)" : "Enemy (Gravel)");
        DrawText(TextFormat("Voice Register: %s", regName), static_cast<int>(dp.x + 14), static_cast<int>(dp.y + 236), 11, {168, 224, 255, 240});

        const ActiveBark* last = settings.dialogue->LatestSubtitle();
        DrawRectangleRounded({dp.x + 12, dp.y + 258, dp.width - 24, 44.0f}, 0.14f, 6, {34, 28, 46, 230});
        DrawText(last ? last->text.c_str() : "Click a button above to audition barks or audio.",
                 static_cast<int>(dp.x + 18), static_cast<int>(dp.y + 266), 10, RAYWHITE);
        DrawText("F5 Save | F7 Load | F9 Mute | F10 Unlock | F11 Debug | H Horse | G Drake",
                 static_cast<int>(dp.x + 14), static_cast<int>(dp.y + 314), 10, {212, 200, 178, 200});
        DrawText(TextFormat("View [F11]: %s | Fog: %.0f-%.0fm",
                            ShaderPipeline::DebugViewName(settings.debugView),
                            settings.fogStart, settings.fogEnd),
                 static_cast<int>(dp.x + 14), static_cast<int>(dp.y + 336), 11, {255, 226, 138, 235});
        DrawText(TextFormat("Cam: (%.1f, %.1f, %.1f)",
                            settings.camPos.x, settings.camPos.y, settings.camPos.z),
                 static_cast<int>(dp.x + 14), static_cast<int>(dp.y + 356), 11, {182, 224, 248, 225});
    }

    // --- Interactive K Skill Tree & 9-Weapon Loadout Overlay ---
    if (settings.skillMenuOpen) {
        DrawRectangle(0, 0, sw, sh, {10, 8, 18, 175});
        const Rectangle panel = {sw * 0.5f - 430.0f, sh * 0.5f - 255.0f, 860.0f, 510.0f};
        DrawRectangleRounded(panel, 0.05f, 8, {24, 18, 34, 248});
        DrawRectangleRoundedLinesEx(panel, 0.05f, 8, 2.0f, GOLD);

        DrawText(TextFormat("SKILL TREE & 9-WEAPON LOADOUT   (Skill Points: %d)", hs.skillPoints),
                 static_cast<int>(panel.x + 24), static_cast<int>(panel.y + 18), 20, GOLD);

        const auto& nodes = SkillTree::Nodes();
        for (int b = 0; b < 3; ++b) {
            const float colX = panel.x + 24.0f + b * 276.0f;
            DrawText(SkillTree::BranchName(static_cast<SkillBranch>(b)),
                     static_cast<int>(colX), static_cast<int>(panel.y + 52), 14, {245, 206, 118, 255});
            for (int t = 0; t < 3; ++t) {
                const auto& node = nodes[static_cast<size_t>(b * 3 + t)];
                const Rectangle nr = {colX, panel.y + 76.0f + t * 78.0f, 260.0f, 68.0f};
                const bool unlocked = hs.skillTree.IsUnlocked(node.id);
                const bool canBuy = hs.skillTree.CanUnlock(node.id, hs.skillPoints);
                const bool over = CheckCollisionPointRec(GetMousePosition(), nr);
                DrawRectangleRounded(nr, 0.14f, 6,
                                     unlocked ? Color{48, 96, 62, 235} : (canBuy ? (over ? Color{102, 74, 42, 245} : Color{72, 54, 34, 235}) : Color{36, 32, 46, 220}));
                DrawRectangleRoundedLinesEx(nr, 0.14f, 6, 1.8f, unlocked ? GREEN : (canBuy ? GOLD : GRAY));
                DrawText(node.name, static_cast<int>(nr.x + 10), static_cast<int>(nr.y + 8), 14, RAYWHITE);
                DrawText(node.desc, static_cast<int>(nr.x + 10), static_cast<int>(nr.y + 28), 11, LIGHTGRAY);
                DrawText(unlocked ? "UNLOCKED" : TextFormat("Cost: %d SP", node.cost),
                         static_cast<int>(nr.x + 10), static_cast<int>(nr.y + 46), 11, unlocked ? GREEN : GOLD);
                if (canBuy && over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) act.unlockSkillId = node.id;
            }
        }

        // 9-Weapon Loadout Rack
        DrawText("EQUIPPABLE WEAPONS (Click to Hot-Swap):", static_cast<int>(panel.x + 24), static_cast<int>(panel.y + 322), 14, GOLD);
        const auto& weapons = GetAllWeapons();
        for (int i = 0; i < WEAPON_COUNT; ++i) {
            const int row = i / 3;
            const int col = i % 3;
            const Rectangle wr = {panel.x + 24.0f + col * 274.0f, panel.y + 346.0f + row * 40.0f, 260.0f, 34.0f};
            const bool eq = (static_cast<int>(hs.weaponId) == i);
            if (DrawFantasyButton(wr, TextFormat("%s (%.0f dmg)", weapons[static_cast<size_t>(i)].shortName, weapons[static_cast<size_t>(i)].baseDamage),
                                  eq ? Color{62, 108, 152, 245} : Color{42, 36, 54, 230},
                                  {78, 118, 168, 245}, eq ? GOLD : Color{168, 154, 138, 160}, 12)) {
                act.equipWeaponId = i;
            }
        }

        if (DrawFantasyButton({panel.x + panel.width * 0.5f - 80.0f, panel.y + 466.0f, 160.0f, 34.0f},
                              "Close [K]", {64, 54, 78, 240}, {94, 78, 114, 245}, GOLD, 14)) {
            act.toggleSkillMenu = true;
        }
    }

    // --- Interactive Settings Overlay (Graphics, HD-2D Sprites & App Updates) ---
    if (settings.open) {
        DrawRectangle(0, 0, sw, sh, {12, 8, 18, 155});
        const bool hasUpdate = settings.updater && settings.updater->HasUpdate();
        const float panelH = hasUpdate ? 610.0f : 566.0f;
        const Rectangle panel = {sw * 0.5f - 220.0f, sh * 0.5f - panelH * 0.5f, 440.0f, panelH};
        DrawRectangleRounded(panel, 0.06f, 8, {26, 20, 36, 245});
        DrawRectangleRoundedLinesEx(panel, 0.06f, 8, 2.0f, GOLD);

        const char* heading = "SETTINGS & UPDATES";
        DrawText(heading, static_cast<int>(panel.x + (panel.width - MeasureText(heading, 20)) * 0.5f),
                 static_cast<int>(panel.y + 16), 20, GOLD);

        if (DrawFantasyButton({panel.x + 30.0f, panel.y + 52.0f, 380.0f, 34.0f},
                              TextFormat("Tier: %s", settings.tierName),
                              {48, 66, 98, 235}, {68, 92, 134, 245}, GOLD, 13)) act.toggleTier = true;
        if (DrawFantasyButton({panel.x + 30.0f, panel.y + 92.0f, 380.0f, 34.0f},
                              party.HasAICompanions() ? "Co-Op AI Party [F2]: ON (3 Teammates)" : "Co-Op AI Party [F2]: OFF (Solo)",
                              {52, 84, 68, 235}, {72, 112, 92, 245}, GOLD, 13)) act.toggleAiParty = true;
        if (DrawFantasyButton({panel.x + 30.0f, panel.y + 132.0f, 380.0f, 34.0f},
                              settings.hd2dSpritesEnabled ? "HD-2D Paper Chibi Sprites [F12]: ON" : "HD-2D Paper Chibi Sprites [F12]: OFF (3D Rig)",
                              {84, 62, 108, 235}, {112, 82, 144, 245}, GOLD, 13)) act.toggleHd2dSprites = true;
        if (DrawFantasyButton({panel.x + 30.0f, panel.y + 172.0f, 380.0f, 32.0f},
                              settings.touchHudEnabled ? "Touch Controls [F8]: ON" : "Touch Controls [F8]: OFF",
                              {64, 56, 92, 235}, {88, 76, 128, 245}, GOLD, 13)) act.toggleTouchHud = true;
        if (DrawFantasyButton({panel.x + 30.0f, panel.y + 210.0f, 184.0f, 32.0f},
                              settings.fxaaEnabled ? "FXAA: ON" : "FXAA: OFF",
                              {46, 48, 66, 235}, {68, 72, 98, 245}, GOLD, 13)) act.toggleFxaa = true;
        if (DrawFantasyButton({panel.x + 226.0f, panel.y + 210.0f, 184.0f, 32.0f},
                              settings.bloomEnabled ? "Bloom: ON" : "Bloom: OFF",
                              {46, 48, 66, 235}, {68, 72, 98, 245}, GOLD, 13)) act.toggleBloom = true;
        if (DrawFantasyButton({panel.x + 30.0f, panel.y + 248.0f, 380.0f, 32.0f},
                              settings.outlinesEnabled ? "3D Outlines: ON" : "3D Outlines: OFF",
                              {46, 48, 66, 235}, {68, 72, 98, 245}, GOLD, 13)) act.toggleOutlines = true;

        // --- App Updates Section ---
        const float uy = panel.y + 292.0f;
        const float uBoxH = hasUpdate ? 182.0f : 138.0f;
        DrawRectangleRounded({panel.x + 24.0f, uy, 392.0f, uBoxH}, 0.08f, 6, {34, 28, 48, 235});
        DrawRectangleRoundedLinesEx({panel.x + 24.0f, uy, 392.0f, uBoxH}, 0.08f, 6, 1.4f, {236, 204, 128, 175});
        DrawText("APP UPDATES", static_cast<int>(panel.x + 38), static_cast<int>(uy + 10), 14, GOLD);

        const char* instVer = settings.updater ? settings.updater->InstalledVersion().c_str() : APP_VERSION;
        const std::string latestStr = (settings.updater && !settings.updater->LatestVersion().empty())
            ? settings.updater->LatestVersion() : (settings.updater ? settings.updater->StatusLabel() : "Unknown");
        const std::string stLabel = settings.updater ? settings.updater->StatusLabel() : "Unavailable";
        DrawText(TextFormat("Installed: v%s  |  Latest: %s", instVer, latestStr.c_str()),
                 static_cast<int>(panel.x + 38), static_cast<int>(uy + 30), 12, RAYWHITE);
        DrawText(TextFormat("Status: %s (auto-check every 15m)", stLabel.c_str()),
                 static_cast<int>(panel.x + 38), static_cast<int>(uy + 48), 11,
                 hasUpdate ? Color{128, 248, 168, 255} : LIGHTGRAY);

        const bool autoOn = settings.updater && settings.updater->IsAutoUpdateEnabled();
        if (DrawFantasyButton({panel.x + 36.0f, uy + 70.0f, 368.0f, 30.0f},
                              autoOn ? "Auto-Update: ON (Safe on Idle / Next Load)" : "Auto-Update: OFF (Manual Only)",
                              autoOn ? Color{48, 86, 62, 235} : Color{72, 52, 58, 235},
                              {72, 118, 88, 245}, GOLD, 12)) act.toggleAutoUpdate = true;
        if (DrawFantasyButton({panel.x + 36.0f, uy + 106.0f, 368.0f, 28.0f}, "Check for Updates Now",
                              {52, 72, 108, 235}, {76, 102, 148, 245}, GOLD, 12)) act.checkUpdatesNow = true;
        if (hasUpdate) {
            if (DrawFantasyButton({panel.x + 36.0f, uy + 140.0f, 368.0f, 32.0f}, "Install / Download Update",
                                  {46, 134, 72, 245}, {68, 174, 98, 255}, GOLD, 13)) act.installUpdate = true;
        }

        const float by = uy + uBoxH + 14.0f;
        if (DrawFantasyButton({panel.x + 30.0f, by, 184.0f, 34.0f}, "Campfire Select",
                              {138, 82, 42, 235}, {178, 108, 56, 245}, GOLD, 14)) act.returnCampfire = true;
        if (DrawFantasyButton({panel.x + 226.0f, by, 184.0f, 34.0f}, "Resume",
                              {52, 118, 68, 235}, {72, 148, 92, 245}, GOLD, 14)) act.toggleSettings = true;
        if (DrawFantasyButton({panel.x + 120.0f, by + 42.0f, 200.0f, 32.0f}, "Quit Game",
                              {138, 46, 48, 235}, {178, 62, 64, 245}, GOLD, 14)) act.quitGame = true;
    }

    return act;
}

} // namespace ec
