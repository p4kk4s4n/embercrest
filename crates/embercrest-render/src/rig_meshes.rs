use embercrest_core::math::ColorRgba;
use glam::{Vec2, Vec3};

use crate::procedural_mesh::{
    build_beveled_box, build_cubic_bezier_patch, build_lathe_catmull_rom, build_loop_icosphere,
    build_superellipsoid, build_sword_blade, build_tapered_capsule, MeshData, MAT_CLOTH, MAT_GOLD,
    MAT_SKIN, MAT_STEEL, MAT_WOOD,
};

const WHITE: ColorRgba = ColorRgba::new(255, 255, 255, 255);

/// Articulated 19-bone humanoid chibi procedural mesh kit (all 6 hero classes, enemies, NPCs).
pub struct HumanoidPartMeshes {
    pub pelvis: MeshData,
    pub torso: MeshData,
    pub head: MeshData,
    pub arm_seg: MeshData,
    pub hand: MeshData,
    pub leg_seg: MeshData,
    pub boot: MeshData,
    pub cape: MeshData,
    pub helm_visor: MeshData,
    pub hood: MeshData,
    pub wizard_hat: MeshData,
    pub halo_circlet: MeshData,
    pub bard_beret: MeshData,
    pub weapon_blade: MeshData,
    pub weapon_staff: MeshData,
    pub weapon_bow: MeshData,
    pub weapon_mace: MeshData,
    pub shield_crest: MeshData,
    pub orb_radiant: MeshData,
    pub malakor_horn: MeshData,
    pub tower_shield: MeshData,
}

impl HumanoidPartMeshes {
    pub fn build() -> Self {
        let pelvis =
            build_superellipsoid(Vec3::new(0.24, 0.14, 0.19), (0.85, 0.85), (14, 10), WHITE, MAT_CLOTH);
        let torso =
            build_superellipsoid(Vec3::new(0.28, 0.28, 0.22), (0.82, 0.82), (16, 12), WHITE, MAT_CLOTH);
        let head = build_loop_icosphere(0.36, 3, WHITE, MAT_SKIN);
        let arm_seg = build_tapered_capsule(0.085, 0.072, 0.17, (12, 6), WHITE, MAT_CLOTH);
        let hand = build_loop_icosphere(0.075, 2, WHITE, MAT_SKIN);
        let leg_seg = build_tapered_capsule(0.095, 0.082, 0.20, (12, 6), WHITE, MAT_CLOTH);
        let boot =
            build_superellipsoid(Vec3::new(0.10, 0.08, 0.15), (0.75, 0.75), (12, 8), WHITE, MAT_WOOD);

        let mut cape_ctrl = [[Vec3::ZERO; 4]; 4];
        for (r, row) in cape_ctrl.iter_mut().enumerate() {
            let v = r as f32 / 3.0;
            let width = 0.24 + v * 0.22;
            for (c, pt) in row.iter_mut().enumerate() {
                let u = (c as f32 / 3.0) * 2.0 - 1.0;
                *pt = Vec3::new(u * width, -v * 0.68, -0.06 - v * 0.14 + u * u * 0.05);
            }
        }
        let cape = build_cubic_bezier_patch(&cape_ctrl, (10, 10), 0.02, WHITE, MAT_CLOTH);

        let helm_profile = [
            Vec2::new(0.39, -0.08),
            Vec2::new(0.41, 0.12),
            Vec2::new(0.35, 0.32),
            Vec2::new(0.16, 0.44),
            Vec2::new(0.0, 0.48),
        ];
        let helm_visor = build_lathe_catmull_rom(&helm_profile, 24, 5, WHITE, MAT_STEEL);

        let hood_profile = [
            Vec2::new(0.40, -0.10),
            Vec2::new(0.42, 0.15),
            Vec2::new(0.34, 0.36),
            Vec2::new(0.12, 0.48),
            Vec2::new(0.0, 0.54),
        ];
        let hood = build_lathe_catmull_rom(&hood_profile, 20, 5, WHITE, MAT_CLOTH);

        let hat_profile = [
            Vec2::new(0.62, 0.14),
            Vec2::new(0.42, 0.20),
            Vec2::new(0.34, 0.38),
            Vec2::new(0.18, 0.68),
            Vec2::new(0.02, 0.96),
        ];
        let wizard_hat = build_lathe_catmull_rom(&hat_profile, 24, 5, WHITE, MAT_CLOTH);

        let halo_circlet =
            build_superellipsoid(Vec3::new(0.42, 0.05, 0.42), (0.35, 0.9), (20, 8), WHITE, MAT_GOLD);
        let bard_beret =
            build_superellipsoid(Vec3::new(0.44, 0.16, 0.40), (0.9, 0.9), (18, 10), WHITE, MAT_CLOTH);

        let weapon_blade = build_sword_blade(1.05, 0.11, 0.032, (WHITE, WHITE), MAT_STEEL);
        let weapon_staff = build_tapered_capsule(0.042, 0.048, 1.45, (12, 6), WHITE, MAT_WOOD);
        let weapon_bow = build_tapered_capsule(0.035, 0.035, 0.95, (10, 6), WHITE, MAT_WOOD);
        let weapon_mace = build_tapered_capsule(0.045, 0.095, 0.85, (12, 6), WHITE, MAT_GOLD);
        let shield_crest = build_beveled_box(Vec3::new(0.48, 0.62, 0.08), 0.03, WHITE, MAT_STEEL);
        let orb_radiant = build_loop_icosphere(0.16, 2, WHITE, MAT_GOLD);
        let malakor_horn = build_tapered_capsule(0.09, 0.02, 0.46, (10, 6), WHITE, MAT_STEEL);
        let tower_shield = build_beveled_box(Vec3::new(0.68, 1.05, 0.11), 0.04, WHITE, MAT_STEEL);

        Self {
            pelvis,
            torso,
            head,
            arm_seg,
            hand,
            leg_seg,
            boot,
            cape,
            helm_visor,
            hood,
            wizard_hat,
            halo_circlet,
            bard_beret,
            weapon_blade,
            weapon_staff,
            weapon_bow,
            weapon_mace,
            shield_crest,
            orb_radiant,
            malakor_horn,
            tower_shield,
        }
    }
}

