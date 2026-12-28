use embercrest_core::config::{OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z};
use embercrest_core::math::dist_2d;
use embercrest_core::types::{NpcArchetype, QuestBeacon};
use glam::Vec3;
use serde::{Deserialize, Serialize};

use crate::settlements::{SettlementBuilder, SettlementTier};
use crate::world_gen::WorldGen;

/// Headless quest-giving NPC record placed in Oakhaven Ruins and all 9 settlements.
#[derive(Clone, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct NpcUnit {
    pub id: i32,
    pub archetype: NpcArchetype,
    pub name: String,
    pub title: String,
    pub settlement_id: i32,
    pub pos: Vec3,
    pub yaw: f32,
    pub primary_quest_id: Option<i32>,
    pub beacon: QuestBeacon,
}

struct NpcSpawnSpec {
    archetype: NpcArchetype,
    name: &'static str,
    title: &'static str,
    settlement_id: i32,
    x: f32,
    z: f32,
    yaw: f32,
    primary_quest_id: Option<i32>,
}

#[derive(Clone, Debug)]
pub struct NpcManager {
    npcs: Vec<NpcUnit>,
    next_id: i32,
}

impl Default for NpcManager {
    fn default() -> Self {
        Self::new()
    }
}

impl NpcManager {
    pub fn new() -> Self {
        Self {
            npcs: Vec::new(),
            next_id: 1,
        }
    }

    fn add_npc(&mut self, world: &WorldGen, spec: NpcSpawnSpec) {
        let id = self.next_id;
        self.next_id += 1;
        let y = world.sample_height(spec.x, spec.z);
        self.npcs.push(NpcUnit {
            id,
            archetype: spec.archetype,
            name: spec.name.to_string(),
            title: spec.title.to_string(),
            settlement_id: spec.settlement_id,
            pos: Vec3::new(spec.x, y, spec.z),
            yaw: spec.yaw,
            primary_quest_id: spec.primary_quest_id,
            beacon: QuestBeacon::None,
        });
    }

