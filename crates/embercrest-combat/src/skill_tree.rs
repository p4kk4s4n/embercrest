use serde::{Deserialize, Serialize};

pub const SKILL_NODE_COUNT: usize = 9;

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum SkillBranch {
    #[default]
    MartialMastery = 0,
    ArcaneAndFaith = 1,
    RiderAndBeastbond = 2,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SkillNodeDef {
    pub id: usize,
    pub branch: SkillBranch,
    pub tier: u8,
    pub prereq_id: Option<usize>,
    pub name: &'static str,
    pub desc: &'static str,
    pub cost: i32,
}

pub const ALL_SKILL_NODES: [SkillNodeDef; SKILL_NODE_COUNT] = [
    SkillNodeDef {
        id: 0,
        branch: SkillBranch::MartialMastery,
        tier: 0,
        prereq_id: None,
        name: "Keen Edge",
        desc: "+15% Melee Damage",
        cost: 1,
    },
    SkillNodeDef {
        id: 1,
        branch: SkillBranch::MartialMastery,
        tier: 1,
        prereq_id: Some(0),
        name: "Iron Posture",
        desc: "+25% Posture Dmg & Guard",
        cost: 1,
    },
    SkillNodeDef {
        id: 2,
        branch: SkillBranch::MartialMastery,
        tier: 2,
        prereq_id: Some(1),
        name: "Riposte Executioner",
        desc: "+50% Riposte & +0.05s Parry",
        cost: 2,
    },
    SkillNodeDef {
        id: 3,
        branch: SkillBranch::ArcaneAndFaith,
        tier: 0,
        prereq_id: None,
        name: "Expanded Reservoir",
        desc: "+35 Max Mana & +3/s Regen",
        cost: 1,
    },
    SkillNodeDef {
        id: 4,
        branch: SkillBranch::ArcaneAndFaith,
        tier: 1,
        prereq_id: Some(3),
        name: "Empowered Runes",
        desc: "+22% Spell & Heal Power",
        cost: 1,
    },
    SkillNodeDef {
        id: 5,
        branch: SkillBranch::ArcaneAndFaith,
        tier: 2,
        prereq_id: Some(4),
        name: "Radiant Counter-Cast",
        desc: "Parry: +25 Mana & +35% Next Cast",
        cost: 2,
    },
    SkillNodeDef {
        id: 6,
        branch: SkillBranch::RiderAndBeastbond,
        tier: 0,
        prereq_id: None,
        name: "Swift Stirrups",
        desc: "+12% Foot & Mount Speed",
        cost: 1,
    },
    SkillNodeDef {
        id: 7,
        branch: SkillBranch::RiderAndBeastbond,
        tier: 1,
        prereq_id: Some(6),
        name: "Saddle Balance",
        desc: "+25% Mount Stamina & Guard",
        cost: 1,
    },
    SkillNodeDef {
        id: 8,
        branch: SkillBranch::RiderAndBeastbond,
        tier: 2,
        prereq_id: Some(7),
        name: "Drakefire Affinity",
        desc: "+30% AoE & Dragon Breath Power",
        cost: 2,
    },
];

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct SkillBonuses {
    pub melee_damage_mult: f32,
    pub posture_damage_mult: f32,
    pub guard_stability_mult: f32,
    pub riposte_damage_mult: f32,
    pub parry_window_bonus: f32,

    pub max_mana_bonus: f32,
    pub mana_regen_bonus: f32,
    pub spell_power_mult: f32,
    pub heal_power_mult: f32,
    pub parry_mana_restore: f32,
    pub counter_cast_bonus: f32,

    pub move_speed_mult: f32,
    pub mount_stamina_mult: f32,
    pub mounted_guard_mult: f32,
    pub aoe_radius_mult: f32,
    pub drake_breath_dmg_mult: f32,
}

impl Default for SkillBonuses {
    fn default() -> Self {
        Self {
            melee_damage_mult: 1.0,
            posture_damage_mult: 1.0,
            guard_stability_mult: 1.0,
            riposte_damage_mult: 1.0,
            parry_window_bonus: 0.0,
            max_mana_bonus: 0.0,
            mana_regen_bonus: 0.0,
            spell_power_mult: 1.0,
            heal_power_mult: 1.0,
            parry_mana_restore: 0.0,
            counter_cast_bonus: 0.0,
            move_speed_mult: 1.0,
            mount_stamina_mult: 1.0,
            mounted_guard_mult: 1.0,
            aoe_radius_mult: 1.0,
            drake_breath_dmg_mult: 1.0,
        }
    }
}

#[derive(Clone, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct SkillTree {
    unlocked: [bool; SKILL_NODE_COUNT],
}

