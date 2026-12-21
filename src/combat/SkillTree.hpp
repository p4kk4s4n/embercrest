#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ec {

enum class SkillBranch : uint8_t {
    MartialMastery    = 0,
    ArcaneAndFaith    = 1,
    RiderAndBeastbond = 2
};

struct SkillNodeDef {
    int id = 0; // 0..8
    SkillBranch branch = SkillBranch::MartialMastery;
    int tier = 0; // 0..2
    int prereqId = -1;
    const char* name = "";
    const char* desc = "";
    int cost = 1;
};

struct SkillBonuses {
    // Martial Mastery
    float meleeDamageMult    = 1.0f;
    float postureDamageMult  = 1.0f;
    float guardStabilityMult = 1.0f;
    float riposteDamageMult  = 1.0f;
    float parryWindowBonus   = 0.0f;

    // Arcane & Faith
    float maxManaBonus       = 0.0f;
    float manaRegenBonus     = 0.0f;
    float spellPowerMult     = 1.0f;
    float healPowerMult      = 1.0f;
    float parryManaRestore   = 0.0f;
    float counterCastBonus   = 0.0f;

    // Rider & Beastbond (pre-wired for Phase 6 mounts & dragon flight)
    float moveSpeedMult       = 1.0f;
    float mountStaminaMult    = 1.0f;
    float mountedGuardMult    = 1.0f;
    float aoeRadiusMult       = 1.0f;
    float drakeBreathDmgMult  = 1.0f;
};

class SkillTree {
public:
    void Reset();
    bool IsUnlocked(int nodeId) const;
    bool CanUnlock(int nodeId, int skillPoints) const;
    bool Unlock(int nodeId, int& skillPoints);
    uint32_t GetUnlockedMask() const {
        uint32_t m = 0;
        for (int i = 0; i < 9; ++i) if (unlocked_[static_cast<size_t>(i)]) m |= (1u << i);
        return m;
    }
    void SetUnlockedMask(uint32_t mask) {
        for (int i = 0; i < 9; ++i) unlocked_[static_cast<size_t>(i)] = ((mask & (1u << i)) != 0);
    }

    static const std::array<SkillNodeDef, 9>& Nodes();
    static const char* BranchName(SkillBranch branch);
    SkillBonuses ComputeBonuses() const;

private:
    std::array<bool, 9> unlocked_{};
};

} // namespace ec
