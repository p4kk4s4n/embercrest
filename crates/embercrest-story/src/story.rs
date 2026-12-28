use embercrest_combat::weapons::get_weapon_def;
use embercrest_core::types::{AshfangTier, NpcArchetype, QuestBeacon, WeaponId, WEAPON_COUNT};
use embercrest_world::camps::CampZone;
use embercrest_world::npcs::{NpcManager, NpcUnit};
use glam::Vec3;
use serde::{Deserialize, Serialize};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum QuestObjectiveKind {
    #[default]
    ClearOuterCamp = 0,
    DefeatShieldBrute = 1,
    ClearMidPalisade = 2,
    DefeatCultistCourier = 3,
    DefeatDreadBoarCaptain = 4,
    BreakDrakesChains = 5,
    SlayWarlordMalakor = 6,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum QuestStatus {
    #[default]
    Locked = 0,
    Available = 1,
    Active = 2,
    ReadyToTurnIn = 3,
    Completed = 4,
}

#[derive(Clone, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct QuestState {
    pub id: i32,
    pub title: String,
    pub description: String,
    pub giver_dialogue: String,
    pub turn_in_dialogue: String,
    pub objective: QuestObjectiveKind,
    pub giver_archetype: NpcArchetype,
    pub is_story_quest: bool,
    pub required_count: i32,
    pub current_count: i32,
    pub reward_xp: i32,
    pub reward_gold: i32,
    pub reward_clue_index: Option<usize>,
    pub reward_blueprint: bool,
    pub is_procedural: bool,
    pub village_id: Option<i32>,
    pub target_pos: Vec3,
    pub status: QuestStatus,
}

#[derive(Clone, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct ClueRelic {
    pub id: usize,
    pub name: String,
    pub detail: String,
    pub collected: bool,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct StorySaveData {
    pub gold: i32,
    pub blueprints: i32,
    pub potion_upgrade_level: i32,
    pub potion_charges: i32,
    pub forge_tiers: [i32; WEAPON_COUNT],
    pub clue_mask: u16,
    pub regional_camps_revealed: bool,
    pub epilogue_triggered: bool,
    pub quests: Vec<QuestState>,
}

struct QuestSeed {
    id: i32,
    title: &'static str,
    description: &'static str,
    giver_dialogue: &'static str,
    turn_in_dialogue: &'static str,
    objective: QuestObjectiveKind,
    giver_archetype: NpcArchetype,
    is_story_quest: bool,
    required_count: i32,
    reward_xp: i32,
    reward_gold: i32,
    reward_clue_index: Option<usize>,
    reward_blueprint: bool,
    status: QuestStatus,
}

#[derive(Clone, Debug)]
pub struct VengeanceStoryManager {
    quests: Vec<QuestState>,
    clues: Vec<ClueRelic>,
    gold: i32,
    weapon_blueprints: i32,
    weapon_forge_tier: [i32; WEAPON_COUNT],
    potion_charges: i32,
    max_potion_charges: i32,
    potion_heal_amount: f32,
    potion_upgrade_level: i32,
    regional_camps_revealed: bool,
    milestone3_fired: bool,
    milestone6_fired: bool,
    milestone9_fired: bool,
    drake_quest_staged: bool,
    epilogue_triggered: bool,
    epilogue_dismissed: bool,
}

impl Default for VengeanceStoryManager {
    fn default() -> Self {
        Self::new()
    }
}

impl VengeanceStoryManager {
    pub fn new() -> Self {
        let mut s = Self {
            quests: Vec::new(),
            clues: Vec::new(),
            gold: 60,
            weapon_blueprints: 1,
            weapon_forge_tier: [1; WEAPON_COUNT],
            potion_charges: 3,
            max_potion_charges: 3,
            potion_heal_amount: 55.0,
            potion_upgrade_level: 0,
            regional_camps_revealed: false,
            milestone3_fired: false,
            milestone6_fired: false,
            milestone9_fired: false,
            drake_quest_staged: false,
            epilogue_triggered: false,
            epilogue_dismissed: false,
        };
        s.init();
        s
    }