impl SkillTree {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn reset(&mut self) {
        self.unlocked = [false; SKILL_NODE_COUNT];
    }

    pub fn is_unlocked(&self, node_id: usize) -> bool {
        self.unlocked.get(node_id).copied().unwrap_or(false)
    }

    pub fn can_unlock(&self, node_id: usize, skill_points: i32) -> bool {
        let Some(node) = ALL_SKILL_NODES.get(node_id) else {
            return false;
        };
        if self.unlocked[node_id] || skill_points < node.cost {
            return false;
        }
        if let Some(prereq) = node.prereq_id {
            if !self.is_unlocked(prereq) {
                return false;
            }
        }
        true
    }

    pub fn unlock(&mut self, node_id: usize, skill_points: &mut i32) -> bool {
        if !self.can_unlock(node_id, *skill_points) {
            return false;
        }
        let cost = ALL_SKILL_NODES[node_id].cost;
        *skill_points -= cost;
        self.unlocked[node_id] = true;
        true
    }

    pub fn unlocked_mask(&self) -> u32 {
        let mut mask = 0u32;
        for (i, &on) in self.unlocked.iter().enumerate() {
            if on {
                mask |= 1u32 << i;
            }
        }
        mask
    }

    pub fn set_unlocked_mask(&mut self, mask: u32) {
        for (i, slot) in self.unlocked.iter_mut().enumerate() {
            *slot = (mask & (1u32 << i)) != 0;
        }
    }

    pub fn nodes() -> &'static [SkillNodeDef; SKILL_NODE_COUNT] {
        &ALL_SKILL_NODES
    }

    pub const fn branch_name(branch: SkillBranch) -> &'static str {
        match branch {
            SkillBranch::MartialMastery => "MARTIAL MASTERY",
            SkillBranch::ArcaneAndFaith => "ARCANE & FAITH",
            SkillBranch::RiderAndBeastbond => "RIDER & BEASTBOND",
        }
    }

    pub fn compute_bonuses(&self) -> SkillBonuses {
        let mut b = SkillBonuses::default();
        if self.unlocked[0] {
            b.melee_damage_mult += 0.15;
        }
        if self.unlocked[1] {
            b.posture_damage_mult += 0.25;
            b.guard_stability_mult += 0.25;
        }
        if self.unlocked[2] {
            b.riposte_damage_mult += 0.50;
            b.parry_window_bonus += 0.05;
        }
        if self.unlocked[3] {
            b.max_mana_bonus += 35.0;
            b.mana_regen_bonus += 3.0;
        }
        if self.unlocked[4] {
            b.spell_power_mult += 0.22;
            b.heal_power_mult += 0.22;
        }
        if self.unlocked[5] {
            b.parry_mana_restore += 25.0;
            b.counter_cast_bonus += 0.35;
        }
        if self.unlocked[6] {
            b.move_speed_mult += 0.12;
        }
        if self.unlocked[7] {
            b.mount_stamina_mult += 0.25;
            b.mounted_guard_mult += 0.25;
        }
        if self.unlocked[8] {
            b.aoe_radius_mult += 0.30;
            b.drake_breath_dmg_mult += 0.30;
        }
        b
    }
}
