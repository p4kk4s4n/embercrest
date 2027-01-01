use std::f32::consts::{FRAC_1_SQRT_2, FRAC_PI_2, FRAC_PI_4, PI, TAU};

use embercrest_core::config::{
    OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z,
};
use embercrest_core::math::{dist_2d, ColorRgba, Rng};
use embercrest_core::types::{AshfangTier, ColliderAabb};
use glam::{Vec2, Vec3};
use serde::{Deserialize, Serialize};

use crate::settlements::{BuildingInstance, BuildingKind, SettlementBuilder};
use crate::world_gen::WorldGen;

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum CampZone {
    #[default]
    OuterScout = 0,
    MidPalisade = 1,
    PerimeterWarCamp = 2,
    AshfangStronghold = 3,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct EnemySpawnDef {
    pub tier: AshfangTier,
    pub pos: Vec3,
    pub yaw: f32,
    pub camp_id: i32,
}

#[derive(Clone, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct EnemyCamp {
    pub id: i32,
    pub name: String,
    pub zone: CampZone,
    pub center: Vec3,
    pub radius: f32,
    pub dist_to_stronghold: f32,
    pub cleared: bool,
    pub loot_claimed: bool,
    pub chest_pos: Vec3,
    pub props: Vec<BuildingInstance>,
    pub colliders: Vec<ColliderAabb>,
    pub spawns: Vec<EnemySpawnDef>,
}

const WHITE: ColorRgba = ColorRgba::new(255, 255, 255, 255);

fn add_prop(c: &mut EnemyCamp, world: &WorldGen, kind: BuildingKind, x: f32, z: f32, yaw: f32) {
    let y = world.sample_height(x, z);
    c.props.push(BuildingInstance {
        pos: Vec3::new(x, y, z),
        yaw,
        scale: 1.0,
        kind,
        tint: WHITE,
    });
}

fn add_prop_solid(
    c: &mut EnemyCamp,
    world: &WorldGen,
    kind: BuildingKind,
    x: f32,
    z: f32,
    yaw: f32,
    col: (f32, f32, f32),
) {
    let (scale, half_col, col_h) = col;
    let y = world.sample_height(x, z);
    c.props.push(BuildingInstance {
        pos: Vec3::new(x, y, z),
        yaw,
        scale,
        kind,
        tint: WHITE,
    });
    if half_col > 0.05 {
        let r = half_col * scale;
        c.colliders.push(ColliderAabb::new(
            Vec3::new(x - r, y, z - r),
            Vec3::new(x + r, y + col_h * scale, z + r),
        ));
    }
}

fn add_prop_abs(
    c: &mut EnemyCamp,
    kind: BuildingKind,
    pos: Vec3,
    yaw: f32,
    scale: f32,
    col: Option<(f32, f32)>,
) {
    c.props.push(BuildingInstance {
        pos,
        yaw,
        scale,
        kind,
        tint: WHITE,
    });
    if let Some((half_col, col_h)) = col {
        let r = half_col * scale;
        c.colliders.push(ColliderAabb::new(
            Vec3::new(pos.x - r, pos.y, pos.z - r),
            Vec3::new(pos.x + r, pos.y + col_h * scale, pos.z + r),
        ));
    }
}

#[derive(Clone, Debug, Default)]
pub struct CampBuilder {
    camps: Vec<EnemyCamp>,
    stronghold_camp_id: Option<i32>,
    stronghold_gate_open: bool,
    stronghold_gate_pos: Vec3,
    stronghold_arena_pos: Vec3,
    stronghold_forge_pos: Vec3,
    stronghold_ritual_pos: Vec3,
}

impl CampBuilder {
    pub fn new() -> Self {
        Self::default()
    }