    pub fn init(&mut self) {
        self.quests.clear();
        self.clues.clear();
        self.weapon_forge_tier = [1; WEAPON_COUNT];
        self.gold = 60;
        self.weapon_blueprints = 1;
        self.potion_charges = 3;
        self.max_potion_charges = 3;
        self.potion_heal_amount = 55.0;
        self.potion_upgrade_level = 0;
        self.regional_camps_revealed = false;
        self.milestone3_fired = false;
        self.milestone6_fired = false;
        self.milestone9_fired = false;
        self.drake_quest_staged = false;
        self.epilogue_triggered = false;
        self.epilogue_dismissed = false;

        let clue_defs = [
            (
                "Scorched Supply Manifest",
                "Black-wolf crate manifest stamped near Oakhaven's burned mill.",
            ),
            (
                "Ashfang Cipher Seal",
                "Wax seal bearing the twin-fang wolf crest of the Ashfang Legion.",
            ),
            (
                "Charred Banner Fragment",
                "Crimson war-banner scrap woven with volcanic ember thread.",
            ),
            (
                "Stolen Forge Ledger",
                "Lists iron shipments seized from midland villages for a NE foundry.",
            ),
            (
                "Captive's Marching Order",
                "Orders prisoners marched past the central river stone bridge.",
            ),
            (
                "Cultist March Map",
                "Hex-Pyre route diagram converging on the NE volcanic caldera.",
            ),
            (
                "Dread-Boar War-Horn Sigil",
                "High-rank officer crest carrying Warlord Malakor's muster call.",
            ),
            (
                "Obsidian Gate Key-Shard",
                "Glowing basalt fragment resonating with the Stronghold's outer seal.",
            ),
            (
                "Malakor's Blood-Oath Scroll",
                "Signed command ordering Oakhaven razed — the final proof of vengeance.",
            ),
        ];
        for (id, (name, detail)) in clue_defs.iter().enumerate() {
            self.clues.push(ClueRelic {
                id,
                name: (*name).to_string(),
                detail: (*detail).to_string(),
                collected: false,
            });
        }

        let seeds = [
            QuestSeed {
                id: 0,
                title: "Clear Nearby Raider Ambush",
                description: "Clear 1 Ashfang Outer Scout Camp near Oakhaven.",
                giver_dialogue: "Oakhaven burned beneath the wolf banner. Drive off those scouts!",
                turn_in_dialogue: "May Oakhaven's embers guide us. Seek out more clues!",
                objective: QuestObjectiveKind::ClearOuterCamp,
                giver_archetype: NpcArchetype::VillageElder,
                is_story_quest: true,
                required_count: 1,
                reward_xp: 140,
                reward_gold: 55,
                reward_clue_index: Some(0),
                reward_blueprint: false,
                status: QuestStatus::Available,
            },
            QuestSeed {
                id: 1,
                title: "Reclaim Stolen Forge Ingots",
                description: "Defeat 2 Ironhide Shield-Brutes guarding stolen village iron.",
                giver_dialogue: "Ashfang Shield-Brutes took our best iron! Crack their shields.",
                turn_in_dialogue: "Good steel rings true! Take this Weapon Blueprint.",
                objective: QuestObjectiveKind::DefeatShieldBrute,
                giver_archetype: NpcArchetype::StoutBlacksmith,
                is_story_quest: false,
                required_count: 2,
                reward_xp: 180,
                reward_gold: 85,
                reward_clue_index: Some(3),
                reward_blueprint: true,
                status: QuestStatus::Available,
            },
            QuestSeed {
                id: 2,
                title: "Rescue Captive Villagers",
                description: "Clear 1 Mid-Zone Palisade Outpost to free captive villagers.",
                giver_dialogue: "Neighbors were dragged to a palisade outpost! Free them.",
                turn_in_dialogue: "Thank the meadows, they're safe! One hid these orders.",
                objective: QuestObjectiveKind::ClearMidPalisade,
                giver_archetype: NpcArchetype::MeadowHerbalist,
                is_story_quest: true,
                required_count: 1,
                reward_xp: 210,
                reward_gold: 90,
                reward_clue_index: Some(4),
                reward_blueprint: false,
                status: QuestStatus::Available,
            },
            QuestSeed {
                id: 3,
                title: "Intercept Cultist Courier",
                description: "Defeat 1 Hex-Pyre Cultist carrying Ashfang battle dispatches.",
                giver_dialogue: "My spyglass caught a crimson cultist! Seize the march map.",
                turn_in_dialogue: "Brilliant work! I'll mark the Ashfang camps on your map.",
                objective: QuestObjectiveKind::DefeatCultistCourier,
                giver_archetype: NpcArchetype::WayfinderScout,
                is_story_quest: true,
                required_count: 1,
                reward_xp: 220,
                reward_gold: 100,
                reward_clue_index: Some(5),
                reward_blueprint: false,
                status: QuestStatus::Available,
            },
            QuestSeed {
                id: 4,
                title: "Bounty: Dread-Boar Captain",
                description: "Defeat 1 Dread-Boar Outrider in the perimeter war-camps.",
                giver_dialogue: "The Guild places a royal bounty on the armored boar captain.",
                turn_in_dialogue: "A legend of Sunspire Bastion! Here's your gold and sigil.",
                objective: QuestObjectiveKind::DefeatDreadBoarCaptain,
                giver_archetype: NpcArchetype::TownGuildmaster,
                is_story_quest: true,
                required_count: 1,
                reward_xp: 280,
                reward_gold: 160,
                reward_clue_index: Some(6),
                reward_blueprint: true,
                status: QuestStatus::Available,
            },
            QuestSeed {
                id: 5,
                title: "Break the Drake's Chains",
                description: "Clear 1 Perimeter War-Camp to prepare the Dragon Roost.",
                giver_dialogue: "Break the Ashfang war-camp so the drake answers our whistle.",
                turn_in_dialogue: "The skies are opening! Ride the flame above the Stronghold!",
                objective: QuestObjectiveKind::BreakDrakesChains,
                giver_archetype: NpcArchetype::SkyCragDragonKeeper,
                is_story_quest: true,
                required_count: 1,
                reward_xp: 320,
                reward_gold: 140,
                reward_clue_index: Some(7),
                reward_blueprint: false,
                status: QuestStatus::Locked,
            },
            QuestSeed {
                id: 6,
                title: "Storm Ashfang Stronghold",
                description: "Defeat Warlord Malakor inside the Ashfang Stronghold Inner Keep.",
                giver_dialogue: "The outer gate seal shatters — bring justice to Malakor!",
                turn_in_dialogue: "Oakhaven is avenged at last!",
                objective: QuestObjectiveKind::SlayWarlordMalakor,
                giver_archetype: NpcArchetype::VillageElder,
                is_story_quest: true,
                required_count: 1,
                reward_xp: 800,
                reward_gold: 400,
                reward_clue_index: None,
                reward_blueprint: true,
                status: QuestStatus::Locked,
            },
        ];

        for seed in seeds {
            self.quests.push(QuestState {
                id: seed.id,
                title: seed.title.to_string(),
                description: seed.description.to_string(),
                giver_dialogue: seed.giver_dialogue.to_string(),
                turn_in_dialogue: seed.turn_in_dialogue.to_string(),
                objective: seed.objective,
                giver_archetype: seed.giver_archetype,
                is_story_quest: seed.is_story_quest,
                required_count: seed.required_count,
                current_count: 0,
                reward_xp: seed.reward_xp,
                reward_gold: seed.reward_gold,
                reward_clue_index: seed.reward_clue_index,
                reward_blueprint: seed.reward_blueprint,
                is_procedural: false,
                village_id: None,
                target_pos: Vec3::ZERO,
                status: seed.status,
            });
        }
    }

