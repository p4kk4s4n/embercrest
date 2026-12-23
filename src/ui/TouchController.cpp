#include "ui/TouchController.hpp"

#include <algorithm>
#include <cmath>
#include "core/MathUtils.hpp"

#if defined(PLATFORM_WEB)
#include <emscripten.h>
#endif

namespace ec {

namespace {

bool HitCircle(Vector2 pt, Vector2 center, float radius) {
    const float dx = pt.x - center.x;
    const float dy = pt.y - center.y;
    return (dx * dx + dy * dy) <= (radius * radius);
}

bool DetectMobileUserAgent() {
#if defined(PLATFORM_WEB)
    return EM_ASM_INT({
        return (/Android|iPhone|iPad|iPod|Mobile|Tablet/i.test(navigator.userAgent)) ? 1 : 0;
    }) != 0;
#else
    return false;
#endif
}

} // namespace

bool TouchController::IsActive() const {
    if (manualOverride_) return true;
    if (touchSeen_) return true;
    if (mobileUserAgent_) return true;
    return false;
}

std::array<TouchController::CircleBtn, static_cast<size_t>(TouchController::BtnId::Count)>
TouchController::ComputeLayout(int screenW, int screenH, bool airborneOnDrake, bool horseUnlocked, bool drakeUnlocked) {
    const float sw = static_cast<float>(std::max(320, screenW));
    const float sh = static_cast<float>(std::max(240, screenH));
    const float s = ClampF(std::min(sw / 1280.0f, sh / 720.0f), 0.72f, 1.15f);

    std::array<CircleBtn, static_cast<size_t>(BtnId::Count)> b{};
    auto set = [&](BtnId id, float x, float y, float r, const char* lbl, bool vis = true) {
        b[static_cast<size_t>(id)] = {id, {x, y}, r * s, lbl, vis};
    };

    // Bottom-right primary combat arc
    set(BtnId::Attack,      sw - 96.0f * s,  sh - 104.0f * s, 46.0f, "ATK");
    set(BtnId::ParryBlock,  sw - 196.0f * s, sh - 82.0f * s,  38.0f, "PRY");
    set(BtnId::DodgeAscend, sw - 92.0f * s,  sh - 208.0f * s, 36.0f, airborneOnDrake ? "UP" : "DOD");
    set(BtnId::LandDescend, sw - 184.0f * s, sh - 186.0f * s, 32.0f, "LND", airborneOnDrake);

    // Curved class spell hotbar (1-4)
    set(BtnId::Spell1, sw - 284.0f * s, sh - 64.0f * s,  27.0f, "1");
    set(BtnId::Spell2, sw - 274.0f * s, sh - 134.0f * s, 27.0f, "2");
    set(BtnId::Spell3, sw - 252.0f * s, sh - 204.0f * s, 27.0f, "3");
    set(BtnId::Spell4, sw - 198.0f * s, sh - 262.0f * s, 27.0f, "4");

    // Utility buttons: Potion (Q), Interact/Talk/Mount (E), Horse (H), Sky-Drake (G)
    set(BtnId::Potion,   sw - 348.0f * s, sh - 64.0f * s,  26.0f, "Q");
    set(BtnId::Interact, sw - 118.0f * s, sh - 286.0f * s, 28.0f, "E");
    set(BtnId::Horse,    48.0f * s,       sh - 238.0f * s, 26.0f, "H", horseUnlocked || true);
    set(BtnId::Drake,    112.0f * s,      sh - 238.0f * s, 26.0f, "G", drakeUnlocked || true);

    // Top-bar touch icons (Map M, Skills K, Journal J, Fullscreen, Mute)
    const float ty = 34.0f * s;
    set(BtnId::TopMap,        sw - 250.0f * s, ty, 22.0f, "M");
    set(BtnId::TopSkills,     sw - 200.0f * s, ty, 22.0f, "K");
    set(BtnId::TopJournal,    sw - 150.0f * s, ty, 22.0f, "J");
    set(BtnId::TopFullscreen, sw - 100.0f * s, ty, 22.0f, "FS");
    set(BtnId::TopMute,       sw - 50.0f * s,  ty, 22.0f, "SND");

    return b;
}

TouchFrameOutput TouchController::UpdateFromPoints(const std::vector<TouchPointSample>& pts,
                                                   int screenW, int screenH,
                                                   bool airborneOnDrake,
                                                   bool horseUnlocked,
                                                   bool drakeUnlocked,
                                                   float dt) {
    TouchFrameOutput out{};
    prevBtnDown_ = curBtnDown_;
    curBtnDown_.fill(false);
    lastCamTapTimer_ += dt;

    const auto layout = ComputeLayout(screenW, screenH, airborneOnDrake, horseUnlocked, drakeUnlocked);
    const float sw = static_cast<float>(std::max(320, screenW));
    const float sh = static_cast<float>(std::max(240, screenH));
    const float s = ClampF(std::min(sw / 1280.0f, sh / 720.0f), 0.72f, 1.15f);
    joystickRadius_ = 68.0f * s;
    camStickRadius_ = 52.0f * s;
    const Vector2 defaultCamStick{sw - 112.0f * s, sh - 376.0f * s};

    // Track which active IDs are still touching
    auto findPt = [&](int id) -> const TouchPointSample* {
        for (const auto& p : pts) if (p.id == id) return &p;
        return nullptr;
    };

    if (joystickTouchId_ >= 0 && !findPt(joystickTouchId_)) {
        joystickTouchId_ = -1;
        joystickAnchor_ = {122.0f, sh - 118.0f};
        joystickKnob_ = joystickAnchor_;
    }

    if (camStickTouchId_ >= 0 && !findPt(camStickTouchId_)) {
        camStickTouchId_ = -1;
        camStickAnchor_ = defaultCamStick;
        camStickKnob_ = defaultCamStick;
    }

    if (cameraTouchId_ >= 0 && !findPt(cameraTouchId_)) {
        // Short tap inside camera zone checks for double-tap target lock-on
        if (camTapHoldTimer_ < 0.22f) {
            if (lastCamTapTimer_ < 0.34f) {
                out.doubleTapLock = true;
                lastCamTapTimer_ = 10.0f;
            } else {
                lastCamTapTimer_ = 0.0f;
            }
        }
        cameraTouchId_ = -1;
        camTapHoldTimer_ = 0.0f;
    }

    // Prune released button touches
    for (auto it = activeBtnTouches_.begin(); it != activeBtnTouches_.end();) {
        if (!findPt(it->first)) it = activeBtnTouches_.erase(it);
        else ++it;
    }

    // Assign new touch IDs cleanly (buttons first, then right camera stick, left joystick, right drag zone)
    for (const auto& p : pts) {
        if (p.id == joystickTouchId_ || p.id == camStickTouchId_ || p.id == cameraTouchId_ || activeBtnTouches_.count(p.id) > 0) {
            continue;
        }
        bool claimed = false;
        for (const auto& btn : layout) {
            if (!btn.visible) continue;
            if (HitCircle(p.pos, btn.center, btn.radius * 1.14f)) {
                activeBtnTouches_[p.id] = btn.id;
                claimed = true;
                break;
            }
        }
        if (claimed) continue;

        if (camStickTouchId_ < 0 && HitCircle(p.pos, defaultCamStick, camStickRadius_ * 1.25f)) {
            camStickTouchId_ = p.id;
            camStickAnchor_ = defaultCamStick;
            camStickKnob_ = p.pos;
        } else if (p.pos.x < sw * 0.44f && p.pos.y > sh * 0.36f && joystickTouchId_ < 0) {
            joystickTouchId_ = p.id;
            joystickAnchor_ = {ClampF(p.pos.x, 86.0f, sw * 0.34f), ClampF(p.pos.y, sh * 0.50f, sh - 86.0f)};
            joystickKnob_ = p.pos;
        } else if (cameraTouchId_ < 0) {
            cameraTouchId_ = p.id;
            lastCamPos_ = p.pos;
            camTapHoldTimer_ = 0.0f;
        }
    }

    // Evaluate left movement joystick
    if (const TouchPointSample* jp = findPt(joystickTouchId_)) {
        const float dx = jp->pos.x - joystickAnchor_.x;
        const float dy = jp->pos.y - joystickAnchor_.y;
        const float dist = std::sqrt(dx * dx + dy * dy);
        const float clamped = std::min(dist, joystickRadius_);
        if (dist > 0.001f) {
            joystickKnob_ = {joystickAnchor_.x + (dx / dist) * clamped,
                             joystickAnchor_.y + (dy / dist) * clamped};
            const float norm = clamped / joystickRadius_;
            if (norm > 0.12f) {
                const float scaled = (norm - 0.12f) / 0.88f;
                out.moveVec = {(dx / dist) * scaled, -(dy / dist) * scaled}; // x=right, y=forward
            }
        }
    } else {
        joystickAnchor_ = {122.0f, sh - 118.0f};
        joystickKnob_ = joystickAnchor_;
    }

    // Evaluate dedicated right virtual camera stick (continuous yaw/pitch rotation)
    if (const TouchPointSample* rcp = findPt(camStickTouchId_)) {
        const float dx = rcp->pos.x - camStickAnchor_.x;
        const float dy = rcp->pos.y - camStickAnchor_.y;
        const float dist = std::sqrt(dx * dx + dy * dy);
        const float clamped = std::min(dist, camStickRadius_);
        if (dist > 0.001f) {
            camStickKnob_ = {camStickAnchor_.x + (dx / dist) * clamped,
                             camStickAnchor_.y + (dy / dist) * clamped};
            const float norm = clamped / camStickRadius_;
            if (norm > 0.10f) {
                const float scaled = (norm - 0.10f) / 0.90f;
                const float sx = (dx / dist) * scaled;
                const float sy = (dy / dist) * scaled;
                out.camDeltaYaw   += -sx * 2.6f * dt;
                out.camDeltaPitch +=  sy * 1.8f * dt;
            }
        }
    } else {
        camStickAnchor_ = defaultCamStick;
        camStickKnob_ = defaultCamStick;
    }

    // Evaluate camera drag zone (additive with right camera stick)
    if (const TouchPointSample* cp = findPt(cameraTouchId_)) {
        camTapHoldTimer_ += dt;
        const float dx = cp->pos.x - lastCamPos_.x;
        const float dy = cp->pos.y - lastCamPos_.y;
        out.camDeltaYaw   += -dx * 0.0075f;
        out.camDeltaPitch +=  dy * 0.0058f;
        lastCamPos_ = cp->pos;
    }

    // Evaluate held/pressed buttons
    for (const auto& kv : activeBtnTouches_) {
        curBtnDown_[static_cast<size_t>(kv.second)] = true;
    }
    auto down = [&](BtnId id) { return curBtnDown_[static_cast<size_t>(id)]; };
    auto pressed = [&](BtnId id) { return curBtnDown_[static_cast<size_t>(id)] && !prevBtnDown_[static_cast<size_t>(id)]; };

    out.attackHeld = down(BtnId::Attack);
    out.attackPressed = pressed(BtnId::Attack);
    out.blockHeld = down(BtnId::ParryBlock);
    out.parryTapPressed = pressed(BtnId::ParryBlock);
    out.dodgeOrAscendHeld = down(BtnId::DodgeAscend);
    out.dodgeOrAscendPressed = pressed(BtnId::DodgeAscend);
    out.descendHeld = down(BtnId::LandDescend);

    out.skillPressed[0] = pressed(BtnId::Spell1);
    out.skillPressed[1] = pressed(BtnId::Spell2);
    out.skillPressed[2] = pressed(BtnId::Spell3);
    out.skillPressed[3] = pressed(BtnId::Spell4);
    out.potionPressed = pressed(BtnId::Potion);
    out.interactPressed = pressed(BtnId::Interact);
    out.mountHorsePressed = pressed(BtnId::Horse);
    out.mountDrakePressed = pressed(BtnId::Drake);
    out.toggleMapPressed = pressed(BtnId::TopMap);
    out.toggleSkillsPressed = pressed(BtnId::TopSkills);
    out.toggleJournalPressed = pressed(BtnId::TopJournal);
    out.toggleFullscreenPressed = pressed(BtnId::TopFullscreen);
    out.toggleMutePressed = pressed(BtnId::TopMute);

    return out;
}

TouchFrameOutput TouchController::UpdateFromRaylib(bool airborneOnDrake,
                                                   bool horseUnlocked,
                                                   bool drakeUnlocked,
                                                   float dt) {
    if (!uaChecked_) {
        uaChecked_ = true;
        mobileUserAgent_ = DetectMobileUserAgent();
    }

    const int tc = GetTouchPointCount();
    if (tc > 0) touchSeen_ = true;

    std::vector<TouchPointSample> pts;
    pts.reserve(static_cast<size_t>(tc + 1));
    for (int i = 0; i < tc; ++i) {
        pts.push_back({GetTouchPointId(i), GetTouchPosition(i)});
    }
    // Allow testing touch HUD with mouse on PC when F8 manual override is enabled
    if (tc == 0 && manualOverride_ && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        pts.push_back({9999, GetMousePosition()});
    }

    if (!IsActive()) return TouchFrameOutput{};
    return UpdateFromPoints(pts, GetScreenWidth(), GetScreenHeight(), airborneOnDrake, horseUnlocked, drakeUnlocked, dt);
}

void TouchController::Draw(int screenW, int screenH,
                           bool airborneOnDrake,
                           bool horseUnlocked,
                           bool drakeUnlocked,
                           bool nearInteractable,
                           int potionCharges,
                           int maxPotions,
                           bool muted,
                           float globalTime) const {
    if (!IsActive()) return;
    const auto layout = ComputeLayout(screenW, screenH, airborneOnDrake, horseUnlocked, drakeUnlocked);

    // Left virtual joystick ring + thumb knob
    DrawCircleV(joystickAnchor_, joystickRadius_, {24, 20, 34, 108});
    DrawCircleLines(static_cast<int>(joystickAnchor_.x), static_cast<int>(joystickAnchor_.y), joystickRadius_, {245, 214, 138, 175});
    DrawCircleV(joystickKnob_, joystickRadius_ * 0.40f, {245, 214, 138, 165});
    DrawCircleLines(static_cast<int>(joystickKnob_.x), static_cast<int>(joystickKnob_.y), joystickRadius_ * 0.40f, WHITE);

    // Right virtual camera stick ring + thumb knob (continuous yaw/pitch rotation)
    DrawCircleV(camStickAnchor_, camStickRadius_, {24, 20, 34, 108});
    DrawCircleLines(static_cast<int>(camStickAnchor_.x), static_cast<int>(camStickAnchor_.y), camStickRadius_, {142, 212, 255, 180});
    DrawCircleV(camStickKnob_, camStickRadius_ * 0.38f, {142, 212, 255, 165});
    DrawCircleLines(static_cast<int>(camStickKnob_.x), static_cast<int>(camStickKnob_.y), camStickRadius_ * 0.38f, WHITE);
    const int cw = MeasureText("CAM", 11);
    DrawText("CAM", static_cast<int>(camStickAnchor_.x - cw * 0.5f), static_cast<int>(camStickAnchor_.y - camStickRadius_ - 14.0f), 11, {200, 232, 255, 210});

    const float pulse = 0.85f + 0.15f * std::sin(globalTime * 6.0f);
    for (const auto& btn : layout) {
        if (!btn.visible) continue;
        const bool isDown = curBtnDown_[static_cast<size_t>(btn.id)];
        Color fill{34, 28, 46, isDown ? static_cast<unsigned char>(215) : static_cast<unsigned char>(145)};
        Color ring{236, 204, 128, 195};

        if (btn.id == BtnId::Attack) fill = isDown ? Color{216, 86, 48, 225} : Color{168, 64, 38, 170};
        else if (btn.id == BtnId::ParryBlock) fill = isDown ? Color{68, 138, 218, 225} : Color{44, 96, 158, 165};
        else if (btn.id == BtnId::Potion) fill = (potionCharges > 0) ? Color{44, 132, 74, 180} : Color{48, 42, 48, 130};
        else if (btn.id == BtnId::Interact && nearInteractable) {
            fill = ScaleColor({214, 158, 36, 230}, pulse);
            ring = GOLD;
        } else if (btn.id == BtnId::Horse && !horseUnlocked) {
            fill.a = 72; ring.a = 90;
        } else if (btn.id == BtnId::Drake && !drakeUnlocked) {
            fill.a = 72; ring.a = 90;
        }

        DrawCircleV(btn.center, btn.radius, fill);
        DrawCircleLines(static_cast<int>(btn.center.x), static_cast<int>(btn.center.y), btn.radius, ring);

        const char* txt = btn.label;
        if (btn.id == BtnId::Potion) txt = TextFormat("%d/%d", potionCharges, maxPotions);
        else if (btn.id == BtnId::TopMute) txt = muted ? "OFF" : "SND";
        const int fs = (btn.radius >= 35.0f) ? 16 : 12;
        const int tw = MeasureText(txt, fs);
        DrawText(txt, static_cast<int>(btn.center.x - tw * 0.5f), static_cast<int>(btn.center.y - fs * 0.5f), fs, RAYWHITE);
    }
}

} // namespace ec