/// Articulated 23-bone Warhorse and 37-bone Sky-Drake procedural mesh kit.
pub struct MountPartMeshes {
    pub horse_torso: MeshData,
    pub horse_neck: MeshData,
    pub horse_head: MeshData,
    pub horse_leg: MeshData,
    pub horse_tail: MeshData,
    pub drake_torso: MeshData,
    pub drake_neck: MeshData,
    pub drake_head: MeshData,
    pub drake_jaw: MeshData,
    pub drake_tail: MeshData,
    pub drake_wing_bone: MeshData,
    pub drake_wing_membrane: MeshData,
    pub drake_leg: MeshData,
}

impl MountPartMeshes {
    pub fn build() -> Self {
        let horse_torso =
            build_superellipsoid(Vec3::new(0.36, 0.34, 0.48), (0.85, 0.85), (16, 10), WHITE, MAT_CLOTH);
        let horse_neck = build_tapered_capsule(0.18, 0.14, 0.36, (12, 6), WHITE, MAT_CLOTH);
        let horse_head =
            build_superellipsoid(Vec3::new(0.16, 0.18, 0.30), (0.8, 0.8), (14, 10), WHITE, MAT_CLOTH);
        let horse_leg = build_tapered_capsule(0.085, 0.068, 0.42, (10, 5), WHITE, MAT_WOOD);
        let horse_tail = build_tapered_capsule(0.08, 0.03, 0.44, (10, 5), WHITE, MAT_CLOTH);

        let drake_torso =
            build_superellipsoid(Vec3::new(0.42, 0.36, 0.56), (0.82, 0.82), (16, 10), WHITE, MAT_STEEL);
        let drake_neck = build_tapered_capsule(0.17, 0.14, 0.34, (12, 5), WHITE, MAT_STEEL);
        let drake_head =
            build_superellipsoid(Vec3::new(0.24, 0.20, 0.32), (0.78, 0.78), (14, 10), WHITE, MAT_STEEL);
        let drake_jaw =
            build_superellipsoid(Vec3::new(0.17, 0.08, 0.24), (0.75, 0.75), (10, 6), WHITE, MAT_STEEL);
        let drake_tail = build_tapered_capsule(0.14, 0.08, 0.40, (10, 5), WHITE, MAT_STEEL);
        let drake_wing_bone = build_tapered_capsule(0.06, 0.04, 0.86, (10, 5), WHITE, MAT_WOOD);

        let mut wing_ctrl = [[Vec3::ZERO; 4]; 4];
        for (r, row) in wing_ctrl.iter_mut().enumerate() {
            let v = r as f32 / 3.0;
            for (c, pt) in row.iter_mut().enumerate() {
                let u = c as f32 / 3.0;
                *pt = Vec3::new(u * 0.92, (u * 1.4).sin() * 0.08, -v * 0.72);
            }
        }
        let drake_wing_membrane =
            build_cubic_bezier_patch(&wing_ctrl, (8, 8), 0.015, WHITE, MAT_CLOTH);
        let drake_leg = build_tapered_capsule(0.10, 0.075, 0.34, (10, 5), WHITE, MAT_STEEL);

        Self {
            horse_torso,
            horse_neck,
            horse_head,
            horse_leg,
            horse_tail,
            drake_torso,
            drake_neck,
            drake_head,
            drake_jaw,
            drake_tail,
            drake_wing_bone,
            drake_wing_membrane,
            drake_leg,
        }
    }
}

