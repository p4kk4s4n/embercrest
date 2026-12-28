use std::collections::{HashMap, VecDeque};

use embercrest_core::config::{STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z};
use embercrest_core::math::{dist_2d, Rng, RAD2DEG};
use embercrest_core::types::{AshfangTier, NpcArchetype};
use embercrest_world::camps::{CampZone, EnemyCamp};
use embercrest_world::settlements::Settlement;
use glam::Vec3;
use serde::{Deserialize, Serialize};

use crate::story::{QuestObjectiveKind, QuestState, QuestStatus};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum HeroBarkTrigger {
    #[default]
    SteepClimb = 0,
    LongTravelHunger = 1,
    AshfangFire = 2,
    TimedParryRiposte = 3,
    LowHpPanic = 4,
    HorseMountRelief = 5,
    DrakeLaunch = 6,
}

impl HeroBarkTrigger {
    pub const ALL: [HeroBarkTrigger; 7] = [
        HeroBarkTrigger::SteepClimb,
        HeroBarkTrigger::LongTravelHunger,
        HeroBarkTrigger::AshfangFire,
        HeroBarkTrigger::TimedParryRiposte,
        HeroBarkTrigger::LowHpPanic,
        HeroBarkTrigger::HorseMountRelief,
        HeroBarkTrigger::DrakeLaunch,
    ];
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum EnemyBarkTrigger {
    #[default]
    Aggro = 0,
    BoarCharge = 1,
    ShieldBash = 2,
    CultistSpell = 3,
    LowHpDesperation = 4,
    MalakorPhase2 = 5,
}

impl EnemyBarkTrigger {
    pub const ALL: [EnemyBarkTrigger; 6] = [
        EnemyBarkTrigger::Aggro,
        EnemyBarkTrigger::BoarCharge,
        EnemyBarkTrigger::ShieldBash,
        EnemyBarkTrigger::CultistSpell,
        EnemyBarkTrigger::LowHpDesperation,
        EnemyBarkTrigger::MalakorPhase2,
    ];
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum VoiceRegisterKind {
    #[default]
    Hero = 0,
    Npc = 1,
    Enemy = 2,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct ActiveBark {
    pub speaker: String,
    pub text: String,
    pub world_pos: Vec3,
    pub reg: VoiceRegisterKind,
    pub age: f32,
    pub duration: f32,
    pub is_hero: bool,
}

fn compass_direction_between(from: Vec3, to: Vec3) -> &'static str {
    let dx = to.x - from.x;
    let dz = to.z - from.z;
    let deg = dx.atan2(-dz) * RAD2DEG;
    if (-22.5..22.5).contains(&deg) {
        "north"
    } else if (22.5..67.5).contains(&deg) {
        "northeast"
    } else if (67.5..112.5).contains(&deg) {
        "east"
    } else if (112.5..157.5).contains(&deg) {
        "southeast"
    } else if !(-157.5..157.5).contains(&deg) {
        "south"
    } else if (-157.5..-112.5).contains(&deg) {
        "southwest"
    } else if (-112.5..-67.5).contains(&deg) {
        "west"
    } else {
        "northwest"
    }
}

/// Weighted `{slot}` grammar engine with ring-buffer anti-repetition memory.
#[derive(Clone, Debug)]
pub struct ProceduralDialogueEngine {
    rng: Rng,
    recent_history: HashMap<String, VecDeque<usize>>,
    active_barks: Vec<ActiveBark>,
    hero_bark_cooldown: f32,
}

impl Default for ProceduralDialogueEngine {
    fn default() -> Self {
        Self::new(0x00D1_A106_E202_6)
    }
}

impl ProceduralDialogueEngine {
    pub fn new(seed: u64) -> Self {
        Self {
            rng: Rng::new(seed),
            recent_history: HashMap::new(),
            active_barks: Vec::new(),
            hero_bark_cooldown: 0.0,
        }
    }

    pub fn seed(&mut self, seed: u64) {
        self.rng.seed(seed);
    }