    pub fn find_quest_by_id(&self, quest_id: i32) -> Option<&QuestState> {
        self.quests.iter().find(|q| q.id == quest_id)
    }

    pub fn find_quest_by_id_mut(&mut self, quest_id: i32) -> Option<&mut QuestState> {
        self.quests.iter_mut().find(|q| q.id == quest_id)
    }

    pub fn find_quest_for_npc(&self, npc: &NpcUnit) -> Option<&QuestState> {
        if let Some(q) = self
            .quests
            .iter()
            .find(|q| q.giver_archetype == npc.archetype && q.status == QuestStatus::ReadyToTurnIn)
        {
            return Some(q);
        }
        if let Some(pq_id) = npc.primary_quest_id {
            if let Some(pq) = self.find_quest_by_id(pq_id) {
                if pq.status != QuestStatus::Completed {
                    return Some(pq);
                }
            }
        }
        if let Some(q) = self.quests.iter().find(|q| {
            q.giver_archetype == npc.archetype
                && q.status != QuestStatus::Completed
                && q.status != QuestStatus::Locked
        }) {
            return Some(q);
        }
        self.find_quest_by_id(npc.primary_quest_id.unwrap_or(0))
    }

    pub fn accept_quest(&mut self, quest_id: i32) -> bool {
        let Some(q) = self.find_quest_by_id_mut(quest_id) else {
            return false;
        };
        if q.status != QuestStatus::Available {
            return false;
        }
        q.status = QuestStatus::Active;
        true
    }