/// Smooth procedural world props: campfire pit, village buildings, camp tents & chibi trees.
pub struct WorldPropMeshes {
    pub firepit_stone: MeshData,
    pub charred_log: MeshData,
    pub flame_tongue: MeshData,
    pub ember_spark: MeshData,
    pub cottage_wall: MeshData,
    pub cottage_roof: MeshData,
    pub watchtower: MeshData,
    pub war_tent: MeshData,
    pub palisade_post: MeshData,
    pub tree_trunk: MeshData,
    pub tree_canopy: MeshData,
}

impl WorldPropMeshes {
    pub fn build() -> Self {
        let firepit_stone =
            build_superellipsoid(Vec3::new(0.24, 0.16, 0.20), (0.85, 0.85), (12, 8), WHITE, MAT_WOOD);
        let charred_log = build_tapered_capsule(0.085, 0.075, 0.92, (10, 5), WHITE, MAT_WOOD);
        let flame_profile = [
            Vec2::new(0.0, 0.0),
            Vec2::new(0.26, 0.16),
            Vec2::new(0.22, 0.42),
            Vec2::new(0.11, 0.72),
            Vec2::new(0.0, 0.98),
        ];
        let flame_tongue = build_lathe_catmull_rom(&flame_profile, 14, 4, WHITE, MAT_CLOTH);
        let ember_spark = build_loop_icosphere(0.065, 1, WHITE, MAT_GOLD);

        let cottage_wall = build_beveled_box(Vec3::new(4.2, 2.8, 3.6), 0.12, WHITE, MAT_WOOD);
        let roof_profile = [
            Vec2::new(3.2, 0.0),
            Vec2::new(2.7, 0.65),
            Vec2::new(1.5, 1.55),
            Vec2::new(0.0, 2.25),
        ];
        let cottage_roof = build_lathe_catmull_rom(&roof_profile, 4, 3, WHITE, MAT_CLOTH);

        let watchtower = build_beveled_box(Vec3::new(2.4, 6.2, 2.4), 0.1, WHITE, MAT_WOOD);
        let tent_profile = [
            Vec2::new(2.3, 0.0),
            Vec2::new(1.6, 1.1),
            Vec2::new(0.6, 2.1),
            Vec2::new(0.0, 2.65),
        ];
        let war_tent = build_lathe_catmull_rom(&tent_profile, 10, 3, WHITE, MAT_CLOTH);
        let palisade_post = build_tapered_capsule(0.18, 0.05, 2.8, (8, 4), WHITE, MAT_WOOD);

        let tree_trunk = build_tapered_capsule(0.32, 0.18, 2.2, (10, 4), WHITE, MAT_WOOD);
        let canopy_profile = [
            Vec2::new(0.0, 0.0),
            Vec2::new(1.85, 0.35),
            Vec2::new(1.35, 1.6),
            Vec2::new(0.82, 2.65),
            Vec2::new(0.0, 3.7),
        ];
        let tree_canopy = build_lathe_catmull_rom(&canopy_profile, 12, 3, WHITE, MAT_CLOTH);

        Self {
            firepit_stone,
            charred_log,
            flame_tongue,
            ember_spark,
            cottage_wall,
            cottage_roof,
            watchtower,
            war_tent,
            palisade_post,
            tree_trunk,
            tree_canopy,
        }
    }
}