    fn pick_unique(&mut self, key: &str, pool: &[&str]) -> String {
        if pool.is_empty() {
            return String::new();
        }
        if pool.len() == 1 {
            return pool[0].to_string();
        }
        let max_keep = 16.min(pool.len() - 1);
        let hist = self.recent_history.entry(key.to_string()).or_default();
        let mut chosen = (self.rng.next_u32() as usize) % pool.len();
        for _ in 0..24 {
            let cand = (self.rng.next_u32() as usize) % pool.len();
            if !hist.contains(&cand) {
                chosen = cand;
                break;
            }
        }
        hist.push_back(chosen);
        while hist.len() > max_keep {
            hist.pop_front();
        }
        pool[chosen].to_string()
    }

    fn expand_slots(&mut self, tmpl: &str, weapon: &str, landmark: &str, dir: &str) -> String {
        const TERRAINS: [&str; 6] = ["cliff", "hill", "ridge", "crag", "slope", "mountain"];
        const FOODS: [&str; 6] = [
            "meat pie",
            "hot stew",
            "honey loaf",
            "cheese wheel",
            "roasted turnip",
            "warm broth",
        ];
        const INSULTS: [&str; 6] = [
            "glorified toaster",
            "ash-sniffing bully",
            "oversized kettle",
            "sooty menace",
            "dramatic firewood",
            "burnt crouton",
        ];
        const ADJS: [&str; 6] = [
            "squeaky",
            "heavy",
            "stiff",
            "toasty",
            "exhausting",
            "stubborn",
        ];

        let t = TERRAINS[(self.rng.next_u32() as usize) % TERRAINS.len()];
        let f = FOODS[(self.rng.next_u32() as usize) % FOODS.len()];
        let ins = INSULTS[(self.rng.next_u32() as usize) % INSULTS.len()];
        let adj = ADJS[(self.rng.next_u32() as usize) % ADJS.len()];
        let w = if weapon.is_empty() { "blade" } else { weapon };
        let lm = if landmark.is_empty() {
            "the outer crag"
        } else {
            landmark
        };
        let d = if dir.is_empty() { "northeast" } else { dir };

        tmpl.replace("{terrain}", t)
            .replace("{food}", f)
            .replace("{insult}", ins)
            .replace("{adj}", adj)
            .replace("{weapon}", w)
            .replace("{landmark}", lm)
            .replace("{direction}", d)
    }

