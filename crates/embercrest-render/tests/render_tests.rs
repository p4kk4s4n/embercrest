use embercrest_core::math::ColorRgba;
use embercrest_core::rig_contract::HeroClassId;
use embercrest_core::types::ColliderAabb;
use embercrest_render::camera::{CameraRig, ColliderSphere};
use embercrest_render::portraits::PortraitBank;
use embercrest_render::procedural_mesh::{
    build_beveled_box, build_cubic_bezier_patch, build_lathe_catmull_rom, build_loop_icosphere,
    build_superellipsoid, build_sword_blade, build_tapered_capsule, MeshData, MAT_CLOTH, MAT_SKIN,
    MAT_STEEL, MAT_STONE,
};
use embercrest_render::ribbon_trail::RibbonTrail;
use embercrest_render::shaders::ALL_SHADERS;
use embercrest_render::world_textures::{chibi_face_rgba, WorldTextureSet};
use glam::{Mat4, Vec2, Vec3};
use naga::front::wgsl;
use naga::valid::{Capabilities, ValidationFlags, Validator};

const WHITE: ColorRgba = ColorRgba::new(255, 255, 255, 255);

#[test]
fn procedural_meshes_are_valid_and_smooth() {
    let ico = build_loop_icosphere(1.0, 3, WHITE, MAT_SKIN);
    assert_eq!(ico.triangle_count(), 1280);
    assert!(ico.validate_geometry(0.05));

    let super_e = build_superellipsoid(
        Vec3::new(0.6, 0.8, 0.5),
        (0.7, 0.7),
        (16, 12),
        WHITE,
        MAT_CLOTH,
    );
    assert!(super_e.validate_geometry(0.05));

    let cap = build_tapered_capsule(0.3, 0.2, 1.0, (12, 3), WHITE, MAT_CLOTH);
    assert!(cap.validate_geometry(0.05));

    let prof = [
        Vec2::new(0.0, 0.0),
        Vec2::new(0.4, 0.2),
        Vec2::new(0.5, 0.8),
        Vec2::new(0.0, 1.0),
    ];
    let lathe = build_lathe_catmull_rom(&prof, 24, 3, WHITE, MAT_STONE);
    assert!(lathe.validate_geometry(0.05));

    let mut ctrl = [[Vec3::ZERO; 4]; 4];
    for (r, row) in ctrl.iter_mut().enumerate() {
        for (c, cell) in row.iter_mut().enumerate() {
            *cell = Vec3::new(
                c as f32 * 0.3,
                -(r as f32) * 0.4,
                (c as f32 * 0.3).sin() * 0.1,
            );
        }
    }
    let cape = build_cubic_bezier_patch(&ctrl, (6, 6), 0.04, WHITE, MAT_CLOTH);
    assert!(cape.validate_geometry(0.05));

    let bevel = build_beveled_box(Vec3::new(1.0, 1.2, 0.8), 0.15, WHITE, MAT_STONE);
    assert!(bevel.validate_geometry(0.05));

    let blade = build_sword_blade(1.4, 0.22, 0.08, (WHITE, WHITE), MAT_STEEL);
    assert!(blade.validate_geometry(0.05));

    let mut combined = MeshData::new();
    combined.append(&ico, Mat4::IDENTITY, "Head", None, None);
    combined.append(&blade, Mat4::from_translation(Vec3::X), "Blade", None, None);
    assert_eq!(
        combined.triangle_count(),
        ico.triangle_count() + blade.triangle_count()
    );
    assert_eq!(combined.sub_meshes.len(), 2);
}

#[test]
fn world_textures_generate_256x256_tiles() {
    let set = WorldTextureSet::generate();
    for tex in [&set.grass, &set.cobble, &set.cottage, &set.stronghold] {
        assert_eq!(tex.width, 256);
        assert_eq!(tex.height, 256);
        assert_eq!(tex.pixels.len(), 256 * 256 * 4);
        assert!(tex.pixels.iter().skip(3).step_by(4).all(|&a| a == 255));
        let first = tex.pixel_at(0, 0);
        let varied = (0..256).any(|x| tex.pixel_at(x, x) != first);
        assert!(varied);
    }

    let face = chibi_face_rgba(
        ColorRgba::new(64, 132, 224, 255),
        ColorRgba::new(255, 168, 168, 180),
    );
    assert_eq!((face.width, face.height), (64, 64));
}

