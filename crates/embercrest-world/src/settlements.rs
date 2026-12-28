use std::f32::consts::{FRAC_PI_2, PI, TAU};

use embercrest_core::config::{
    OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z,
};
use embercrest_core::math::{dist_2d, ColorRgba, Rng};
use embercrest_core::types::ColliderAabb;
use glam::{Vec2, Vec3};
use serde::{Deserialize, Serialize};

use crate::world_gen::WorldGen;

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum SettlementTier {
    #[default]
    SmallHamlet = 0,
    MediumMarket = 1,
    WalledBastion = 2,
    SkyCragSanctuary = 3,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum BuildingKind {
    #[default]
    Cottage = 0,
    Longhouse,
    BlacksmithForge,
    Watchtower,
    Stables,
    MarketStall,
    Well,
    StoneWallSeg,
    Gatehouse,
    GuildHall,
    DragonRoost,
    Campfire,
    PaddockFence,
    Banner,
    WarTent,
    PalisadeWall,
    SpikedBarricade,
    TrainingDummy,
    Brazier,
    LootChest,
    ObsidianWall,
    ObsidianTower,
    SealedRuneGate,
    LavaBridge,
    WarForgeFoundry,
    RitualMonolith,
    RitualLavaPit,
    KeepGatehouse,
    KeepSpire,
    ThroneChair,
    CragPeak,
    LavaWaterfall,
    StoneStairs,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct BuildingInstance {
    pub pos: Vec3,
    pub yaw: f32,
    pub scale: f32,
    pub kind: BuildingKind,
    pub tint: ColorRgba,
}

#[derive(Clone, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct Settlement {
    pub id: i32,
    pub name: String,
    pub tier: SettlementTier,
    pub center: Vec3,
    pub radius: f32,
    pub discovered: bool,
    pub buildings: Vec<BuildingInstance>,
    pub colliders: Vec<ColliderAabb>,
}

const WHITE: ColorRgba = ColorRgba::new(255, 255, 255, 255);

struct Placement {
    kind: BuildingKind,
    x: f32,
    z: f32,
    yaw: f32,
    scale: f32,
    tint: ColorRgba,
    half_col: f32,
    col_h: f32,
}

impl Placement {
    const fn simple(kind: BuildingKind, x: f32, z: f32, yaw: f32, scale: f32) -> Self {
        Self {
            kind,
            x,
            z,
            yaw,
            scale,
            tint: WHITE,
            half_col: 0.0,
            col_h: 4.5,
        }
    }

    const fn solid(
        kind: BuildingKind,
        x: f32,
        z: f32,
        yaw: f32,
        scale: f32,
        half_col: f32,
        col_h: f32,
    ) -> Self {
        Self {
            kind,
            x,
            z,
            yaw,
            scale,
            tint: WHITE,
            half_col,
            col_h,
        }
    }

    const fn with_tint(mut self, tint: ColorRgba) -> Self {
        self.tint = tint;
        self
    }
}

fn add_building(s: &mut Settlement, world: &WorldGen, p: Placement) {
    let y = world.sample_height(p.x, p.z);
    s.buildings.push(BuildingInstance {
        pos: Vec3::new(p.x, y, p.z),
        yaw: p.yaw,
        scale: p.scale,
        kind: p.kind,
        tint: p.tint,
    });
    if p.half_col > 0.05 {
        let r = p.half_col * p.scale;
        s.colliders.push(ColliderAabb::new(
            Vec3::new(p.x - r, y, p.z - r),
            Vec3::new(p.x + r, y + p.col_h * p.scale, p.z + r),
        ));
    }
}

#[derive(Clone, Debug)]
pub struct SettlementBuilder {
    settlements: Vec<Settlement>,
    dragon_roost_pos: Vec3,
}

impl Default for SettlementBuilder {
    fn default() -> Self {
        Self::new()
    }
}

impl SettlementBuilder {
    pub fn new() -> Self {
        Self {
            settlements: Vec::new(),
            dragon_roost_pos: Vec3::new(-720.0, 28.0, -680.0),
        }
    }

    fn populate_hamlet(s: &mut Settlement, world: &WorldGen, rng: &mut Rng) {
        let roof_a = ColorRgba::new(196, 152, 86, 255);
        let roof_b = ColorRgba::new(156, 112, 74, 255);
        let cx = s.center.x;
        let cz = s.center.z;

        add_building(
            s,
            world,
            Placement::simple(BuildingKind::Campfire, cx, cz, 0.0, 1.0),
        );
        add_building(
            s,
            world,
            Placement::solid(BuildingKind::Well, cx + 6.5, cz - 4.0, 0.0, 1.0, 1.3, 2.8),
        );
        for i in 0..4 {
            let ang = i as f32 * (TAU / 4.0) + rng.range(-0.22, 0.22);
            let dist = rng.range(15.0, 21.0);
            let bx = cx + ang.cos() * dist;
            let bz = cz + ang.sin() * dist;
            let tint = if i % 2 == 0 { roof_a } else { roof_b };
            let scale = rng.range(0.95, 1.15);
            add_building(
                s,
                world,
                Placement::solid(
                    BuildingKind::Cottage,
                    bx,
                    bz,
                    -ang - FRAC_PI_2,
                    scale,
                    3.2,
                    5.2,
                )
                .with_tint(tint),
            );
        }
        add_building(
            s,
            world,
            Placement::simple(BuildingKind::PaddockFence, cx - 16.0, cz + 12.0, 0.4, 1.0),
        );
        add_building(
            s,
            world,
            Placement::simple(BuildingKind::PaddockFence, cx - 9.0, cz + 15.0, 0.4, 1.0),
        );
    }

    fn populate_market(s: &mut Settlement, world: &WorldGen, rng: &mut Rng) {
        let cx = s.center.x;
        let cz = s.center.z;
        let items = [
            Placement::solid(BuildingKind::Well, cx, cz, 0.0, 1.05, 1.4, 3.0),
            Placement::solid(
                BuildingKind::BlacksmithForge,
                cx + 17.0,
                cz - 8.0,
                -1.2,
                1.05,
                3.6,
                5.2,
            ),
            Placement::solid(
                BuildingKind::Stables,
                cx - 19.0,
                cz + 6.0,
                1.1,
                1.0,
                4.0,
                4.2,
            ),
            Placement::solid(
                BuildingKind::Watchtower,
                cx + 22.0,
                cz + 18.0,
                -0.8,
                1.0,
                2.4,
                11.0,
            ),
            Placement::solid(BuildingKind::Longhouse, cx, cz - 22.0, 0.0, 1.05, 5.2, 6.2),
            Placement::simple(BuildingKind::MarketStall, cx - 6.5, cz + 7.5, 0.35, 1.0),
            Placement::simple(BuildingKind::MarketStall, cx + 7.5, cz + 8.0, -0.35, 1.0),
            Placement::simple(BuildingKind::Banner, cx - 4.0, cz + 24.0, 0.0, 1.0),
            Placement::simple(BuildingKind::Banner, cx + 4.0, cz + 24.0, 0.0, 1.0),
        ];
        for p in items {
            add_building(s, world, p);
        }
        for i in 0..4 {
            let ang = i as f32 * (TAU / 4.0) + 0.55 + rng.range(-0.14, 0.14);
            let bx = cx + ang.cos() * 28.0;
            let bz = cz + ang.sin() * 28.0;
            add_building(
                s,
                world,
                Placement::solid(
                    BuildingKind::Cottage,
                    bx,
                    bz,
                    -ang - FRAC_PI_2,
                    1.05,
                    3.2,
                    5.2,
                ),
            );
        }
    }

    fn populate_walled_bastion(s: &mut Settlement, world: &WorldGen) {
        let cx = s.center.x;
        let cz = s.center.z;
        let items = [
            Placement::solid(BuildingKind::GuildHall, cx, cz - 18.0, 0.0, 1.15, 6.8, 9.0),
            Placement::solid(BuildingKind::Well, cx, cz + 4.0, 0.0, 1.25, 1.6, 3.0),
            Placement::solid(
                BuildingKind::BlacksmithForge,
                cx + 24.0,
                cz - 4.0,
                -1.5,
                1.1,
                3.8,
                5.2,
            ),
            Placement::solid(
                BuildingKind::Stables,
                cx - 24.0,
                cz + 8.0,
                1.5,
                1.05,
                4.2,
                4.2,
            ),
            Placement::simple(BuildingKind::MarketStall, cx - 8.5, cz + 12.0, 0.2, 1.0),
            Placement::simple(BuildingKind::MarketStall, cx + 8.5, cz + 12.0, -0.2, 1.0),
            Placement::simple(BuildingKind::MarketStall, cx - 14.0, cz - 8.0, 1.2, 1.0),
            Placement::solid(
                BuildingKind::Watchtower,
                cx - 35.0,
                cz - 35.0,
                0.7,
                1.1,
                2.6,
                11.0,
            ),
            Placement::solid(
                BuildingKind::Watchtower,
                cx + 35.0,
                cz - 35.0,
                -0.7,
                1.1,
                2.6,
                11.0,
            ),
            Placement::simple(BuildingKind::Banner, cx - 5.0, cz + 24.0, 0.0, 1.15),
            Placement::simple(BuildingKind::Banner, cx + 5.0, cz + 24.0, 0.0, 1.15),
        ];
        for p in items {
            add_building(s, world, p);
        }
        for i in 0..6 {
            let ang = i as f32 * (TAU / 6.0) + 0.25;
            add_building(
                s,
                world,
                Placement::solid(
                    BuildingKind::Cottage,
                    cx + ang.cos() * 34.0,
                    cz + ang.sin() * 34.0,
                    -ang - FRAC_PI_2,
                    1.08,
                    3.4,
                    5.4,
                ),
            );
        }
        let wall_r = 49.0;
        for i in 0..16 {
            let ang = i as f32 * (TAU / 16.0);
            let wx = cx + ang.cos() * wall_r;
            let wz = cz + ang.sin() * wall_r;
            let yaw = -ang + FRAC_PI_2;
            if i == 6 {
                add_building(
                    s,
                    world,
                    Placement::solid(BuildingKind::Gatehouse, wx, wz, yaw, 1.15, 2.0, 10.0),
                );
            } else {
                add_building(
                    s,
                    world,
                    Placement::solid(BuildingKind::StoneWallSeg, wx, wz, yaw, 1.08, 2.6, 6.5),
                );
            }
        }
    }

    fn populate_sky_crag(&mut self, s: &mut Settlement, world: &WorldGen) {
        let cx = s.center.x;
        let cz = s.center.z;
        self.dragon_roost_pos = Vec3::new(cx, world.sample_height(cx, cz - 16.0) + 2.5, cz - 16.0);
        let items = [
            Placement::simple(BuildingKind::DragonRoost, cx, cz - 16.0, 0.0, 1.0),
            Placement::solid(BuildingKind::GuildHall, cx, cz + 18.0, PI, 1.1, 6.4, 8.5),
            Placement::solid(
                BuildingKind::BlacksmithForge,
                cx + 26.0,
                cz + 6.0,
                -1.6,
                1.0,
                3.6,
                5.2,
            ),
            Placement::solid(
                BuildingKind::Stables,
                cx - 26.0,
                cz + 6.0,
                1.6,
                1.0,
                4.0,
                4.2,
            ),
            Placement::solid(
                BuildingKind::Watchtower,
                cx - 38.0,
                cz - 22.0,
                0.5,
                1.1,
                2.5,
                11.0,
            ),
            Placement::solid(
                BuildingKind::Watchtower,
                cx + 38.0,
                cz - 22.0,
                -0.5,
                1.1,
                2.5,
                11.0,
            ),
            Placement::simple(BuildingKind::Banner, cx - 10.0, cz + 2.0, 0.0, 1.2),
            Placement::simple(BuildingKind::Banner, cx + 10.0, cz + 2.0, 0.0, 1.2),
        ];
        for p in items {
            add_building(s, world, p);
        }
        let sky_tint = ColorRgba::new(128, 178, 224, 255);
        for i in 0..6 {
            let ang = i as f32 * (TAU / 6.0);
            add_building(
                s,
                world,
                Placement::solid(
                    BuildingKind::Cottage,
                    cx + ang.cos() * 35.0,
                    cz + ang.sin() * 35.0,
                    -ang - FRAC_PI_2,
                    1.0,
                    3.2,
                    5.2,
                )
                .with_tint(sky_tint),
            );
        }
    }

    /// Generates all 9 villages across 3 tiers and registers plateaus and Catmull-Rom roads.
    pub fn build_layout(&mut self, world: &mut WorldGen) {
        self.settlements.clear();
        let mut rng = Rng::new(world.seed() ^ 0x005E_771E_2026);

        struct Def {
            name: &'static str,
            tier: SettlementTier,
            x: f32,
            z: f32,
            inner_r: f32,
            outer_r: f32,
            target_h: f32,
        }

        const DEFS: [Def; 9] = [
            Def {
                name: "Willowbrook",
                tier: SettlementTier::SmallHamlet,
                x: -780.0,
                z: 820.0,
                inner_r: 28.0,
                outer_r: 62.0,
                target_h: 4.0,
            },
            Def {
                name: "Brambleford",
                tier: SettlementTier::SmallHamlet,
                x: -340.0,
                z: 1120.0,
                inner_r: 28.0,
                outer_r: 62.0,
                target_h: 3.8,
            },
            Def {
                name: "Misty Hollow",
                tier: SettlementTier::SmallHamlet,
                x: 420.0,
                z: 1060.0,
                inner_r: 28.0,
                outer_r: 62.0,
                target_h: 5.2,
            },
            Def {
                name: "Pinecrest",
                tier: SettlementTier::SmallHamlet,
                x: -960.0,
                z: 120.0,
                inner_r: 28.0,
                outer_r: 62.0,
                target_h: 8.5,
            },
            Def {
                name: "Rivercross Market",
                tier: SettlementTier::MediumMarket,
                x: -260.0,
                z: 360.0,
                inner_r: 40.0,
                outer_r: 82.0,
                target_h: 5.0,
            },
            Def {
                name: "Ironvale",
                tier: SettlementTier::MediumMarket,
                x: 620.0,
                z: 180.0,
                inner_r: 40.0,
                outer_r: 82.0,
                target_h: 7.5,
            },
            Def {
                name: "Goldwheat Crossing",
                tier: SettlementTier::MediumMarket,
                x: 220.0,
                z: -460.0,
                inner_r: 40.0,
                outer_r: 82.0,
                target_h: 10.5,
            },
            Def {
                name: "Sunspire Bastion",
                tier: SettlementTier::WalledBastion,
                x: 180.0,
                z: 160.0,
                inner_r: 58.0,
                outer_r: 108.0,
                target_h: 6.2,
            },
            Def {
                name: "Sky-Crag Sanctuary",
                tier: SettlementTier::SkyCragSanctuary,
                x: -720.0,
                z: -680.0,
                inner_r: 54.0,
                outer_r: 104.0,
                target_h: 28.0,
            },
        ];

        for d in &DEFS {
            world.register_plateau(Vec2::new(d.x, d.z), d.inner_r, d.outer_r, d.target_h);
        }

        let oak = Vec2::new(OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z);
        let sh_approach = Vec2::new(STRONGHOLD_WORLD_X - 140.0, STRONGHOLD_WORLD_Z + 140.0);
        world.add_road_spline(
            vec![
                oak,
                Vec2::new(-780.0, 820.0),
                Vec2::new(-260.0, 360.0),
                Vec2::new(180.0, 160.0),
            ],
            4.8,
            false,
        );
        world.add_road_spline(
            vec![
                oak,
                Vec2::new(-340.0, 1120.0),
                Vec2::new(420.0, 1060.0),
                Vec2::new(620.0, 180.0),
            ],
            4.5,
            false,
        );
        world.add_road_spline(
            vec![
                Vec2::new(-780.0, 820.0),
                Vec2::new(-960.0, 120.0),
                Vec2::new(-720.0, -680.0),
                Vec2::new(220.0, -460.0),
            ],
            4.4,
            false,
        );
        world.add_road_spline(
            vec![
                Vec2::new(180.0, 160.0),
                Vec2::new(620.0, 180.0),
                Vec2::new(860.0, -380.0),
                sh_approach,
            ],
            5.4,
            true,
        );
        world.add_road_spline(
            vec![
                Vec2::new(180.0, 160.0),
                Vec2::new(220.0, -460.0),
                Vec2::new(760.0, -860.0),
                sh_approach,
            ],
            5.2,
            true,
        );

        for (i, d) in DEFS.iter().enumerate() {
            let mut s = Settlement {
                id: i as i32,
                name: d.name.to_string(),
                tier: d.tier,
                center: Vec3::new(d.x, world.sample_height(d.x, d.z), d.z),
                radius: d.inner_r + 18.0,
                discovered: i == 0,
                buildings: Vec::new(),
                colliders: Vec::new(),
            };
            match d.tier {
                SettlementTier::SmallHamlet => Self::populate_hamlet(&mut s, world, &mut rng),
                SettlementTier::MediumMarket => Self::populate_market(&mut s, world, &mut rng),
                SettlementTier::WalledBastion => Self::populate_walled_bastion(&mut s, world),
                SettlementTier::SkyCragSanctuary => self.populate_sky_crag(&mut s, world),
            }
            self.settlements.push(s);
        }
    }

    pub fn update_discovery(&mut self, player_pos: Vec3) -> Option<String> {
        for s in &mut self.settlements {
            let dist = dist_2d(player_pos.x, player_pos.z, s.center.x, s.center.z);
            if !s.discovered && dist <= s.radius + 26.0 {
                s.discovered = true;
                return Some(s.name.clone());
            }
        }
        None
    }

    pub fn gather_nearby_colliders(
        &self,
        player_pos: Vec3,
        max_dist: f32,
        out_boxes: &mut Vec<ColliderAabb>,
    ) {
        for s in &self.settlements {
            if dist_2d(player_pos.x, player_pos.z, s.center.x, s.center.z) > max_dist + s.radius {
                continue;
            }
            out_boxes.extend_from_slice(&s.colliders);
        }
    }

    pub fn settlements(&self) -> &[Settlement] {
        &self.settlements
    }

    pub fn settlements_mut(&mut self) -> &mut [Settlement] {
        &mut self.settlements
    }

    pub fn discovered_count(&self) -> usize {
        self.settlements.iter().filter(|s| s.discovered).count()
    }

    pub fn dragon_roost_pos(&self) -> Vec3 {
        self.dragon_roost_pos
    }
}