    pub fn generate_hero_bark(&mut self, trigger: HeroBarkTrigger, weapon_name: &str) -> String {
        let (open_key, open_pool, tail_key, tail_pool): (&str, &[&str], &str, &[&str]) =
            match trigger {
                HeroBarkTrigger::SteepClimb => (
                    "h_climb_a",
                    &[
                        "Who builds a village up a {adj} {terrain} like this?",
                        "My boots are filing a formal complaint about this {terrain}.",
                        "Note to self: {adj} armor and uphill cardio do not mix.",
                        "If this {terrain} gets any steeper I am rolling back down.",
                        "Why did nobody invent stair-lifts in Embercrest?",
                    ],
                    "h_climb_b",
                    &[
                        " Send help.",
                        " Deep breaths.",
                        " Almost there... maybe.",
                        " Legs made of jelly.",
                        " Totally heroic.",
                    ],
                ),
                HeroBarkTrigger::LongTravelHunger => (
                    "h_food_a",
                    &[
                        "I would trade this {weapon} for a fresh {food} right now.",
                        "Please tell me the next tavern still has {food}.",
                        "Day four of walking: thinking exclusively about {food}.",
                        "My stomach is louder than a {insult} charging downhill.",
                        "Vengeance is great, sure, but have you tried {food}?",
                    ],
                    "h_food_b",
                    &[
                        " Priorities!",
                        " Walking builds appetite.",
                        " No rations left.",
                        " Just one bite.",
                        " Stay focused.",
                    ],
                ),
                HeroBarkTrigger::AshfangFire => (
                    "h_fire_a",
                    &[
                        "Charming smell. Like a {insult} and burnt {food}.",
                        "Oh look, another {insult} waving fire around.",
                        "These villains really committed to the soot aesthetic.",
                        "Someone tell the Ashfang that subtle lighting exists.",
                        "Right! Time to extinguish a {insult} with my {weapon}.",
                    ],
                    "h_fire_b",
                    &[
                        " Stand back!",
                        " Hold my cape.",
                        " Here we go!",
                        " Classic Tuesday.",
                        " Bring it on!",
                    ],
                ),
                HeroBarkTrigger::TimedParryRiposte => (
                    "h_parry_a",
                    &[
                        "Clang! Did you hear that ring? Pure textbook {weapon} work!",
                        "Too slow, {insult}! Say hello to my counter-swing!",
                        "Oh that felt GOOD. Somebody carve that into stone.",
                        "Blocked, parried, embarrassed. Next volunteer please!",
                        "Right on beat! That {weapon} practically sings!",
                        "Ha! You telegraphed that swing from the next {terrain}!",
                        "Zero damage, maximum style! Who taught you to swing?",
                        "Denied! Now hold still while I collect my riposte!",
                    ],
                    "h_parry_b",
                    &["", " Boom!", " Clean!", " Encore!", " Easy!"],
                ),
                HeroBarkTrigger::LowHpPanic => (
                    "h_hp_a",
                    &[
                        "Whoa! Okay, maybe that hit hurt a little!",
                        "Where did I put that Herbalist potion? Quickly!",
                        "Not dying before I taste one last {food}!",
                        "Note to self: dodge the crimson runes next time!",
                        "My armor is making {adj} crunching noises now!",
                    ],
                    "h_hp_b",
                    &[" Help!", " Gulp!", " Ouch!", " Run-roll!", " Focus!"],
                ),
                HeroBarkTrigger::HorseMountRelief => (
                    "h_horse_a",
                    &[
                        "Four hooves beat two sore feet every single day!",
                        "Good steed! No more complaining about every {terrain}.",
                        "Onward, noble Cinderhoof! Next stop: vengeance and {food}!",
                        "Oh, sweet saddle comfort! Walking is officially cancelled.",
                        "Road speed unlocked! Watch the wind in my hair!",
                    ],
                    "h_horse_b",
                    &[
                        " Hyah!",
                        " Let us ride!",
                        " Trot on!",
                        " Marvelous!",
                        " Faster!",
                    ],
                ),
                HeroBarkTrigger::DrakeLaunch => (
                    "h_drake_a",
                    &[
                        "I AM RIDING A DRAGON! Eat dust, every {terrain} below!",
                        "Airborne! Don't tell the Elder how high this is!",
                        "Sky-Drake online! Time to rain embers on the Ashfang!",
                        "Best upgrade ever! Sorry, Cinderhoof, wings win today!",
                        "WHOA! Hold on tight — next exit, the Stronghold!",
                    ],
                    "h_drake_b",
                    &[" Up!", " Soar!", " Dracarys!", " Yahoo!", " Fly!"],
                ),
            };
        let line = format!(
            "{}{}",
            self.pick_unique(open_key, open_pool),
            self.pick_unique(tail_key, tail_pool)
        );
        self.expand_slots(&line, weapon_name, "", "northeast")
    }