#[test]
fn ribbon_trail_hermite_subdivision() {
    let mut trail = RibbonTrail::new(12);
    trail.emit(
        Vec3::new(0.0, 1.0, 0.0),
        Vec3::new(0.0, 0.2, 0.0),
        WHITE,
        WHITE,
        0.3,
    );
    trail.emit(
        Vec3::new(0.6, 1.2, 0.3),
        Vec3::new(0.3, 0.3, 0.1),
        WHITE,
        WHITE,
        0.3,
    );
    trail.emit(
        Vec3::new(1.1, 0.9, 0.8),
        Vec3::new(0.5, 0.2, 0.3),
        WHITE,
        WHITE,
        0.3,
    );
    let strip = trail.generate_hermite_strip(4);
    assert_eq!(strip.len(), 9);
}

#[test]
fn embedded_hero_portraits_decode_128x128() {
    let bank = PortraitBank::load_embedded().expect("decode embedded portraits");
    for cls in HeroClassId::ALL {
        let img = bank.get(cls);
        assert_eq!((img.width, img.height), (128, 128));
        assert_eq!(img.pixels.len(), 128 * 128 * 4);
    }
}

#[test]
fn camera_rig_pulls_in_for_colliders_and_terrain() {
    let rig = CameraRig::new();
    let pivot = Vec3::new(0.0, 1.5, 0.0);
    let dir = Vec3::Z;
    let none_terrain: Option<&fn(f32, f32) -> f32> = None;

    let sphere = [ColliderSphere {
        center: Vec3::new(0.0, 1.5, 5.0),
        radius: 1.0,
    }];
    let d_sphere = rig.compute_safe_arm_distance(pivot, dir, 10.0, none_terrain, &sphere, &[]);
    assert!(d_sphere < 4.0);

    let box_col = [ColliderAabb::new(
        Vec3::new(-1.0, 0.0, 4.0),
        Vec3::new(1.0, 3.0, 6.0),
    )];
    let d_box = rig.compute_safe_arm_distance(pivot, dir, 10.0, none_terrain, &[], &box_col);
    assert!(d_box < 4.0);

    let hill = |_x: f32, z: f32| if z > 4.0 { 5.0 } else { 0.0 };
    let d_hill = rig.compute_safe_arm_distance(pivot, dir, 10.0, Some(&hill), &[], &[]);
    assert!(d_hill < 5.5);
}

#[test]
fn all_wgsl_shaders_pass_naga_validation() {
    let mut validator = Validator::new(ValidationFlags::all(), Capabilities::empty());
    for (name, src) in ALL_SHADERS {
        let module = wgsl::parse_str(src).unwrap_or_else(|err| {
            panic!("WGSL parse failed for {name}:\n{}", err.emit_to_string(src))
        });
        validator
            .validate(&module)
            .unwrap_or_else(|err| panic!("WGSL validation failed for {name}: {err:?}"));
    }
}

#[test]
fn rig_mesh_kits_have_valid_geometry() {
    let h = embercrest_render::rig_meshes::HumanoidPartMeshes::build();
    assert!(h.head.validate_geometry(1e-2) && h.head.triangle_count() > 100);
    assert!(h.torso.validate_geometry(1e-2) && h.cape.validate_geometry(1e-2));
    assert!(h.helm_visor.validate_geometry(1e-2) && h.wizard_hat.validate_geometry(1e-2));
    assert!(h.weapon_blade.validate_geometry(1e-2) && h.shield_crest.validate_geometry(1e-2));

    let m = embercrest_render::rig_meshes::MountPartMeshes::build();
    assert!(m.horse_torso.validate_geometry(1e-2) && m.horse_head.validate_geometry(1e-2));
    assert!(m.drake_torso.validate_geometry(1e-2) && m.drake_wing_membrane.validate_geometry(1e-2));

    let p = embercrest_render::rig_meshes::WorldPropMeshes::build();
    assert!(p.firepit_stone.validate_geometry(1e-2) && p.charred_log.validate_geometry(1e-2));
    assert!(p.flame_tongue.validate_geometry(1e-2) && p.cottage_roof.validate_geometry(1e-2));
    assert!(p.tree_trunk.validate_geometry(1e-2) && p.tree_canopy.validate_geometry(1e-2));
}
