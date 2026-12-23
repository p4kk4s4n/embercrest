#pragma once

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "raylib.h"

namespace ec {

struct TouchPointSample {
    int id = 0;
    Vector2 pos{0.0f, 0.0f};
};

struct TouchFrameOutput {
    Vector2 moveVec{0.0f, 0.0f}; // Normalized [-1..1] virtual joystick vector
    float camDeltaYaw = 0.0f;
    float camDeltaPitch = 0.0f;
    bool doubleTapLock = false;

    bool attackPressed = false;
    bool attackHeld = false;
    bool parryTapPressed = false;
    bool blockHeld = false;
    bool dodgeOrAscendPressed = false;
    bool dodgeOrAscendHeld = false;
    bool descendHeld = false;

    std::array<bool, 4> skillPressed{false, false, false, false};
    bool potionPressed = false;
    bool interactPressed = false;
    bool mountHorsePressed = false;
    bool mountDrakePressed = false;

    bool toggleMapPressed = false;
    bool toggleSkillsPressed = false;
    bool toggleJournalPressed = false;
    bool toggleFullscreenPressed = false;
    bool toggleMutePressed = false;

    bool ConsumedAnyButton() const {
        if (attackHeld || blockHeld || dodgeOrAscendHeld || descendHeld ||
            potionPressed || interactPressed || mountHorsePressed || mountDrakePressed ||
            toggleMapPressed || toggleSkillsPressed || toggleJournalPressed ||
            toggleFullscreenPressed || toggleMutePressed) return true;
        for (bool s : skillPressed) if (s) return true;
        return false;
    }
};

// Multi-touch dual-thumb virtual controller tracking independent finger IDs simultaneously.
// Feeds directly into Slot 0's PlayerInputFrame & CombatInput.
class TouchController {
public:
    void SetManualOverride(bool enabled) { manualOverride_ = enabled; }
    bool ManualOverride() const          { return manualOverride_; }
    void ToggleManualOverride()          { manualOverride_ = !manualOverride_; }

    // True when touch input was detected, running on a mobile browser UA, or F8 override is active.
    bool IsActive() const;

    // Pure CPU multi-touch step (headless-safe for CTest)
    TouchFrameOutput UpdateFromPoints(const std::vector<TouchPointSample>& pts,
                                      int screenW, int screenH,
                                      bool airborneOnDrake,
                                      bool horseUnlocked,
                                      bool drakeUnlocked,
                                      float dt);

    // Gathers live touch points from Raylib (or mouse fallback when F8 manualOverride is active)
    TouchFrameOutput UpdateFromRaylib(bool airborneOnDrake,
                                      bool horseUnlocked,
                                      bool drakeUnlocked,
                                      float dt);

    void Draw(int screenW, int screenH,
              bool airborneOnDrake,
              bool horseUnlocked,
              bool drakeUnlocked,
              bool nearInteractable,
              int potionCharges,
              int maxPotions,
              bool muted,
              float globalTime) const;

    int JoystickTouchId() const { return joystickTouchId_; }
    int CamStickTouchId() const { return camStickTouchId_; }
    int CameraTouchId() const   { return cameraTouchId_; }

private:
    enum class BtnId : uint8_t {
        Attack = 0,
        ParryBlock,
        DodgeAscend,
        LandDescend,
        Spell1,
        Spell2,
        Spell3,
        Spell4,
        Potion,
        Interact,
        Horse,
        Drake,
        TopMap,
        TopSkills,
        TopJournal,
        TopFullscreen,
        TopMute,
        Count
    };

    struct CircleBtn {
        BtnId id = BtnId::Attack;
        Vector2 center{0.0f, 0.0f};
        float radius = 34.0f;
        const char* label = "";
        bool visible = true;
    };

    static std::array<CircleBtn, static_cast<size_t>(BtnId::Count)> ComputeLayout(
        int screenW, int screenH, bool airborneOnDrake, bool horseUnlocked, bool drakeUnlocked);

    bool manualOverride_ = false;
    bool touchSeen_ = false;
    bool mobileUserAgent_ = false;
    bool uaChecked_ = false;

    int joystickTouchId_ = -1;
    Vector2 joystickAnchor_{118.0f, 580.0f};
    Vector2 joystickKnob_{118.0f, 580.0f};
    float joystickRadius_ = 68.0f;

    // Dedicated visible Right Virtual Camera Stick (continuous yaw/pitch rotation)
    int camStickTouchId_ = -1;
    Vector2 camStickAnchor_{1168.0f, 344.0f};
    Vector2 camStickKnob_{1168.0f, 344.0f};
    float camStickRadius_ = 52.0f;

    int cameraTouchId_ = -1;
    Vector2 lastCamPos_{0.0f, 0.0f};
    float lastCamTapTimer_ = 10.0f;
    float camTapHoldTimer_ = 0.0f;

    std::unordered_map<int, BtnId> activeBtnTouches_;
    std::array<bool, static_cast<size_t>(BtnId::Count)> prevBtnDown_{};
    std::array<bool, static_cast<size_t>(BtnId::Count)> curBtnDown_{};
};

} // namespace ec