    pub fn generate_enemy_bark(&mut self, tier: AshfangTier, trigger: EnemyBarkTrigger) -> String {
        let key = format!("e_{}_{}", tier as u8, trigger as u8);
        const AGGRO: [&str; 6] = [
            "Fresh kindling walks into our camp!",
            "Sound the wolf-horn! No mercy for stragglers!",
            "Your {weapon} will melt in our forge!",
            "You smell like Oakhaven ash, fool!",
            "Stand still so I can earn my rations!",
            "Intruders! Tear their banners down!",
        ];
        const CHARGE: [&str; 4] = [
            "Out of the way, pebble!",
            "Tusks and iron coming through!",
            "Trample them flat!",
            "No shield stops a charging war-boar!",
        ];
        const SHIELD: [&str; 3] = [
            "Clang away, little flea!",
            "Ironhide holds the line!",
            "Break your blade against the wolf crest!",
        ];
        const SPELL: [&str; 3] = [
            "Rise, crimson pyre!",
            "Dance inside the flame rune!",
            "Ember spirits, scorch their boots!",
        ];
        const LOW: [&str; 3] = [
            "Bah! A lucky scratch!",
            "Back off, you pest!",
            "The Warlord will avenge us all!",
        ];
        const BOSS: [&str; 3] = [
            "ENOUGH! Witness the fury of molten obsidian!",
            "Oakhaven fell in flames — now you join it!",
            "I am the ash-crowned tyrant! Kneel before the ember!",
        ];
        const GRUNTS: [&str; 5] = [" Grr!", " Hah!", " Die!", " Burn!", " Crush!"];

        let src: &[&str] = if trigger == EnemyBarkTrigger::BoarCharge {
            &CHARGE
        } else if trigger == EnemyBarkTrigger::ShieldBash {
            &SHIELD
        } else if trigger == EnemyBarkTrigger::CultistSpell {
            &SPELL
        } else if trigger == EnemyBarkTrigger::LowHpDesperation {
            &LOW
        } else if trigger == EnemyBarkTrigger::MalakorPhase2 || tier == AshfangTier::WarlordMalakor
        {
            &BOSS
        } else {
            &AGGRO
        };
        let line = format!(
            "{}{}",
            self.pick_unique(&key, src),
            self.pick_unique("e_grunt", &GRUNTS)
        );
        self.expand_slots(&line, "blade", "Ashfang Keep", "northeast")
    }

    pub fn generate_npc_greeting(&mut self, arch: NpcArchetype, village_name: &str) -> String {
        const ELDER: [&str; 3] = [
            "Peace upon your footsteps here in {landmark}.",
            "Ah, a traveler bearing Oakhaven's courage in {landmark}!",
            "The wind whispers of the wolf crest beyond {landmark}.",
        ];
        const SMITH: [&str; 3] = [
            "Mind the sparks! Finest anvil in {landmark}!",
            "Bring me blueprints and gold, and I'll make that steel sing.",
            "Good hammer weather here in {landmark}.",
        ];
        const SCOUT: [&str; 3] = [
            "Maps fresh off the ink! Need a bearing from {landmark}?",
            "My spyglass saw campfire smoke {direction} of {landmark}.",
            "Roads are safer when you know where the bandits hide.",
        ];
        const HERB: [&str; 3] = [
            "Fresh petals and healing dew from the meadows of {landmark}!",
            "Never march toward volcanic ash with an empty flask.",
            "Care for a stronger brew before heading {direction}?",
        ];
        const GUILD: [&str; 3] = [
            "Gold awaits bold blades in {landmark}!",
            "Contracts are stacked high, hero. Pick your quarry.",
            "Sunspire honors those who keep our roads clear.",
        ];
        const DRAKE: [&str; 3] = [
            "Feel that high wind? The Sky-Drake roost awaits a worthy rider.",
            "Shatter the Ashfang chains, and the skies are yours!",
            "Welcome up to {landmark}, where clouds touch stone.",
        ];

        let pool: &[&str] = match arch {
            NpcArchetype::VillageElder => &ELDER,
            NpcArchetype::StoutBlacksmith => &SMITH,
            NpcArchetype::WayfinderScout => &SCOUT,
            NpcArchetype::MeadowHerbalist => &HERB,
            NpcArchetype::TownGuildmaster => &GUILD,
            NpcArchetype::SkyCragDragonKeeper => &DRAKE,
        };
        let key = format!("npc_{}", arch as u8);
        let raw = self.pick_unique(&key, pool);
        self.expand_slots(&raw, "blade", village_name, "northeast")
    }