    pub fn turn_in_quest(&mut self, quest_id: i32) -> Option<(i32, String)> {
        let (xp, gold, blueprint, obj, clue_idx, title) = {
            let q = self.find_quest_by_id_mut(quest_id)?;
            if q.status != QuestStatus::ReadyToTurnIn {
                return None;
            }
            q.status = QuestStatus::Completed;
            (
                q.reward_xp,
                q.reward_gold,
                q.reward_blueprint,
                q.objective,
                q.reward_clue_index,
                q.title.clone(),
            )
        };
        self.gold += gold;
        if blueprint {
            self.weapon_blueprints += 1;
        }
        if obj == QuestObjectiveKind::BreakDrakesChains {
            self.drake_quest_staged = true;
        }
        let mut msg = format!("COMPLETED: {} (+{}g)", title, gold);
        if let Some(idx) = clue_idx {
            if let Some(c_msg) = self.collect_clue(idx) {
                msg = c_msg;
            }
        }
        Some((xp, msg))
    }

    pub fn collected_clue_count(&self) -> usize {
        self.clues.iter().filter(|c| c.collected).count()
    }

    fn check_milestone_unlocks(&mut self) -> Option<String> {
        let n = self.collected_clue_count();
        if n >= 3 && !self.milestone3_fired {
            self.milestone3_fired = true;
            return Some("3 CLUES: Warlord Malakor Identified! NE Cone Added to Map [M]".into());
        }
        if n >= 6 && !self.milestone6_fired {
            self.milestone6_fired = true;
            if let Some(dq) = self.find_quest_by_id_mut(5) {
                if dq.status == QuestStatus::Locked {
                    dq.status = QuestStatus::Available;
                }
            }
            return Some("6 CLUES: Stronghold Pinpointed! Dragon-Keeper Quest Unlocked".into());
        }
        if n >= 9 && !self.milestone9_fired {
            self.milestone9_fired = true;
            if let Some(mq) = self.find_quest_by_id_mut(6) {
                if mq.status == QuestStatus::Locked {
                    mq.status = QuestStatus::Active;
                }
            }
            return Some("9 CLUES: VENGEANCE SIGIL FORGED — Stronghold Seal Shattered!".into());
        }
        None
    }

    pub fn collect_clue(&mut self, clue_idx: usize) -> Option<String> {
        let clue_name = {
            let c = self.clues.get_mut(clue_idx)?;
            if c.collected {
                return None;
            }
            c.collected = true;
            c.name.clone()
        };
        if let Some(m) = self.check_milestone_unlocks() {
            return Some(m);
        }
        Some(format!(
            "CLUE RELIC ({}/9): {}",
            self.collected_clue_count(),
            clue_name
        ))
    }

    pub fn collect_next_uncollected_clue(&mut self) -> Option<String> {
        let idx = self.clues.iter().position(|c| !c.collected)?;
        self.collect_clue(idx)
    }

    pub fn on_enemy_defeated(&mut self, tier: AshfangTier) -> Option<String> {
        let mut toast = None;
        for q in &mut self.quests {
            if q.status != QuestStatus::Active {
                continue;
            }
            let matched = matches!(
                (q.objective, tier),
                (
                    QuestObjectiveKind::DefeatShieldBrute,
                    AshfangTier::IronhideShieldBrute
                ) | (
                    QuestObjectiveKind::DefeatCultistCourier,
                    AshfangTier::HexPyreCultist
                ) | (
                    QuestObjectiveKind::DefeatDreadBoarCaptain,
                    AshfangTier::DreadBoarOutrider
                ) | (
                    QuestObjectiveKind::SlayWarlordMalakor,
                    AshfangTier::WarlordMalakor
                )
            );
            if matched {
                q.current_count = (q.current_count + 1).min(q.required_count);
                if q.current_count >= q.required_count {
                    q.status = QuestStatus::ReadyToTurnIn;
                    toast = Some(format!(
                        "QUEST READY: {} — Return to {}",
                        q.title,
                        q.giver_archetype.name()
                    ));
                }
            }
        }
        if tier == AshfangTier::WarlordMalakor {
            self.epilogue_triggered = true;
            self.epilogue_dismissed = false;
            if let Some(mq) = self.find_quest_by_id_mut(6) {
                mq.status = QuestStatus::Completed;
            }
            toast = Some("WARLORD MALAKOR VANQUISHED — OAKHAVEN AVENGED!".into());
        }
        toast
    }

