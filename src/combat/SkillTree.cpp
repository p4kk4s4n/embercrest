#include "combat/SkillTree.hpp"

namespace ec {

const std::array<SkillNodeDef, 9>& SkillTree::Nodes() {
    static const std::array<SkillNodeDef, 9> kNodes = {{
        // Branch 0: Martial Mastery
        {0, SkillBranch::MartialMastery, 0, -1, "Keen Edge",           "+15% Melee Damage",                1},
        {1, SkillBranch::MartialMastery, 1,  0, "Iron Posture",        "+25% Posture Dmg & Guard",         1},
        {2, SkillBranch::MartialMastery, 2,  1, "Riposte Executioner", "+50% Riposte & +0.05s Parry",      2},

        // Branch 1: Arcane & Faith
        {3, SkillBranch::ArcaneAndFaith, 0, -1, "Expanded Reservoir",  "+35 Max Mana & +3/s Regen",        1},
        {4, SkillBranch::ArcaneAndFaith, 1,  3, "Empowered Runes",     "+22% Spell & Heal Power",          1},
        {5, SkillBranch::ArcaneAndFaith, 2,  4, "Radiant Counter-Cast","Parry: +25 Mana & +35% Next Cast", 2},

        // Branch 2: Rider & Beastbond (pre-wired for Phase 6 Horse & Dragon mounts)
        {6, SkillBranch::RiderAndBeastbond, 0, -1, "Swift Stirrups",     "+12% Foot & Mount Speed",        1},
        {7, SkillBranch::RiderAndBeastbond, 1,  6, "Saddle Balance",     "+25% Mount Stamina & Guard",       1},
        {8, SkillBranch::RiderAndBeastbond, 2,  7, "Drakefire Affinity", "+30% AoE & Dragon Breath Power",   2}
    }};
    return kNodes;
}

const char* SkillTree::BranchName(SkillBranch branch) {
    switch (branch) {
        case SkillBranch::MartialMastery:    return "MARTIAL MASTERY";
        case SkillBranch::ArcaneAndFaith:    return "ARCANE & FAITH";
        case SkillBranch::RiderAndBeastbond: return "RIDER & BEASTBOND";
    }
    return "SKILLS";
}

void SkillTree::Reset() {
    unlocked_.fill(false);
}

bool SkillTree::IsUnlocked(int nodeId) const {
    if (nodeId < 0 || nodeId >= 9) return false;
    return unlocked_[static_cast<size_t>(nodeId)];
}

bool SkillTree::CanUnlock(int nodeId, int skillPoints) const {
    if (nodeId < 0 || nodeId >= 9) return false;
    if (unlocked_[static_cast<size_t>(nodeId)]) return false;
    const SkillNodeDef& node = Nodes()[static_cast<size_t>(nodeId)];
    if (skillPoints < node.cost) return false;
    if (node.prereqId >= 0 && !unlocked_[static_cast<size_t>(node.prereqId)]) return false;
    return true;
}

bool SkillTree::Unlock(int nodeId, int& skillPoints) {
    if (!CanUnlock(nodeId, skillPoints)) return false;
    const SkillNodeDef& node = Nodes()[static_cast<size_t>(nodeId)];
    skillPoints -= node.cost;
    unlocked_[static_cast<size_t>(nodeId)] = true;
    return true;
}

SkillBonuses SkillTree::ComputeBonuses() const {
    SkillBonuses b{};
    if (unlocked_[0]) { b.meleeDamageMult += 0.15f; }
    if (unlocked_[1]) { b.postureDamageMult += 0.25f; b.guardStabilityMult += 0.25f; }
    if (unlocked_[2]) { b.riposteDamageMult += 0.50f; b.parryWindowBonus += 0.05f; }

    if (unlocked_[3]) { b.maxManaBonus += 35.0f; b.manaRegenBonus += 3.0f; }
    if (unlocked_[4]) { b.spellPowerMult += 0.22f; b.healPowerMult += 0.22f; }
    if (unlocked_[5]) { b.parryManaRestore += 25.0f; b.counterCastBonus += 0.35f; }

    if (unlocked_[6]) { b.moveSpeedMult += 0.12f; }
    if (unlocked_[7]) { b.mountStaminaMult += 0.25f; b.mountedGuardMult += 0.25f; }
    if (unlocked_[8]) { b.aoeRadiusMult += 0.30f; b.drakeBreathDmgMult += 0.30f; }
    return b;
}

} // namespace ec