    pub fn generate_procedural_village_quest(
        &mut self,
        quest_id: i32,
        arch: NpcArchetype,
        village: &Settlement,
        camps: &[EnemyCamp],
    ) -> QuestState {
        let mut tgt_pos = village.center + Vec3::new(220.0, 0.0, -220.0);
        let mut camp_name = "Ashfang Outpost".to_string();
        let mut best_d = f32::MAX;
        let mut dist_stronghold = dist_2d(
            village.center.x,
            village.center.z,
            STRONGHOLD_WORLD_X,
            STRONGHOLD_WORLD_Z,
        );

        for c in camps {
            if c.zone == CampZone::AshfangStronghold {
                continue;
            }
            let d = dist_2d(village.center.x, village.center.z, c.center.x, c.center.z);
            if d < best_d {
                best_d = d;
                tgt_pos = c.center;
                camp_name = c.name.clone();
                dist_stronghold = c.dist_to_stronghold;
            }
        }

        let dir = compass_direction_between(village.center, tgt_pos);
        const TITLES: [&str; 5] = [
            "Overrun Mill Patrol",
            "Stolen Forge Ore",
            "Road Bandit Ambush",
            "Wildland Herb Gathering",
            "Scout Escort Sweep",
        ];
        let pick = (self.rng.next_u32() as usize) % TITLES.len();
        let threat = (1.0 + (2500.0 - dist_stronghold) / 2500.0).clamp(1.0, 2.0);
        let desc_tmpl = format!(
            "Investigate {{landmark}} to the {{direction}} of {}.",
            village.name
        );
        let desc = self.expand_slots(&desc_tmpl, "blade", &camp_name, dir);
        let greeting = self.generate_npc_greeting(arch, &village.name);
        let hook = self.expand_slots(
            "Raiders hit {landmark} to the {direction}. Clear them out!",
            "blade",
            &camp_name,
            dir,
        );

        let objective = match pick {
            1 => QuestObjectiveKind::DefeatShieldBrute,
            3 => QuestObjectiveKind::ClearMidPalisade,
            _ => QuestObjectiveKind::ClearOuterCamp,
        };

        QuestState {
            id: quest_id,
            title: format!("{} ({})", TITLES[pick], village.name),
            description: desc,
            giver_dialogue: format!("{} {}", greeting, hook),
            turn_in_dialogue: format!(
                "Splendid work! {} owes you a warm meal and honest coin.",
                village.name
            ),
            objective,
            giver_archetype: arch,
            is_story_quest: false,
            required_count: if pick == 1 { 2 } else { 1 },
            current_count: 0,
            reward_xp: (110.0 * threat) as i32,
            reward_gold: (55.0 * threat) as i32,
            reward_clue_index: None,
            reward_blueprint: pick == 1 || threat > 1.45,
            is_procedural: true,
            village_id: Some(village.id),
            target_pos: tgt_pos,
            status: QuestStatus::Available,
        }
    }

    pub fn push_world_bark(&mut self, bark: ActiveBark) {
        let is_hero = bark.is_hero;
        self.active_barks.push(bark);
        if self.active_barks.len() > 6 {
            self.active_barks.remove(0);
        }
        if is_hero {
            self.hero_bark_cooldown = 9.0;
        }
    }

    pub fn update(&mut self, dt: f32) {
        self.hero_bark_cooldown = (self.hero_bark_cooldown - dt).max(0.0);
        self.active_barks.retain_mut(|b| {
            b.age += dt;
            b.age < b.duration
        });
    }

    pub fn active_barks(&self) -> &[ActiveBark] {
        &self.active_barks
    }

    pub fn latest_subtitle(&self) -> Option<&ActiveBark> {
        self.active_barks.last()
    }

    pub fn hero_bark_cooldown(&self) -> f32 {
        self.hero_bark_cooldown
    }

    pub fn set_hero_bark_cooldown(&mut self, secs: f32) {
        self.hero_bark_cooldown = secs;
    }
}