    pub fn build_layout(&mut self, world: &WorldGen, settlements: &SettlementBuilder) {
        self.npcs.clear();
        self.next_id = 1;

        self.add_npc(
            world,
            NpcSpawnSpec {
                archetype: NpcArchetype::VillageElder,
                name: "Elder Rowan",
                title: "Survivor of Oakhaven",
                settlement_id: -1,
                x: OAKHAVEN_WORLD_X - 4.2,
                z: OAKHAVEN_WORLD_Z + 1.8,
                yaw: 0.9,
                primary_quest_id: Some(0),
            },
        );

        const ELDER_NAMES: [&str; 5] = [
            "Elder Maren",
            "Elder Bram",
            "Elder Lin",
            "Elder Torin",
            "Elder Vesper",
        ];
        const SMITH_NAMES: [&str; 4] = [
            "Borin Ironfist",
            "Tamsin Forgehand",
            "Garrik Anvil",
            "Hilda Emberstrike",
        ];
        const SCOUT_NAMES: [&str; 6] = [
            "Pip Wayfinder",
            "Nora Compass",
            "Finn Trailmark",
            "Sera Farlook",
            "Kip Mapwise",
            "Wren Ridgeline",
        ];
        const HERB_NAMES: [&str; 6] = [
            "Daisy Fern",
            "Clara Mossleaf",
            "Poppy Bloom",
            "Willow Sage",
            "Iris Dewdrop",
            "Hazel Root",
        ];

        let mut e_idx = 0usize;
        let mut s_idx = 0usize;
        let mut sc_idx = 0usize;
        let mut h_idx = 0usize;

        for s in settlements.settlements() {
            let cx = s.center.x;
            let cz = s.center.z;
            match s.tier {
                SettlementTier::SmallHamlet => {
                    let ename = ELDER_NAMES[e_idx % ELDER_NAMES.len()];
                    e_idx += 1;
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::VillageElder,
                            name: ename,
                            title: "Hamlet Elder",
                            settlement_id: s.id,
                            x: cx + 3.2,
                            z: cz + 4.5,
                            yaw: -0.4,
                            primary_quest_id: Some(0),
                        },
                    );
                    if s.id % 2 == 0 {
                        let hname = HERB_NAMES[h_idx % HERB_NAMES.len()];
                        h_idx += 1;
                        self.add_npc(
                            world,
                            NpcSpawnSpec {
                                archetype: NpcArchetype::MeadowHerbalist,
                                name: hname,
                                title: "Apothecary",
                                settlement_id: s.id,
                                x: cx - 5.8,
                                z: cz + 3.6,
                                yaw: 0.7,
                                primary_quest_id: None,
                            },
                        );
                    } else {
                        let scname = SCOUT_NAMES[sc_idx % SCOUT_NAMES.len()];
                        sc_idx += 1;
                        self.add_npc(
                            world,
                            NpcSpawnSpec {
                                archetype: NpcArchetype::WayfinderScout,
                                name: scname,
                                title: "Cartographer",
                                settlement_id: s.id,
                                x: cx - 5.8,
                                z: cz + 3.6,
                                yaw: 0.7,
                                primary_quest_id: Some(3),
                            },
                        );
                    }
                }
                SettlementTier::MediumMarket => {
                    let smname = SMITH_NAMES[s_idx % SMITH_NAMES.len()];
                    s_idx += 1;
                    let scname = SCOUT_NAMES[sc_idx % SCOUT_NAMES.len()];
                    sc_idx += 1;
                    let hname = HERB_NAMES[h_idx % HERB_NAMES.len()];
                    h_idx += 1;
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::StoutBlacksmith,
                            name: smname,
                            title: "Master Blacksmith",
                            settlement_id: s.id,
                            x: cx + 13.0,
                            z: cz - 2.5,
                            yaw: -1.2,
                            primary_quest_id: Some(1),
                        },
                    );
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::WayfinderScout,
                            name: scname,
                            title: "Cartographer",
                            settlement_id: s.id,
                            x: cx - 6.0,
                            z: cz + 11.5,
                            yaw: 0.25,
                            primary_quest_id: Some(3),
                        },
                    );
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::MeadowHerbalist,
                            name: hname,
                            title: "Apothecary",
                            settlement_id: s.id,
                            x: cx + 4.5,
                            z: cz + 11.0,
                            yaw: -0.25,
                            primary_quest_id: Some(2),
                        },
                    );
                }
                SettlementTier::WalledBastion => {
                    let smname = SMITH_NAMES[s_idx % SMITH_NAMES.len()];
                    s_idx += 1;
                    let scname = SCOUT_NAMES[sc_idx % SCOUT_NAMES.len()];
                    sc_idx += 1;
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::TownGuildmaster,
                            name: "Lord Aldric",
                            title: "Town Guildmaster",
                            settlement_id: s.id,
                            x: cx,
                            z: cz - 8.5,
                            yaw: 0.0,
                            primary_quest_id: Some(4),
                        },
                    );
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::StoutBlacksmith,
                            name: smname,
                            title: "Bastion Forgemaster",
                            settlement_id: s.id,
                            x: cx + 18.0,
                            z: cz - 2.0,
                            yaw: -1.4,
                            primary_quest_id: Some(1),
                        },
                    );
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::WayfinderScout,
                            name: scname,
                            title: "Guild Cartographer",
                            settlement_id: s.id,
                            x: cx - 8.0,
                            z: cz + 8.0,
                            yaw: 0.4,
                            primary_quest_id: Some(3),
                        },
                    );
                }
                SettlementTier::SkyCragSanctuary => {
                    let ename = ELDER_NAMES[e_idx % ELDER_NAMES.len()];
                    e_idx += 1;
                    let hname = HERB_NAMES[h_idx % HERB_NAMES.len()];
                    h_idx += 1;
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::SkyCragDragonKeeper,
                            name: "Kaelen Skyward",
                            title: "Dragon-Keeper",
                            settlement_id: s.id,
                            x: cx,
                            z: cz - 4.0,
                            yaw: 0.0,
                            primary_quest_id: Some(5),
                        },
                    );
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::VillageElder,
                            name: ename,
                            title: "Highland Sage",
                            settlement_id: s.id,
                            x: cx - 9.0,
                            z: cz + 11.0,
                            yaw: 0.5,
                            primary_quest_id: Some(6),
                        },
                    );
                    self.add_npc(
                        world,
                        NpcSpawnSpec {
                            archetype: NpcArchetype::MeadowHerbalist,
                            name: hname,
                            title: "Sky Apothecary",
                            settlement_id: s.id,
                            x: cx + 9.0,
                            z: cz + 11.0,
                            yaw: -0.5,
                            primary_quest_id: None,
                        },
                    );
                }
            }
        }
    }

    pub fn find_nearest_interactable(&self, player_pos: Vec3, max_dist: f32) -> Option<&NpcUnit> {
        let mut best: Option<&NpcUnit> = None;
        let mut best_d = max_dist;
        for u in &self.npcs {
            let d = dist_2d(player_pos.x, player_pos.z, u.pos.x, u.pos.z);
            if d < best_d {
                best_d = d;
                best = Some(u);
            }
        }
        best
    }

    pub fn find_by_id(&self, id: i32) -> Option<&NpcUnit> {
        self.npcs.iter().find(|u| u.id == id)
    }

    pub fn npcs(&self) -> &[NpcUnit] {
        &self.npcs
    }

    pub fn npcs_mut(&mut self) -> &mut [NpcUnit] {
        &mut self.npcs
    }
}