    fn populate_outer_camp(c: &mut EnemyCamp, world: &WorldGen, rng: &mut Rng) {
        c.zone = CampZone::OuterScout;
        c.radius = 18.0;
        let cx = c.center.x;
        let cz = c.center.z;

        add_prop(c, world, BuildingKind::Campfire, cx, cz, 0.0);
        add_prop_solid(
            c,
            world,
            BuildingKind::WarTent,
            cx - 6.5,
            cz - 4.0,
            0.6,
            (0.9, 2.5, 3.8),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::SpikedBarricade,
            cx + 6.5,
            cz + 5.0,
            -0.7,
            (0.9, 0.0, 0.0),
        );
        c.chest_pos = Vec3::new(cx - 3.5, world.sample_height(cx - 3.5, cz - 2.0), cz - 2.0);
        add_prop_solid(
            c,
            world,
            BuildingKind::LootChest,
            c.chest_pos.x,
            c.chest_pos.z,
            0.4,
            (0.85, 0.0, 0.0),
        );

        let count = rng.range_int(2, 3);
        for i in 0..count {
            let ang = i as f32 * (TAU / count as f32);
            let sx = cx + ang.cos() * 7.5;
            let sz = cz + ang.sin() * 7.5;
            let tier = if i == count - 1 && rng.chance(0.45) {
                AshfangTier::CinderbowMarksman
            } else {
                AshfangTier::RaiderScout
            };
            c.spawns.push(EnemySpawnDef {
                tier,
                pos: Vec3::new(sx, world.sample_height(sx, sz), sz),
                yaw: -ang,
                camp_id: c.id,
            });
        }
    }

    fn populate_mid_camp(c: &mut EnemyCamp, world: &WorldGen, rng: &mut Rng) {
        c.zone = CampZone::MidPalisade;
        c.radius = 28.0;
        let cx = c.center.x;
        let cz = c.center.z;

        add_prop_solid(
            c,
            world,
            BuildingKind::Campfire,
            cx,
            cz,
            0.0,
            (1.1, 0.0, 0.0),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::WarTent,
            cx - 8.5,
            cz - 7.5,
            0.5,
            (1.0, 2.8, 4.0),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::WarTent,
            cx + 8.5,
            cz - 6.5,
            -0.5,
            (1.0, 2.8, 4.0),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::Watchtower,
            cx + 15.0,
            cz - 14.0,
            0.0,
            (0.95, 2.2, 11.0),
        );
        add_prop(c, world, BuildingKind::Brazier, cx - 4.0, cz + 12.0, 0.0);
        add_prop(c, world, BuildingKind::Brazier, cx + 4.0, cz + 12.0, 0.0);
        c.chest_pos = Vec3::new(cx, world.sample_height(cx, cz - 11.0), cz - 11.0);
        add_prop(
            c,
            world,
            BuildingKind::LootChest,
            c.chest_pos.x,
            c.chest_pos.z,
            0.0,
        );

        for i in 0..8 {
            if i == 2 {
                continue;
            }
            let ang = i as f32 * (TAU / 8.0);
            add_prop_solid(
                c,
                world,
                BuildingKind::PalisadeWall,
                cx + ang.cos() * 20.5,
                cz + ang.sin() * 20.5,
                -ang + FRAC_PI_2,
                (1.0, 1.5, 4.2),
            );
        }

        let count = rng.range_int(5, 7);
        for i in 0..count {
            let ang = i as f32 * (TAU / count as f32);
            let tier = if i == 0 {
                AshfangTier::IronhideShieldBrute
            } else if i == 1 || i == 2 {
                AshfangTier::CinderbowMarksman
            } else if i == 3 && rng.chance(0.5) {
                AshfangTier::HexPyreCultist
            } else {
                AshfangTier::RaiderScout
            };
            let sx = cx + ang.cos() * 11.5;
            let sz = cz + ang.sin() * 11.5;
            c.spawns.push(EnemySpawnDef {
                tier,
                pos: Vec3::new(sx, world.sample_height(sx, sz), sz),
                yaw: -ang,
                camp_id: c.id,
            });
        }
    }