    pub fn on_camp_cleared(&mut self, zone: CampZone) -> Option<String> {
        self.gold += match zone {
            CampZone::PerimeterWarCamp => 75,
            CampZone::MidPalisade => 45,
            _ => 25,
        };
        let mut toast = self.collect_next_uncollected_clue();
        for q in &mut self.quests {
            if q.status != QuestStatus::Active {
                continue;
            }
            let matched = matches!(
                (q.objective, zone),
                (QuestObjectiveKind::ClearOuterCamp, CampZone::OuterScout)
                    | (QuestObjectiveKind::ClearMidPalisade, CampZone::MidPalisade)
                    | (
                        QuestObjectiveKind::BreakDrakesChains,
                        CampZone::PerimeterWarCamp
                    )
            );
            if matched {
                q.current_count = (q.current_count + 1).min(q.required_count);
                if q.current_count >= q.required_count {
                    q.status = QuestStatus::ReadyToTurnIn;
                    if toast.is_none() {
                        toast = Some(format!("QUEST READY: {}!", q.title));
                    }
                }
            }
        }
        toast
    }

    pub fn sync_npc_beacons(&self, npcs: &mut NpcManager) {
        for n in npcs.npcs_mut() {
            n.beacon = QuestBeacon::None;
            let Some(q) = self.find_quest_for_npc(n) else {
                continue;
            };
            n.beacon = match q.status {
                QuestStatus::ReadyToTurnIn => QuestBeacon::TurnIn,
                QuestStatus::Available => {
                    if q.is_story_quest {
                        QuestBeacon::GoldStory
                    } else {
                        QuestBeacon::SilverSide
                    }
                }
                _ => QuestBeacon::None,
            };
        }
    }

    pub fn weapon_forge_tier(&self, id: WeaponId) -> i32 {
        self.weapon_forge_tier[id as usize]
    }

    pub fn weapon_forge_damage_mult(&self, id: WeaponId) -> f32 {
        1.0 + (self.weapon_forge_tier(id) - 1) as f32 * 0.18
    }

    pub fn weapon_forge_posture_mult(&self, id: WeaponId) -> f32 {
        1.0 + (self.weapon_forge_tier(id) - 1) as f32 * 0.15
    }

    pub fn forge_upgrade_cost_gold(&self, id: WeaponId) -> i32 {
        50 * self.weapon_forge_tier(id)
    }

    pub fn forge_upgrade_weapon(&mut self, id: WeaponId) -> Result<String, String> {
        let idx = id as usize;
        if self.weapon_forge_tier[idx] >= 3 {
            return Err("Weapon already forged to Masterwork Tier III!".into());
        }
        let cost = 50 * self.weapon_forge_tier[idx];
        if self.gold < cost {
            return Err(format!("Need {} Gold to forge.", cost));
        }
        if self.weapon_blueprints < 1 {
            return Err("Need 1 Weapon Blueprint (earn from quests/bosses).".into());
        }
        self.gold -= cost;
        self.weapon_blueprints -= 1;
        self.weapon_forge_tier[idx] += 1;
        let new_tier = self.weapon_forge_tier[idx];
        Ok(format!(
            "{} forged to Tier {}!",
            get_weapon_def(id).short_name,
            new_tier
        ))
    }

    pub fn potion_upgrade_cost_gold(&self) -> i32 {
        45 + self.potion_upgrade_level * 35
    }

    pub fn upgrade_healing_potion(&mut self) -> Result<String, String> {
        if self.potion_upgrade_level >= 3 {
            self.refill_potions();
            return Err("Potion flask maxed — refilled to full!".into());
        }
        let cost = self.potion_upgrade_cost_gold();
        if self.gold < cost {
            return Err(format!("Need {} Gold to upgrade flask.", cost));
        }
        self.gold -= cost;
        self.potion_upgrade_level += 1;
        self.max_potion_charges += 1;
        self.potion_heal_amount += 20.0;
        self.potion_charges = self.max_potion_charges;
        Ok(format!(
            "Healing Flask upgraded ({} charges, {} HP)!",
            self.max_potion_charges, self.potion_heal_amount as i32
        ))
    }