    fn populate_perimeter_camp(c: &mut EnemyCamp, world: &WorldGen, rng: &mut Rng) {
        c.zone = CampZone::PerimeterWarCamp;
        c.radius = 36.0;
        let cx = c.center.x;
        let cz = c.center.z;

        add_prop_solid(
            c,
            world,
            BuildingKind::Campfire,
            cx,
            cz,
            0.0,
            (1.25, 0.0, 0.0),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::Watchtower,
            cx - 19.0,
            cz - 17.0,
            0.5,
            (1.05, 2.4, 11.0),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::Watchtower,
            cx + 19.0,
            cz - 17.0,
            -0.5,
            (1.05, 2.4, 11.0),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::WarTent,
            cx - 12.0,
            cz + 6.0,
            1.1,
            (1.1, 3.0, 4.2),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::WarTent,
            cx + 12.0,
            cz + 6.0,
            -1.1,
            (1.1, 3.0, 4.2),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::Banner,
            cx - 6.0,
            cz + 18.0,
            0.0,
            (1.15, 0.0, 0.0),
        );
        add_prop_solid(
            c,
            world,
            BuildingKind::Banner,
            cx + 6.0,
            cz + 18.0,
            0.0,
            (1.15, 0.0, 0.0),
        );
        c.chest_pos = Vec3::new(cx, world.sample_height(cx, cz - 15.0), cz - 15.0);
        add_prop_solid(
            c,
            world,
            BuildingKind::LootChest,
            c.chest_pos.x,
            c.chest_pos.z,
            0.0,
            (1.15, 0.0, 0.0),
        );

        for i in 0..10 {
            if i == 2 || i == 3 {
                continue;
            }
            let ang = i as f32 * (TAU / 10.0);
            let kind = if i % 2 == 0 {
                BuildingKind::PalisadeWall
            } else {
                BuildingKind::SpikedBarricade
            };
            add_prop_solid(
                c,
                world,
                kind,
                cx + ang.cos() * 26.0,
                cz + ang.sin() * 26.0,
                -ang + FRAC_PI_2,
                (1.1, 1.8, 4.2),
            );
        }

        let count = rng.range_int(9, 12);
        for i in 0..count {
            let ang = i as f32 * (TAU / count as f32);
            let tier = if i == 0 {
                AshfangTier::DreadBoarOutrider
            } else if i == 1 {
                AshfangTier::HexPyreCultist
            } else if i == 2 || i == 3 {
                AshfangTier::IronhideShieldBrute
            } else if i <= 6 {
                AshfangTier::CinderbowMarksman
            } else {
                AshfangTier::RaiderScout
            };
            let sx = cx + ang.cos() * 14.5;
            let sz = cz + ang.sin() * 14.5;
            c.spawns.push(EnemySpawnDef {
                tier,
                pos: Vec3::new(sx, world.sample_height(sx, sz), sz),
                yaw: -ang,
                camp_id: c.id,
            });
        }
    }

    fn build_full_ashfang_stronghold(&mut self, c: &mut EnemyCamp) {
        c.zone = CampZone::AshfangStronghold;
        c.name = "Ashfang Stronghold".to_string();
        c.center = Vec3::new(STRONGHOLD_WORLD_X, 18.0, STRONGHOLD_WORLD_Z);
        c.radius = 155.0;
        c.dist_to_stronghold = 0.0;

        let yaw_base = -FRAC_PI_4;
        let base_y = 18.0;
        let fwd = Vec3::new(FRAC_1_SQRT_2, 0.0, -FRAC_1_SQRT_2);
        let right = Vec3::new(FRAC_1_SQRT_2, 0.0, FRAC_1_SQRT_2);
        let center = c.center;
        let to_world = |lr: f32, lf: f32| -> Vec2 {
            Vec2::new(
                center.x + right.x * lr + fwd.x * lf,
                center.z + right.z * lr + fwd.z * lf,
            )
        };
        let to_world3 = |lr: f32, lf: f32, y: f32| -> Vec3 {
            let p = to_world(lr, lf);
            Vec3::new(p.x, y, p.y)
        };

        // Zone A: Outer Approach & Rune-Sealed Obsidian Gate.
        let gate_w = to_world3(0.0, -92.0, base_y);
        self.stronghold_gate_pos = gate_w;
        add_prop_abs(c, BuildingKind::SealedRuneGate, gate_w, yaw_base, 1.1, None);
        for s in [-17.0, 17.0] {
            add_prop_abs(
                c,
                BuildingKind::ObsidianTower,
                to_world3(s, -92.0, base_y),
                yaw_base,
                1.0,
                Some((4.5, 16.0)),
            );
        }
        for s in [-11.0, 11.0] {
            add_prop_abs(
                c,
                BuildingKind::Banner,
                to_world3(s, -96.0, base_y + 3.0),
                yaw_base,
                1.25,
                None,
            );
            add_prop_abs(
                c,
                BuildingKind::Brazier,
                to_world3(s * 0.6, -104.0, base_y),
                yaw_base,
                1.15,
                None,
            );
        }
        for s in [-33.0, -49.0, 33.0, 49.0] {
            add_prop_abs(
                c,
                BuildingKind::ObsidianWall,
                to_world3(s, -92.0, base_y),
                yaw_base,
                1.0,
                Some((3.0, 10.5)),
            );
        }
        add_prop_abs(
            c,
            BuildingKind::WarTent,
            to_world3(-38.0, -108.0, base_y),
            yaw_base + 0.4,
            1.35,
            Some((3.4, 4.8)),
        );
        add_prop_abs(
            c,
            BuildingKind::WarTent,
            to_world3(36.0, -110.0, base_y),
            yaw_base - 0.5,
            1.35,
            Some((3.4, 4.8)),
        );
        for s in [-22.0, 22.0] {
            add_prop_abs(
                c,
                BuildingKind::SpikedBarricade,
                to_world3(s, -114.0, base_y),
                yaw_base,
                1.2,
                None,
            );
        }

        // Zone B: Outer War-Yard.
        for s in [-28.0, 28.0] {
            add_prop_abs(
                c,
                BuildingKind::Watchtower,
                to_world3(s, -62.0, base_y),
                yaw_base,
                1.05,
                Some((2.5, 11.0)),
            );
        }
        for s in [-8.0, -3.5, 1.0] {
            add_prop_abs(
                c,
                BuildingKind::TrainingDummy,
                to_world3(s + 14.0, -72.0, base_y),
                yaw_base,
                1.15,
                None,
            );
        }
        add_prop_abs(
            c,
            BuildingKind::WarTent,
            to_world3(-22.0, -48.0, base_y),
            yaw_base + 0.8,
            1.15,
            None,
        );
        add_prop_abs(
            c,
            BuildingKind::WarTent,
            to_world3(22.0, -74.0, base_y),
            yaw_base - 0.8,
            1.15,
            None,
        );

        // Zone C: Grand Lava-Chasm Stone Bridge.
        add_prop_abs(
            c,
            BuildingKind::LavaBridge,
            to_world3(0.0, -24.0, base_y + 0.5),
            yaw_base,
            1.0,
            None,
        );
        for lf in [-44.0, -24.0, -4.0] {
            add_prop_abs(
                c,
                BuildingKind::Brazier,
                to_world3(-6.8, lf, base_y + 2.8),
                yaw_base,
                1.0,
                None,
            );
            add_prop_abs(
                c,
                BuildingKind::Brazier,
                to_world3(6.8, lf, base_y + 2.8),
                yaw_base,
                1.0,
                None,
            );
        }
        for s in [-26.0, 26.0] {
            add_prop_abs(
                c,
                BuildingKind::LavaWaterfall,
                to_world3(s, -18.0, base_y + 4.0),
                yaw_base,
                1.0,
                None,
            );
        }

        // Zone D: East Volcanic Crag Wing (War-Forge & Ritual Pit).
        let forge_w = to_world3(48.0, -16.0, base_y + 2.0);
        self.stronghold_forge_pos = forge_w;
        add_prop_abs(
            c,
            BuildingKind::WarForgeFoundry,
            forge_w,
            yaw_base - FRAC_PI_2,
            1.0,
            Some((8.0, 12.0)),
        );
        let ritual_w = to_world3(76.0, -14.0, base_y + 2.8);
        self.stronghold_ritual_pos = Vec3::new(ritual_w.x, base_y + 3.0, ritual_w.z);
        add_prop_abs(
            c,
            BuildingKind::RitualLavaPit,
            ritual_w,
            yaw_base,
            1.0,
            None,
        );
        for i in 0..4 {
            let a = i as f32 * FRAC_PI_2 + 0.4;
            let mp = Vec3::new(
                ritual_w.x + a.cos() * 14.5,
                base_y + 2.8,
                ritual_w.z + a.sin() * 14.5,
            );
            add_prop_abs(
                c,
                BuildingKind::RitualMonolith,
                mp,
                -a,
                0.95,
                Some((1.8, 14.0)),
            );
        }
        add_prop_abs(
            c,
            BuildingKind::StoneStairs,
            to_world3(58.0, -38.0, base_y - 0.5),
            yaw_base,
            0.8,
            None,
        );

        // Zone E: Upper Citadel Middle Courtyard & Grand Staircase.
        for s in [-36.0, -20.0, 20.0, 36.0] {
            add_prop_abs(
                c,
                BuildingKind::ObsidianWall,
                to_world3(s, 8.0, base_y + 4.0),
                yaw_base,
                1.0,
                Some((3.0, 10.0)),
            );
        }
        for s in [-42.0, 42.0] {
            add_prop_abs(
                c,
                BuildingKind::ObsidianTower,
                to_world3(s, 8.0, base_y + 4.0),
                yaw_base,
                1.05,
                Some((4.5, 16.0)),
            );
        }
        add_prop_abs(
            c,
            BuildingKind::StoneStairs,
            to_world3(0.0, 20.0, base_y + 3.0),
            yaw_base,
            1.15,
            None,
        );

        // Zone F: Inner Keep, Horned Volcanic Spire & Circular Throne Arena.
        add_prop_abs(
            c,
            BuildingKind::KeepGatehouse,
            to_world3(0.0, 34.0, base_y + 8.0),
            yaw_base,
            1.1,
            None,
        );
        self.stronghold_arena_pos = to_world3(0.0, 56.0, base_y + 8.5);
        add_prop_abs(
            c,
            BuildingKind::KeepSpire,
            to_world3(0.0, 76.0, base_y + 8.0),
            yaw_base,
            1.15,
            None,
        );
        add_prop_abs(
            c,
            BuildingKind::ThroneChair,
            to_world3(0.0, 64.0, base_y + 8.5),
            yaw_base,
            1.25,
            None,
        );
        for s in [-24.0, 24.0] {
            add_prop_abs(
                c,
                BuildingKind::ObsidianTower,
                to_world3(s, 58.0, base_y + 8.0),
                yaw_base,
                1.2,
                Some((4.5, 16.0)),
            );
        }
        c.chest_pos = to_world3(10.0, 60.0, base_y + 8.5);
        add_prop_abs(
            c,
            BuildingKind::LootChest,
            c.chest_pos,
            yaw_base,
            1.35,
            None,
        );

        // Dramatic volcanic crag peaks framing the Stronghold skyline.
        add_prop_abs(
            c,
            BuildingKind::CragPeak,
            to_world3(-88.0, 44.0, base_y - 12.0),
            0.3,
            1.3,
            None,
        );
        add_prop_abs(
            c,
            BuildingKind::CragPeak,
            to_world3(96.0, 22.0, base_y - 14.0),
            -0.5,
            1.25,
            None,
        );
        add_prop_abs(
            c,
            BuildingKind::CragPeak,
            to_world3(-42.0, 118.0, base_y - 10.0),
            1.1,
            1.45,
            None,
        );

        // Stronghold garrison spawns including Tier 6 Boss Warlord Malakor.
        let garrison = [
            (AshfangTier::IronhideShieldBrute, -7.0, -102.0, base_y),
            (AshfangTier::IronhideShieldBrute, 7.0, -102.0, base_y),
            (AshfangTier::CinderbowMarksman, -14.0, -70.0, base_y),
            (AshfangTier::CinderbowMarksman, 14.0, -70.0, base_y),
            (AshfangTier::DreadBoarOutrider, 0.0, -56.0, base_y),
            (AshfangTier::HexPyreCultist, 52.0, -28.0, base_y + 2.0),
            (AshfangTier::HexPyreCultist, 72.0, -4.0, base_y + 2.8),
            (AshfangTier::DreadBoarOutrider, 0.0, -8.0, base_y + 4.0),
            (AshfangTier::WarlordMalakor, 0.0, 56.0, base_y + 8.5),
        ];
        for (tier, lr, lf, y) in garrison {
            c.spawns.push(EnemySpawnDef {
                tier,
                pos: to_world3(lr, lf, y),
                yaw: yaw_base + PI,
                camp_id: c.id,
            });
        }
    }