    pub fn reveal_regional_camps(&mut self) -> Result<String, String> {
        if self.regional_camps_revealed {
            return Err("All Ashfang camps are already marked on your Map [M].".into());
        }
        self.regional_camps_revealed = true;
        Ok("All Ashfang encampments revealed on Map [M]!".into())
    }

    pub fn drink_healing_potion(&mut self, hero_hp: &mut f32, hero_max_hp: f32) -> bool {
        if self.potion_charges <= 0 || *hero_hp >= hero_max_hp - 0.5 {
            return false;
        }
        self.potion_charges -= 1;
        *hero_hp = (*hero_hp + self.potion_heal_amount).min(hero_max_hp);
        true
    }

    pub fn refill_potions(&mut self) {
        self.potion_charges = self.max_potion_charges;
    }

    pub fn next_procedural_quest_id(&self) -> i32 {
        self.quests.iter().map(|q| q.id).fold(6, i32::max) + 1
    }

    pub fn add_procedural_quest(&mut self, mut q: QuestState) -> i32 {
        if q.id < 0 {
            q.id = self.next_procedural_quest_id();
        }
        q.is_procedural = true;
        let id = q.id;
        self.quests.push(q);
        id
    }

    pub fn clue_mask(&self) -> u16 {
        let mut mask = 0u16;
        for (i, c) in self.clues.iter().enumerate().take(16) {
            if c.collected {
                mask |= 1u16 << i;
            }
        }
        mask
    }

    pub fn restore_from_save(&mut self, data: StorySaveData) {
        self.gold = data.gold;
        self.weapon_blueprints = data.blueprints;
        self.potion_upgrade_level = data.potion_upgrade_level.clamp(0, 3);
        self.max_potion_charges = 3 + self.potion_upgrade_level;
        self.potion_heal_amount = 55.0 + self.potion_upgrade_level as f32 * 20.0;
        self.potion_charges = data.potion_charges.clamp(0, self.max_potion_charges);
        self.weapon_forge_tier = data.forge_tiers;
        self.regional_camps_revealed = data.regional_camps_revealed;
        self.epilogue_triggered = data.epilogue_triggered;
        for (i, c) in self.clues.iter_mut().enumerate().take(16) {
            c.collected = (data.clue_mask & (1u16 << i)) != 0;
        }
        let count = self.collected_clue_count();
        self.milestone3_fired = count >= 3;
        self.milestone6_fired = count >= 6;
        self.milestone9_fired = count >= 9;
        if !data.quests.is_empty() {
            self.quests = data.quests;
        }
    }

    pub fn has_triangulation_cone(&self) -> bool {
        self.collected_clue_count() >= 3
    }

    pub fn is_stronghold_pinpointed(&self) -> bool {
        self.collected_clue_count() >= 6
    }

    pub fn is_stronghold_seal_broken(&self) -> bool {
        self.collected_clue_count() >= 9
    }

    pub fn quests(&self) -> &[QuestState] {
        &self.quests
    }

    pub fn clues(&self) -> &[ClueRelic] {
        &self.clues
    }

    pub fn gold(&self) -> i32 {
        self.gold
    }

    pub fn add_gold(&mut self, amount: i32) {
        self.gold += amount;
    }

    pub fn weapon_blueprints(&self) -> i32 {
        self.weapon_blueprints
    }

    pub fn add_blueprints(&mut self, count: i32) {
        self.weapon_blueprints += count;
    }

    pub fn potion_charges(&self) -> i32 {
        self.potion_charges
    }

    pub fn max_potion_charges(&self) -> i32 {
        self.max_potion_charges
    }

    pub fn potion_heal_amount(&self) -> f32 {
        self.potion_heal_amount
    }

    pub fn potion_upgrade_level(&self) -> i32 {
        self.potion_upgrade_level
    }

    pub fn regional_camps_revealed(&self) -> bool {
        self.regional_camps_revealed
    }

    pub fn drake_quest_staged(&self) -> bool {
        self.drake_quest_staged
    }

    pub fn epilogue_triggered(&self) -> bool {
        self.epilogue_triggered
    }

    pub fn epilogue_dismissed(&self) -> bool {
        self.epilogue_dismissed
    }

    pub fn dismiss_epilogue(&mut self) {
        self.epilogue_dismissed = true;
    }

    pub fn forge_tiers(&self) -> &[i32; WEAPON_COUNT] {
        &self.weapon_forge_tier
    }
}