    pub fn build_layout(&mut self, world: &mut WorldGen, settlements: &SettlementBuilder) {
        self.camps.clear();
        let mut rng = Rng::new(world.seed() ^ 0x0A54_F4A6_2026);

        let mut accepted: Vec<Vec2> = Vec::new();
        let target_camps = 15;
        let min_camp_spacing = 340.0;
        let mut next_id = 0;

        for _ in 0..900 {
            if accepted.len() >= target_camps {
                break;
            }
            let x = rng.range(-1580.0, 1580.0);
            let z = rng.range(-1580.0, 1580.0);

            if dist_2d(x, z, OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z) < 220.0 {
                continue;
            }
            let dist_s = dist_2d(x, z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
            if dist_s < 310.0 {
                continue;
            }
            if world.sample_river_distance(x, z) < 72.0 {
                continue;
            }
            let (road_w, _) = world.sample_road_weight(x, z);
            if road_w > 0.05 {
                continue;
            }
            let near_village = settlements
                .settlements()
                .iter()
                .any(|s| dist_2d(x, z, s.center.x, s.center.z) < s.radius + 95.0);
            if near_village {
                continue;
            }
            let too_close = accepted
                .iter()
                .any(|a| dist_2d(x, z, a.x, a.y) < min_camp_spacing);
            if too_close {
                continue;
            }

            accepted.push(Vec2::new(x, z));
            let target_h = world.sample_height(x, z);
            let pad_r = if dist_s <= 950.0 {
                34.0
            } else if dist_s <= 1900.0 {
                26.0
            } else {
                19.0
            };
            world.register_plateau(Vec2::new(x, z), pad_r, pad_r + 28.0, target_h);

            let mut c = EnemyCamp {
                id: next_id,
                center: Vec3::new(x, target_h, z),
                dist_to_stronghold: dist_s,
                ..EnemyCamp::default()
            };
            next_id += 1;

            if dist_s > 1900.0 {
                c.name = "Ashfang Scout Camp".to_string();
                Self::populate_outer_camp(&mut c, world, &mut rng);
            } else if dist_s > 950.0 {
                c.name = "Ashfang Palisade Outpost".to_string();
                Self::populate_mid_camp(&mut c, world, &mut rng);
            } else {
                c.name = "Ashfang War-Camp".to_string();
                Self::populate_perimeter_camp(&mut c, world, &mut rng);
            }
            self.camps.push(c);
        }

        let mut sh = EnemyCamp {
            id: next_id,
            ..EnemyCamp::default()
        };
        self.stronghold_camp_id = Some(sh.id);
        self.build_full_ashfang_stronghold(&mut sh);
        self.camps.push(sh);
    }

    pub fn gather_nearby_colliders(
        &self,
        player_pos: Vec3,
        max_dist: f32,
        out_boxes: &mut Vec<ColliderAabb>,
    ) {
        for c in &self.camps {
            if dist_2d(player_pos.x, player_pos.z, c.center.x, c.center.z) > max_dist + c.radius {
                continue;
            }
            out_boxes.extend_from_slice(&c.colliders);
        }
    }

    pub fn camps(&self) -> &[EnemyCamp] {
        &self.camps
    }

    pub fn camps_mut(&mut self) -> &mut [EnemyCamp] {
        &mut self.camps
    }

    pub fn cleared_count(&self) -> usize {
        self.camps.iter().filter(|c| c.cleared).count()
    }

    pub fn stronghold_camp_id(&self) -> Option<i32> {
        self.stronghold_camp_id
    }

    pub fn is_stronghold_gate_open(&self) -> bool {
        self.stronghold_gate_open
    }

    pub fn set_stronghold_gate_open(&mut self, open: bool) {
        self.stronghold_gate_open = open;
    }

    pub fn stronghold_gate_pos(&self) -> Vec3 {
        self.stronghold_gate_pos
    }

    pub fn stronghold_arena_pos(&self) -> Vec3 {
        self.stronghold_arena_pos
    }

    pub fn stronghold_forge_pos(&self) -> Vec3 {
        self.stronghold_forge_pos
    }

    pub fn stronghold_ritual_pos(&self) -> Vec3 {
        self.stronghold_ritual_pos
    }
}
