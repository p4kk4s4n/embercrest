use std::cell::RefCell;
use std::collections::HashSet;
use std::rc::Rc;
use std::sync::Arc;

use embercrest_app::audio_output::AudioOutputHandle;
use embercrest_app::game_state::{AppScreen, GameState};
use embercrest_app::hud::{draw_hud, HudActions};
use embercrest_app::storage::{default_save_slot, load_string, save_string};
use embercrest_audio::engine::AudioBackend;
use embercrest_combat::combat::{CombatInput, EnemyState};
use embercrest_coop::party::PartySlotMode;
use embercrest_core::config::{
    APP_TITLE, DEFAULT_OUTLINE_WIDTH, INK_B, INK_G, INK_R, OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z,
    SHADOW_ORTHO_HALF, SUN_DIR_X, SUN_DIR_Y, SUN_DIR_Z,
};
use embercrest_core::input::{ActionBits, PlayerInputFrame};
use embercrest_core::math::{dist_2d, mat4_from_pos_quat_scale, mat4_from_pos_yaw_scale, ColorRgba};
use embercrest_core::rig_contract::{BoneId, DrakeBoneId, HeroClassId, HorseBoneId, SocketId};
use embercrest_core::types::{AshfangTier, NpcArchetype};
use embercrest_entities::mounts::ActiveMount;
use embercrest_entities::player_class::{
    get_hero_class_def, HeadgearKind, OffhandKind, WeaponKind,
};
use embercrest_render::pipeline::{
    GpuMesh, GpuTexture, ModelUniforms, OutlineUniforms, PointLight, PostUniforms,
    RibbonGpuVertex, ShaderPipeline, SkyUniforms,
};
use embercrest_render::procedural_mesh::{
    build_beveled_box, MeshData, MAT_FOLIAGE, MAT_STONE,
};
use embercrest_render::ribbon_trail::RibbonTrail;
use embercrest_render::rig_meshes::{HumanoidPartMeshes, MountPartMeshes, WorldPropMeshes};
use embercrest_render::world_textures::WorldTextureSet;
use embercrest_world::settlements::BuildingKind;
use glam::{Mat4, Quat, Vec2, Vec3};
use winit::application::ApplicationHandler;
use winit::dpi::LogicalSize;
use winit::event::{ElementState, MouseButton, MouseScrollDelta, WindowEvent};
use winit::event_loop::{ActiveEventLoop, ControlFlow, EventLoop};
use winit::keyboard::{KeyCode, PhysicalKey};
use winit::window::{Window, WindowId};

const DRAW_POOL_CAP: usize = 512;
const RIBBON_MAX_VERTS: usize = 256;

struct FrameClock {
    #[cfg(not(target_arch = "wasm32"))]
    last: std::time::Instant,
    #[cfg(target_arch = "wasm32")]
    last_sec: f64,
}

impl FrameClock {
    fn new() -> Self {
        #[cfg(not(target_arch = "wasm32"))]
        {
            Self {
                last: std::time::Instant::now(),
            }
        }
        #[cfg(target_arch = "wasm32")]
        {
            Self {
                last_sec: js_sys::Date::now() * 0.001,
            }
        }
    }

    fn tick_dt(&mut self) -> f32 {
        #[cfg(not(target_arch = "wasm32"))]
        {
            let now = std::time::Instant::now();
            let dt = now.duration_since(self.last).as_secs_f32();
            self.last = now;
            dt.clamp(1e-4, 0.1)
        }
        #[cfg(target_arch = "wasm32")]
        {
            let now = js_sys::Date::now() * 0.001;
            let dt = (now - self.last_sec) as f32;
            self.last_sec = now;
            dt.clamp(1e-4, 0.1)
        }
    }
}

struct DrawSlot {
    model_buf: wgpu::Buffer,
    model_bg_white: wgpu::BindGroup,
    model_bg_grass: wgpu::BindGroup,
    outline_buf: wgpu::Buffer,
    outline_bg: wgpu::BindGroup,
}

struct DrawCmd<'a> {
    mesh: &'a GpuMesh,
    model: Mat4,
    tint: [f32; 4],
    emissive: f32,
    outline: bool,
    use_grass_tex: bool,
}

struct GpuHumanoidKit {
    pelvis: GpuMesh,
    torso: GpuMesh,
    head: GpuMesh,
    arm_seg: GpuMesh,
    hand: GpuMesh,
    leg_seg: GpuMesh,
    boot: GpuMesh,
    cape: GpuMesh,
    helm_visor: GpuMesh,
    hood: GpuMesh,
    wizard_hat: GpuMesh,
    halo_circlet: GpuMesh,
    bard_beret: GpuMesh,
    weapon_blade: GpuMesh,
    weapon_staff: GpuMesh,
    weapon_bow: GpuMesh,
    weapon_mace: GpuMesh,
    shield_crest: GpuMesh,
    orb_radiant: GpuMesh,
    malakor_horn: GpuMesh,
    tower_shield: GpuMesh,
}

impl GpuHumanoidKit {
    fn upload(device: &wgpu::Device, queue: &wgpu::Queue) -> Self {
        let m = HumanoidPartMeshes::build();
        let up = |d: &MeshData| ShaderPipeline::upload_mesh(device, queue, d);
        Self {
            pelvis: up(&m.pelvis),
            torso: up(&m.torso),
            head: up(&m.head),
            arm_seg: up(&m.arm_seg),
            hand: up(&m.hand),
            leg_seg: up(&m.leg_seg),
            boot: up(&m.boot),
            cape: up(&m.cape),
            helm_visor: up(&m.helm_visor),
            hood: up(&m.hood),
            wizard_hat: up(&m.wizard_hat),
            halo_circlet: up(&m.halo_circlet),
            bard_beret: up(&m.bard_beret),
            weapon_blade: up(&m.weapon_blade),
            weapon_staff: up(&m.weapon_staff),
            weapon_bow: up(&m.weapon_bow),
            weapon_mace: up(&m.weapon_mace),
            shield_crest: up(&m.shield_crest),
            orb_radiant: up(&m.orb_radiant),
            malakor_horn: up(&m.malakor_horn),
            tower_shield: up(&m.tower_shield),
        }
    }
}

struct GpuMountKit {
    horse_torso: GpuMesh,
    horse_neck: GpuMesh,
    horse_head: GpuMesh,
    horse_leg: GpuMesh,
    horse_tail: GpuMesh,
    drake_torso: GpuMesh,
    drake_neck: GpuMesh,
    drake_head: GpuMesh,
    drake_jaw: GpuMesh,
    drake_tail: GpuMesh,
    drake_wing_bone: GpuMesh,
    drake_wing_membrane: GpuMesh,
    drake_leg: GpuMesh,
}

impl GpuMountKit {
    fn upload(device: &wgpu::Device, queue: &wgpu::Queue) -> Self {
        let m = MountPartMeshes::build();
        let up = |d: &MeshData| ShaderPipeline::upload_mesh(device, queue, d);
        Self {
            horse_torso: up(&m.horse_torso),
            horse_neck: up(&m.horse_neck),
            horse_head: up(&m.horse_head),
            horse_leg: up(&m.horse_leg),
            horse_tail: up(&m.horse_tail),
            drake_torso: up(&m.drake_torso),
            drake_neck: up(&m.drake_neck),
            drake_head: up(&m.drake_head),
            drake_jaw: up(&m.drake_jaw),
            drake_tail: up(&m.drake_tail),
            drake_wing_bone: up(&m.drake_wing_bone),
            drake_wing_membrane: up(&m.drake_wing_membrane),
            drake_leg: up(&m.drake_leg),
        }
    }
}

struct GpuWorldPropKit {
    firepit_stone: GpuMesh,
    charred_log: GpuMesh,
    flame_tongue: GpuMesh,
    ember_spark: GpuMesh,
    cottage_wall: GpuMesh,
    cottage_roof: GpuMesh,
    watchtower: GpuMesh,
    war_tent: GpuMesh,
    palisade_post: GpuMesh,
    tree_trunk: GpuMesh,
    tree_canopy: GpuMesh,
}

impl GpuWorldPropKit {
    fn upload(device: &wgpu::Device, queue: &wgpu::Queue) -> Self {
        let m = WorldPropMeshes::build();
        let up = |d: &MeshData| ShaderPipeline::upload_mesh(device, queue, d);
        Self {
            firepit_stone: up(&m.firepit_stone),
            charred_log: up(&m.charred_log),
            flame_tongue: up(&m.flame_tongue),
            ember_spark: up(&m.ember_spark),
            cottage_wall: up(&m.cottage_wall),
            cottage_roof: up(&m.cottage_roof),
            watchtower: up(&m.watchtower),
            war_tent: up(&m.war_tent),
            palisade_post: up(&m.palisade_post),
            tree_trunk: up(&m.tree_trunk),
            tree_canopy: up(&m.tree_canopy),
        }
    }
}

#[cfg(target_arch = "wasm32")]
enum WebAudioAsset {
    Music(embercrest_audio::manifest::MusicTrackId, Vec<u8>),
    WeaponAtlas(Vec<u8>, String),
}

struct GpuState {
    window: Arc<Window>,
    surface: wgpu::Surface<'static>,
    device: wgpu::Device,
    queue: wgpu::Queue,
    config: wgpu::SurfaceConfiguration,
    pipeline: ShaderPipeline,
    egui_ctx: egui::Context,
    egui_state: egui_winit::State,
    egui_renderer: egui_wgpu::Renderer,
    _grass_tex: GpuTexture,
    terrain_mesh: GpuMesh,
    terrain_center: Vec3,
    humanoids: GpuHumanoidKit,
    mounts: GpuMountKit,
    props: GpuWorldPropKit,
    pillar_mesh: GpuMesh,
    ribbon_vb: wgpu::Buffer,
    draw_pool: Vec<DrawSlot>,
}

fn build_model_bg(
    device: &wgpu::Device,
    layout: &wgpu::BindGroupLayout,
    buf: &wgpu::Buffer,
    tex: &GpuTexture,
) -> wgpu::BindGroup {
    device.create_bind_group(&wgpu::BindGroupDescriptor {
        label: Some("model_bg"),
        layout,
        entries: &[
            wgpu::BindGroupEntry {
                binding: 0,
                resource: buf.as_entire_binding(),
            },
            wgpu::BindGroupEntry {
                binding: 1,
                resource: wgpu::BindingResource::TextureView(&tex.view),
            },
            wgpu::BindGroupEntry {
                binding: 2,
                resource: wgpu::BindingResource::Sampler(&tex.sampler),
            },
        ],
    })
}

fn build_terrain_patch(state: &GameState) -> MeshData {
    let mut mesh = MeshData::new();
    let center = state.party.slots()[0].pos;
    let grid = 36usize;
    let step = 4.0f32;
    let half = (grid as f32) * step * 0.5;
    for iz in 0..=grid {
        for ix in 0..=grid {
            let x = center.x - half + ix as f32 * step;
            let z = center.z - half + iz as f32 * step;
            let y = state.world.sample_height(x, z);
            let n = state.world.sample_normal(x, z);
            let col = state.world.sample_biome_color(x, z, y, n.y);
            mesh.positions.push(Vec3::new(x, y, z));
            mesh.normals.push(n);
            mesh.uvs.push(Vec2::new(x * 0.14, z * 0.14));
            mesh.mat_params
                .push(Vec2::new(MAT_FOLIAGE.metallic, MAT_FOLIAGE.roughness));
            mesh.colors.push(col);
        }
    }
    let stride = (grid + 1) as u32;
    for iz in 0..grid as u32 {
        for ix in 0..grid as u32 {
            let a = iz * stride + ix;
            let b = a + 1;
            let c = a + stride;
            let d = c + 1;
            mesh.indices.extend_from_slice(&[a, c, b, b, c, d]);
        }
    }
    mesh
}

fn color_to_arr(c: ColorRgba) -> [f32; 4] {
    [
        c.r as f32 / 255.0,
        c.g as f32 / 255.0,
        c.b as f32 / 255.0,
        c.a as f32 / 255.0,
    ]
}

fn push_hero_rig<'a>(
    cmds: &mut Vec<DrawCmd<'a>>,
    kit: &'a GpuHumanoidKit,
    mats: &[Mat4],
    class_id: HeroClassId,
    outlines: bool,
) {
    let def = get_hero_class_def(class_id);
    let st = &def.style;
    let skin = color_to_arr(st.skin_color);
    let torso = color_to_arr(st.torso_color);
    let tunic = color_to_arr(st.tunic_color);
    let cape = color_to_arr(st.cape_color);
    let boot = color_to_arr(st.boot_color);
    let weap = color_to_arr(st.weapon_color);
    let trim = color_to_arr(st.trim_color);

    let mut add = |mesh: &'a GpuMesh, bone: BoneId, tint: [f32; 4], em: f32| {
        cmds.push(DrawCmd {
            mesh,
            model: mats[bone as usize],
            tint,
            emissive: em,
            outline: outlines,
            use_grass_tex: false,
        });
    };

    add(&kit.pelvis, BoneId::Pelvis, tunic, 0.0);
    add(&kit.torso, BoneId::Torso, torso, 0.0);
    add(&kit.head, BoneId::Head, skin, 0.0);
    add(&kit.cape, BoneId::CapeRoot, cape, 0.0);

    for b in [BoneId::UpperArmL, BoneId::ElbowL, BoneId::UpperArmR, BoneId::ElbowR] {
        add(&kit.arm_seg, b, torso, 0.0);
    }
    add(&kit.hand, BoneId::HandL, skin, 0.0);
    add(&kit.hand, BoneId::HandR, skin, 0.0);
    for b in [BoneId::HipL, BoneId::KneeL, BoneId::HipR, BoneId::KneeR] {
        add(&kit.leg_seg, b, tunic, 0.0);
    }
    add(&kit.boot, BoneId::FootL, boot, 0.0);
    add(&kit.boot, BoneId::FootR, boot, 0.0);

    match st.headgear {
        HeadgearKind::SilverVisoredHelm => add(&kit.helm_visor, BoneId::Head, torso, 0.0),
        HeadgearKind::EmeraldHood => add(&kit.hood, BoneId::Head, cape, 0.0),
        HeadgearKind::StarryWizardHat => add(&kit.wizard_hat, BoneId::Head, torso, 0.0),
        HeadgearKind::GoldenHaloCirclet => add(&kit.halo_circlet, BoneId::Head, trim, 0.4),
        HeadgearKind::TealFeatheredBeret => add(&kit.bard_beret, BoneId::Head, torso, 0.0),
        HeadgearKind::None => {}
    }

    let w_mesh = match st.weapon {
        WeaponKind::CrystalStaff => &kit.weapon_staff,
        WeaponKind::WingedMace => &kit.weapon_mace,
        _ => &kit.weapon_blade,
    };
    add(w_mesh, SocketId::WeaponSocket.host_bone(), weap, 0.05);

    match st.offhand {
        OffhandKind::CrestShield => {
            add(&kit.shield_crest, SocketId::OffhandSocket.host_bone(), cape, 0.0);
        }
        OffhandKind::RecurveBow => {
            add(&kit.weapon_bow, SocketId::OffhandSocket.host_bone(), boot, 0.0);
        }
        OffhandKind::RadiantOrb => {
            add(&kit.orb_radiant, SocketId::OffhandSocket.host_bone(), trim, 0.8);
        }
        OffhandKind::CurvedBladeOff | OffhandKind::SideRapier => {
            add(&kit.weapon_blade, SocketId::OffhandSocket.host_bone(), weap, 0.05);
        }
        OffhandKind::None => {}
    }
}

fn push_horse_rig<'a>(
    cmds: &mut Vec<DrawCmd<'a>>,
    kit: &'a GpuMountKit,
    mats: &[Mat4],
    outlines: bool,
) {
    let coat = [0.54, 0.34, 0.20, 1.0];
    let mane = [0.22, 0.14, 0.10, 1.0];
    let mut add = |mesh: &'a GpuMesh, bone: HorseBoneId, tint: [f32; 4]| {
        cmds.push(DrawCmd {
            mesh,
            model: mats[bone as usize],
            tint,
            emissive: 0.0,
            outline: outlines,
            use_grass_tex: false,
        });
    };
    add(&kit.horse_torso, HorseBoneId::Pelvis, coat);
    add(&kit.horse_torso, HorseBoneId::MidTorso, coat);
    add(&kit.horse_torso, HorseBoneId::Chest, coat);
    add(&kit.horse_neck, HorseBoneId::Neck1, coat);
    add(&kit.horse_neck, HorseBoneId::Neck2, coat);
    add(&kit.horse_head, HorseBoneId::Head, coat);
    add(&kit.horse_tail, HorseBoneId::Tail1, mane);
    for b in [
        HorseBoneId::FrontShoulderL,
        HorseBoneId::FrontElbowL,
        HorseBoneId::FrontShoulderR,
        HorseBoneId::FrontElbowR,
        HorseBoneId::RearHipL,
        HorseBoneId::RearKneeL,
        HorseBoneId::RearHipR,
        HorseBoneId::RearKneeR,
    ] {
        add(&kit.horse_leg, b, coat);
    }
}

fn push_drake_rig<'a>(
    cmds: &mut Vec<DrawCmd<'a>>,
    kit: &'a GpuMountKit,
    mats: &[Mat4],
    outlines: bool,
) {
    let teal = [0.20, 0.62, 0.58, 1.0];
    let wing = [0.92, 0.56, 0.24, 1.0];
    let mut add = |mesh: &'a GpuMesh, bone: DrakeBoneId, tint: [f32; 4], em: f32| {
        cmds.push(DrawCmd {
            mesh,
            model: mats[bone as usize],
            tint,
            emissive: em,
            outline: outlines,
            use_grass_tex: false,
        });
    };
    for b in [DrakeBoneId::Pelvis, DrakeBoneId::MidTorso, DrakeBoneId::Chest] {
        add(&kit.drake_torso, b, teal, 0.0);
    }
    for b in [DrakeBoneId::Neck1, DrakeBoneId::Neck2, DrakeBoneId::Neck3] {
        add(&kit.drake_neck, b, teal, 0.0);
    }
    add(&kit.drake_head, DrakeBoneId::Head, teal, 0.0);
    add(&kit.drake_jaw, DrakeBoneId::Jaw, teal, 0.0);
    for b in [
        DrakeBoneId::Tail1,
        DrakeBoneId::Tail2,
        DrakeBoneId::Tail3,
        DrakeBoneId::Tail4,
        DrakeBoneId::FlameTip,
    ] {
        add(&kit.drake_tail, b, teal, 0.0);
    }
    for b in [
        DrakeBoneId::WingShoulderL,
        DrakeBoneId::WingElbowL,
        DrakeBoneId::WingShoulderR,
        DrakeBoneId::WingElbowR,
    ] {
        add(&kit.drake_wing_bone, b, teal, 0.0);
        add(&kit.drake_wing_membrane, b, wing, 0.12);
    }
    for b in [
        DrakeBoneId::FrontShoulderL,
        DrakeBoneId::FrontShoulderR,
        DrakeBoneId::RearHipL,
        DrakeBoneId::RearHipR,
    ] {
        add(&kit.drake_leg, b, teal, 0.0);
    }
}

fn collect_ribbon_verts(trail: &RibbonTrail, out: &mut Vec<RibbonGpuVertex>) {
    let strip = trail.generate_hermite_strip(3);
    for sv in strip {
        if out.len() + 2 > RIBBON_MAX_VERTS {
            break;
        }
        out.push(RibbonGpuVertex {
            position: sv.tip.to_array(),
            color: color_to_arr(sv.core_color),
        });
        out.push(RibbonGpuVertex {
            position: sv.base.to_array(),
            color: color_to_arr(sv.edge_color),
        });
    }
}

#[cfg(target_arch = "wasm32")]
fn web_show_error(msg: &str) {
    if let Some(el) = web_sys::window()
        .and_then(|w| w.document())
        .and_then(|d| d.get_element_by_id("error-banner"))
    {
        let _ = el.set_attribute(
            "style",
            "display:block;position:fixed;inset:12px;top:auto;z-index:40;\
             background:rgba(40,14,18,0.95);border:1px solid #ff7b72;\
             border-radius:10px;padding:12px 16px;color:#ffd8d4;\
             font-family:monospace;font-size:12px;white-space:pre-wrap;\
             max-height:48vh;overflow:auto;",
        );
        let prev = el.text_content().unwrap_or_default();
        let next = if prev.is_empty() {
            format!("[Embercrest]\n{msg}")
        } else {
            format!("{prev}\n{msg}")
        };
        el.set_text_content(Some(&next));
    }
}

#[cfg(target_arch = "wasm32")]
fn web_viewport_size() -> (u32, u32) {
    let Some(win) = web_sys::window() else {
        return (1280, 720);
    };
    let dpr = win.device_pixel_ratio().min(1.75).max(1.0);
    let css_w = win
        .inner_width()
        .ok()
        .and_then(|v| v.as_f64())
        .unwrap_or(1280.0);
    let css_h = win
        .inner_height()
        .ok()
        .and_then(|v| v.as_f64())
        .unwrap_or(720.0);
    let w = (css_w * dpr).round().max(320.0) as u32;
    let h = (css_h * dpr).round().max(240.0) as u32;
    if let Some(canvas) = win
        .document()
        .and_then(|d| d.get_element_by_id("embercrest-canvas"))
        .and_then(|e| {
            use wasm_bindgen::JsCast;
            e.dyn_into::<web_sys::HtmlCanvasElement>().ok()
        })
    {
        if canvas.width() != w || canvas.height() != h {
            canvas.set_width(w);
            canvas.set_height(h);
        }
    }
    (w, h)
}

async fn init_gpu_async(
    window: Arc<Window>,
    terrain_data: MeshData,
    tier: embercrest_core::config::GraphicsTier,
) -> GpuState {
    #[cfg(target_arch = "wasm32")]
    let (w, h) = web_viewport_size();
    #[cfg(not(target_arch = "wasm32"))]
    let (w, h) = {
        let size = window.inner_size();
        (size.width.max(1), size.height.max(1))
    };

    let backends = if cfg!(target_arch = "wasm32") {
        wgpu::Backends::GL | wgpu::Backends::BROWSER_WEBGPU
    } else {
        wgpu::Backends::all()
    };
    let instance = wgpu::Instance::new(wgpu::InstanceDescriptor {
        backends,
        ..Default::default()
    });
    let surface = instance
        .create_surface(window.clone())
        .expect("Failed to create wgpu surface");
    let adapter = instance
        .request_adapter(&wgpu::RequestAdapterOptions {
            power_preference: wgpu::PowerPreference::HighPerformance,
            compatible_surface: Some(&surface),
            force_fallback_adapter: false,
        })
        .await
        .expect("Failed to find compatible GPU adapter");

    let limits = if cfg!(target_arch = "wasm32") {
        wgpu::Limits::downlevel_webgl2_defaults().using_resolution(adapter.limits())
    } else {
        wgpu::Limits::default()
    };
    let (device, queue) = adapter
        .request_device(
            &wgpu::DeviceDescriptor {
                label: Some("embercrest_device"),
                required_features: wgpu::Features::empty(),
                required_limits: limits,
                memory_hints: wgpu::MemoryHints::default(),
            },
            None,
        )
        .await
        .expect("Failed to create wgpu device");

    #[cfg(target_arch = "wasm32")]
    device.on_uncaptured_error(Box::new(|err| {
        web_show_error(&format!("wgpu error: {err}"));
    }));

    let caps = surface.get_capabilities(&adapter);
    let format = caps
        .formats
        .iter()
        .copied()
        .find(|f| !f.is_srgb())
        .unwrap_or(caps.formats[0]);
    let config = wgpu::SurfaceConfiguration {
        usage: wgpu::TextureUsages::RENDER_ATTACHMENT,
        format,
        width: w,
        height: h,
        present_mode: wgpu::PresentMode::AutoVsync,
        alpha_mode: caps.alpha_modes[0],
        view_formats: vec![],
        desired_maximum_frame_latency: 2,
    };
    surface.configure(&device, &config);

    let pipeline = ShaderPipeline::new(&device, &queue, format, (w, h), tier);
    let tex_set = WorldTextureSet::generate();
    let grass_tex =
        ShaderPipeline::upload_rgba_texture(&device, &queue, "grass_tex", &tex_set.grass, true);

    let terrain_mesh = ShaderPipeline::upload_mesh(&device, &queue, &terrain_data);
    let humanoids = GpuHumanoidKit::upload(&device, &queue);
    let mounts = GpuMountKit::upload(&device, &queue);
    let props = GpuWorldPropKit::upload(&device, &queue);
    let pillar_data = build_beveled_box(
        Vec3::new(0.85, 2.2, 0.85),
        0.08,
        ColorRgba::new(178, 168, 152, 255),
        MAT_STONE,
    );
    let pillar_mesh = ShaderPipeline::upload_mesh(&device, &queue, &pillar_data);
    let ribbon_vb = device.create_buffer(&wgpu::BufferDescriptor {
        label: Some("ribbon_vb"),
        size: (RIBBON_MAX_VERTS * std::mem::size_of::<RibbonGpuVertex>()) as u64,
        usage: wgpu::BufferUsages::VERTEX | wgpu::BufferUsages::COPY_DST,
        mapped_at_creation: false,
    });

    let mut draw_pool = Vec::with_capacity(DRAW_POOL_CAP);
    for _ in 0..DRAW_POOL_CAP {
        let model_buf = device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("model_u"),
            size: std::mem::size_of::<ModelUniforms>() as u64,
            usage: wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        let outline_buf = device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("outline_u"),
            size: std::mem::size_of::<OutlineUniforms>() as u64,
            usage: wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        let model_bg_white = build_model_bg(
            &device,
            &pipeline.model_bind_group_layout,
            &model_buf,
            &pipeline.white_tex,
        );
        let model_bg_grass = build_model_bg(
            &device,
            &pipeline.model_bind_group_layout,
            &model_buf,
            &grass_tex,
        );
        let outline_bg = device.create_bind_group(&wgpu::BindGroupDescriptor {
            label: Some("outline_bg"),
            layout: &pipeline.outline_bind_group_layout,
            entries: &[wgpu::BindGroupEntry {
                binding: 0,
                resource: outline_buf.as_entire_binding(),
            }],
        });
        draw_pool.push(DrawSlot {
            model_buf,
            model_bg_white,
            model_bg_grass,
            outline_buf,
            outline_bg,
        });
    }

    let egui_ctx = egui::Context::default();
    let egui_state = egui_winit::State::new(
        egui_ctx.clone(),
        egui::ViewportId::ROOT,
        window.as_ref(),
        Some(window.scale_factor() as f32),
        None,
        Some(2048),
    );
    let egui_renderer = egui_wgpu::Renderer::new(&device, format, None, 1, false);

    GpuState {
        window,
        surface,
        device,
        queue,
        config,
        pipeline,
        egui_ctx,
        egui_state,
        egui_renderer,
        _grass_tex: grass_tex,
        terrain_mesh,
        terrain_center: Vec3::new(OAKHAVEN_WORLD_X, 0.0, OAKHAVEN_WORLD_Z),
        humanoids,
        mounts,
        props,
        pillar_mesh,
        ribbon_vb,
        draw_pool,
    }
}

struct App {
    state: GameState,
    audio_out: AudioOutputHandle,
    gpu: Rc<RefCell<Option<GpuState>>>,
    #[cfg(target_arch = "wasm32")]
    web_audio_queue: Rc<RefCell<Vec<WebAudioAsset>>>,
    init_started: bool,
    keys: HashSet<KeyCode>,
    right_mouse_down: bool,
    last_mouse_pos: Option<(f64, f64)>,
    clock: FrameClock,
    pending_attack: bool,
    pending_heavy: bool,
    pending_parry: bool,
    pending_dodge: bool,
    pending_interact: bool,
    pending_potion: bool,
    smoke_frames_left: Option<u32>,
}

impl App {
    fn new(smoke_frames_left: Option<u32>) -> Self {
        #[allow(unused_mut)]
        let mut state = GameState::new_headless();
        #[cfg(not(target_arch = "wasm32"))]
        state.load_real_audio_assets(".");
        let audio_out = AudioOutputHandle::start(state.mixer.clone());
        #[cfg(target_arch = "wasm32")]
        let web_audio_queue: Rc<RefCell<Vec<WebAudioAsset>>> = Rc::new(RefCell::new(Vec::new()));
        #[cfg(target_arch = "wasm32")]
        {
            use embercrest_audio::manifest::MusicTrackId;
            let q = Rc::clone(&web_audio_queue);
            wasm_bindgen_futures::spawn_local(async move {
                async fn fetch_bytes(url: &str) -> Option<Vec<u8>> {
                    use wasm_bindgen::JsCast;
                    use wasm_bindgen_futures::JsFuture;
                    let win = web_sys::window()?;
                    let resp_val = JsFuture::from(win.fetch_with_str(url)).await.ok()?;
                    let resp: web_sys::Response = resp_val.dyn_into().ok()?;
                    if !resp.ok() {
                        return None;
                    }
                    let buf_val = JsFuture::from(resp.array_buffer().ok()?).await.ok()?;
                    Some(js_sys::Uint8Array::new(&buf_val).to_vec())
                }
                for track in MusicTrackId::ALL {
                    let url = format!("./{}", track.rel_path());
                    if let Some(bytes) = fetch_bytes(&url).await {
                        q.borrow_mut().push(WebAudioAsset::Music(track, bytes));
                    }
                }
                if let (Some(ogg), Some(csv_bytes)) = (
                    fetch_bytes("./assets/audio/sfx/9weapons_36takes.ogg").await,
                    fetch_bytes("./assets/audio/sfx/9weapons_36takes_cuesheet.csv").await,
                ) {
                    if let Ok(csv_text) = String::from_utf8(csv_bytes) {
                        q.borrow_mut().push(WebAudioAsset::WeaponAtlas(ogg, csv_text));
                    }
                }
            });
        }
        Self {
            state,
            audio_out,
            gpu: Rc::new(RefCell::new(None)),
            #[cfg(target_arch = "wasm32")]
            web_audio_queue,
            init_started: false,
            keys: HashSet::new(),
            right_mouse_down: false,
            last_mouse_pos: None,
            clock: FrameClock::new(),
            pending_attack: false,
            pending_heavy: false,
            pending_parry: false,
            pending_dodge: false,
            pending_interact: false,
            pending_potion: false,
            smoke_frames_left,
        }
    }

    fn build_inputs(&mut self) -> (PlayerInputFrame, CombatInput) {
        let mut mx = 0.0f32;
        let mut mz = 0.0f32;
        if self.keys.contains(&KeyCode::KeyA) {
            mx -= 1.0;
        }
        if self.keys.contains(&KeyCode::KeyD) {
            mx += 1.0;
        }
        if self.keys.contains(&KeyCode::KeyW) {
            mz += 1.0;
        }
        if self.keys.contains(&KeyCode::KeyS) {
            mz -= 1.0;
        }
        let mut bits = ActionBits::NONE;
        if self.pending_attack {
            bits |= ActionBits::ATTACK;
        }
        if self.pending_heavy {
            bits |= ActionBits::HEAVY;
        }
        if self.pending_dodge {
            bits |= ActionBits::DODGE;
        }
        if self.pending_interact {
            bits |= ActionBits::INTERACT;
        }
        if self.pending_potion {
            bits |= ActionBits::FLASK;
        }
        if self.keys.contains(&KeyCode::Space) {
            bits |= ActionBits::FLY_UP;
        }
        if self.keys.contains(&KeyCode::ControlLeft) {
            bits |= ActionBits::FLY_DOWN;
        }
        if self.right_mouse_down {
            bits |= ActionBits::BLOCK;
        }
        let frame = PlayerInputFrame {
            tick: self.state.tick,
            slot_index: 0,
            class_id: self.state.selected_class as u8,
            move_x: PlayerInputFrame::quantize_axis(mx),
            move_z: PlayerInputFrame::quantize_axis(mz),
            aim_yaw_deg10: PlayerInputFrame::quantize_angle_deg10(self.state.camera.yaw()),
            aim_pitch_deg10: PlayerInputFrame::quantize_angle_deg10(self.state.camera.pitch()),
            action_bits: bits.bits(),
            state_checksum: 0,
        };
        let combat_in = CombatInput {
            light_attack_pressed: self.pending_attack,
            heavy_attack_pressed: self.pending_heavy,
            block_held: self.right_mouse_down,
            parry_tap_pressed: self.pending_parry,
            skill_pressed: [
                self.keys.contains(&KeyCode::Digit1),
                self.keys.contains(&KeyCode::Digit2),
                self.keys.contains(&KeyCode::Digit3),
                self.keys.contains(&KeyCode::Digit4),
            ],
        };
        self.pending_attack = false;
        self.pending_heavy = false;
        self.pending_parry = false;
        self.pending_dodge = false;
        self.pending_interact = false;
        self.pending_potion = false;
        (frame, combat_in)
    }

    fn apply_hud_actions(&mut self, actions: HudActions) {
        if let Some(cls) = actions.begin_class {
            self.audio_out.unlock();
            self.state.select_class_and_begin(cls);
        }
        if actions.toggle_ai {
            self.state.toggle_ai_party();
        }
        if actions.toggle_raiders {
            self.state.toggle_training_raiders();
        }
        if actions.toggle_horse {
            self.state.toggle_horse_mount();
        }
        if actions.toggle_drake {
            self.state.toggle_drake_mount();
        }
        if actions.drink_potion {
            self.state.drink_potion();
        }
        if let Some(wid) = actions.equip_weapon {
            self.state.equip_weapon(wid);
        }
        if let Some(tier) = actions.apply_graphics_tier {
            if let Some(gpu) = self.gpu.borrow_mut().as_mut() {
                gpu.pipeline.apply_graphics_tier(&gpu.device, tier);
            }
        }
        if actions.trigger_quick_save {
            match self.state.quick_save_json() {
                Ok(json) => match save_string(default_save_slot(), &json) {
                    Ok(()) => self.state.push_toast("Quick saved!", 2.0),
                    Err(e) => self.state.push_toast(e, 2.6),
                },
                Err(e) => self.state.push_toast(e, 2.6),
            }
        }
        if actions.trigger_quick_load {
            match load_string(default_save_slot()) {
                Ok(json) => {
                    if let Err(e) = self.state.quick_load_json(&json) {
                        self.state.push_toast(e, 2.6);
                    }
                }
                Err(e) => self.state.push_toast(e, 2.4),
            }
        }
        if actions.trigger_update_check {
            self.state.updater.begin_check();
            self.state
                .updater
                .apply_check_result(Some(self.state.updater.installed_version().to_string()));
            self.state.push_toast("Up to date!", 2.2);
        }
    }

    fn render_frame(&mut self, event_loop: &ActiveEventLoop) {
        let dt = self.clock.tick_dt();
        self.state.fps_estimate = self.state.fps_estimate * 0.9 + (1.0 / dt) * 0.1;

        let (frame_in, combat_in) = self.build_inputs();
        self.state.step(&frame_in, &combat_in, dt);

        #[cfg(target_arch = "wasm32")]
        {
            let loaded: Vec<WebAudioAsset> = self.web_audio_queue.borrow_mut().drain(..).collect();
            for item in loaded {
                match item {
                    WebAudioAsset::Music(track, bytes) => {
                        if self.state.audio.load_music_ogg_bytes(track, &bytes).is_ok()
                            && self.state.audio.active_music() == track
                        {
                            self.state
                                .audio
                                .set_music_track(track, &mut self.state.mixer);
                        }
                    }
                    WebAudioAsset::WeaponAtlas(ogg, csv_text) => {
                        let _ = self.state.audio.load_weapon_atlas_bytes(&ogg, &csv_text);
                    }
                }
            }
        }

        let mut hud_actions = HudActions::default();
        {
            let mut gpu_ref = self.gpu.borrow_mut();
            let Some(gpu) = gpu_ref.as_mut() else {
                return;
            };
            #[cfg(target_arch = "wasm32")]
            {
                let (vw, vh) = web_viewport_size();
                if gpu.config.width != vw || gpu.config.height != vh {
                    gpu.config.width = vw;
                    gpu.config.height = vh;
                    gpu.surface.configure(&gpu.device, &gpu.config);
                    gpu.pipeline.resize(&gpu.device, (vw, vh));
                }
            }
            let w = gpu.config.width.max(1);
            let h = gpu.config.height.max(1);
            let aspect = w as f32 / h as f32;

            let leader_pos = self.state.party.slots()[0].pos;
            if dist_2d(leader_pos.x, leader_pos.z, gpu.terrain_center.x, gpu.terrain_center.z)
                > 24.0
            {
                let patch = build_terrain_patch(&self.state);
                gpu.terrain_mesh = ShaderPipeline::upload_mesh(&gpu.device, &gpu.queue, &patch);
                gpu.terrain_center = leader_pos;
            }
            let cam = self.state.camera.camera();
            let view_proj = cam.view_proj(aspect, 0.2, 650.0);
            let sun_dir = Vec3::new(SUN_DIR_X, SUN_DIR_Y, SUN_DIR_Z).normalize();
            let light_pos = leader_pos + sun_dir * 60.0;
            let light_view = Mat4::look_at_rh(light_pos, leader_pos, Vec3::Y);
            let light_proj = Mat4::orthographic_rh(
                -SHADOW_ORTHO_HALF,
                SHADOW_ORTHO_HALF,
                -SHADOW_ORTHO_HALF,
                SHADOW_ORTHO_HALF,
                5.0,
                160.0,
            );
            let light_vp = light_proj * light_view;
            // Anchor Oakhaven campfire at fixed world coordinates (never moves with player).
            let fire_y = self
                .state
                .world
                .sample_height(OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z + 1.5);
            let fire_base = Vec3::new(OAKHAVEN_WORLD_X, fire_y, OAKHAVEN_WORLD_Z + 1.5);
            let t_sec = self.state.elapsed_sec;
            let flicker = 0.88 + (t_sec * 11.3).sin() * 0.08 + (t_sec * 17.7).cos() * 0.06;
            let lights = [PointLight {
                position: fire_base + Vec3::Y * 0.85,
                color: Vec3::new(1.0 * flicker, 0.58 * flicker, 0.22 * flicker),
                radius: 18.0 * flicker,
            }];

            let frame_u =
                gpu.pipeline
                    .build_frame_uniforms(view_proj, light_vp, cam.position, sun_dir, &lights);
            let sky_u = SkyUniforms {
                horizon_color: if self.state.screen == AppScreen::CampfireSelect {
                    [0.92, 0.56, 0.34, 1.0]
                } else {
                    [0.92, 0.88, 0.78, 1.0]
                },
                zenith_color: if self.state.screen == AppScreen::CampfireSelect {
                    [0.18, 0.22, 0.42, 1.0]
                } else {
                    [0.32, 0.56, 0.88, 1.0]
                },
                params: [sun_dir.x, sun_dir.y, sun_dir.z, 1.0],
            };
            let post_u = PostUniforms {
                resolution: [w as f32, h as f32, 1.0 / w as f32, 1.0 / h as f32],
                params: [
                    if self.state.hud.fxaa_enabled { 1.0 } else { 0.0 },
                    if self.state.hud.bloom_enabled {
                        gpu.pipeline.quality().bloom_intensity
                    } else {
                        0.0
                    },
                    0.0,
                    0.0,
                ],
            };
            gpu.queue
                .write_buffer(&gpu.pipeline.frame_buffer, 0, bytemuck::bytes_of(&frame_u));
            gpu.queue
                .write_buffer(&gpu.pipeline.sky_buffer, 0, bytemuck::bytes_of(&sky_u));
            gpu.queue
                .write_buffer(&gpu.pipeline.post_buffer, 0, bytemuck::bytes_of(&post_u));

            let outlines = self.state.hud.outlines_enabled;
            let mut cmds: Vec<DrawCmd<'_>> = Vec::with_capacity(DRAW_POOL_CAP);
            cmds.push(DrawCmd {
                mesh: &gpu.terrain_mesh,
                model: Mat4::IDENTITY,
                tint: [1.0, 1.0, 1.0, 1.0],
                emissive: 0.0,
                outline: false,
                use_grass_tex: true,
            });
            // Animated log-pit campfire at fixed Oakhaven world position.
            for s in 0..8 {
                let ang = s as f32 * std::f32::consts::TAU / 8.0;
                let sp = fire_base + Vec3::new(ang.cos() * 0.72, 0.10, ang.sin() * 0.72);
                cmds.push(DrawCmd {
                    mesh: &gpu.props.firepit_stone,
                    model: mat4_from_pos_yaw_scale(sp, ang, Vec3::ONE),
                    tint: [0.46, 0.44, 0.48, 1.0],
                    emissive: 0.0,
                    outline: outlines,
                    use_grass_tex: false,
                });
            }
            for l in 0..4 {
                let yaw = l as f32 * std::f32::consts::FRAC_PI_2 + 0.35;
                let rot = Quat::from_rotation_y(yaw) * Quat::from_rotation_z(1.22);
                let lp = fire_base + Vec3::new(yaw.cos() * 0.18, 0.18, yaw.sin() * 0.18);
                cmds.push(DrawCmd {
                    mesh: &gpu.props.charred_log,
                    model: mat4_from_pos_quat_scale(lp, rot, Vec3::ONE),
                    tint: [0.28, 0.18, 0.12, 1.0],
                    emissive: 0.0,
                    outline: outlines,
                    use_grass_tex: false,
                });
            }
            let flame_specs = [
                (Vec3::new(0.0, 0.22, 0.0), 1.15, [1.0, 0.82, 0.28, 1.0], 1.35, 1.0),
                (Vec3::new(0.16, 0.20, 0.08), 0.78, [1.0, 0.50, 0.14, 1.0], 1.15, 1.7),
                (Vec3::new(-0.15, 0.20, -0.06), 0.72, [1.0, 0.42, 0.10, 1.0], 1.10, 2.3),
            ];
            for (off, sc, tint, em, phase) in flame_specs {
                let sy = sc * (0.86 + (t_sec * (8.5 + phase)).sin() * 0.18);
                let sxz = sc * (0.94 + (t_sec * (6.2 + phase)).cos() * 0.08);
                let sway = (t_sec * (5.4 + phase)).sin() * 0.09;
                cmds.push(DrawCmd {
                    mesh: &gpu.props.flame_tongue,
                    model: mat4_from_pos_yaw_scale(fire_base + off, sway, Vec3::new(sxz, sy, sxz)),
                    tint,
                    emissive: em,
                    outline: false,
                    use_grass_tex: false,
                });
            }
            for e in 0..6 {
                let cycle = (t_sec * 0.9 + e as f32 * 0.37) % 1.0;
                let ang = e as f32 * 1.1 + t_sec * 1.4;
                let r = 0.12 + cycle * 0.28;
                let ep = fire_base + Vec3::new(ang.cos() * r, 0.55 + cycle * 1.65, ang.sin() * r);
                let es = (1.0 - cycle) * 0.95;
                cmds.push(DrawCmd {
                    mesh: &gpu.props.ember_spark,
                    model: mat4_from_pos_yaw_scale(ep, 0.0, Vec3::splat(es.max(0.15))),
                    tint: [1.0, 0.72, 0.24, 1.0],
                    emissive: 1.5,
                    outline: false,
                    use_grass_tex: false,
                });
            }

            // Articulated 19-bone party heroes (all 6 classes).
            for (i, slot) in self.state.party.slots().iter().enumerate() {
                if slot.mode == PartySlotMode::Open {
                    continue;
                }
                let cls = if i == 0 && self.state.screen == AppScreen::CampfireSelect {
                    self.state.selected_class
                } else {
                    slot.class_id
                };
                push_hero_rig(
                    &mut cmds,
                    &gpu.humanoids,
                    self.state.hero_rigs[i].world_matrices(),
                    cls,
                    outlines,
                );
            }

            // Articulated 23-bone Warhorse or 37-bone Sky-Drake mount.
            match self.state.mounts.active_mount() {
                ActiveMount::Horse => push_horse_rig(
                    &mut cmds,
                    &gpu.mounts,
                    self.state.mounts.horse_rig.world_matrices(),
                    outlines,
                ),
                ActiveMount::SkyDrake => push_drake_rig(
                    &mut cmds,
                    &gpu.mounts,
                    self.state.mounts.drake_rig.world_matrices(),
                    outlines,
                ),
                ActiveMount::None => {}
            }

            // Nearby Ashfang enemies (all 6 tier silhouettes).
            for r in self.state.combat.raiders().iter().take(12) {
                if r.state == EnemyState::Dead
                    || dist_2d(leader_pos.x, leader_pos.z, r.pos.x, r.pos.z) > 70.0
                {
                    continue;
                }
                let sc = if r.tier == AshfangTier::WarlordMalakor {
                    1.55
                } else {
                    1.08
                };
                let body_tint = match r.tier {
                    AshfangTier::WarlordMalakor => [0.22, 0.16, 0.20, 1.0],
                    AshfangTier::HexPyreCultist => [0.46, 0.14, 0.26, 1.0],
                    AshfangTier::IronhideShieldBrute => [0.38, 0.40, 0.44, 1.0],
                    _ => [0.36, 0.26, 0.22, 1.0],
                };
                cmds.push(DrawCmd {
                    mesh: &gpu.humanoids.torso,
                    model: mat4_from_pos_yaw_scale(r.pos + Vec3::Y * (0.55 * sc), r.yaw, Vec3::splat(sc)),
                    tint: body_tint,
                    emissive: 0.0,
                    outline: outlines,
                    use_grass_tex: false,
                });
                cmds.push(DrawCmd {
                    mesh: &gpu.humanoids.head,
                    model: mat4_from_pos_yaw_scale(r.pos + Vec3::Y * (1.16 * sc), r.yaw, Vec3::splat(sc)),
                    tint: [0.84, 0.66, 0.54, 1.0],
                    emissive: 0.0,
                    outline: outlines,
                    use_grass_tex: false,
                });
                if r.tier == AshfangTier::IronhideShieldBrute {
                    cmds.push(DrawCmd {
                        mesh: &gpu.humanoids.tower_shield,
                        model: mat4_from_pos_yaw_scale(
                            r.pos + Vec3::new(-0.45, 0.65, 0.35),
                            r.yaw,
                            Vec3::ONE,
                        ),
                        tint: [0.32, 0.34, 0.38, 1.0],
                        emissive: 0.0,
                        outline: outlines,
                        use_grass_tex: false,
                    });
                } else if r.tier == AshfangTier::WarlordMalakor {
                    cmds.push(DrawCmd {
                        mesh: &gpu.humanoids.malakor_horn,
                        model: mat4_from_pos_yaw_scale(
                            r.pos + Vec3::Y * (1.52 * sc),
                            r.yaw,
                            Vec3::splat(1.2),
                        ),
                        tint: [0.95, 0.36, 0.14, 1.0],
                        emissive: 0.6,
                        outline: outlines,
                        use_grass_tex: false,
                    });
                }
            }

            // Nearby village quest-giving NPCs (all 6 archetypes).
            for npc in self.state.npcs.npcs().iter().take(16) {
                if dist_2d(leader_pos.x, leader_pos.z, npc.pos.x, npc.pos.z) > 65.0 {
                    continue;
                }
                let robe = match npc.archetype {
                    NpcArchetype::VillageElder => [0.38, 0.52, 0.36, 1.0],
                    NpcArchetype::StoutBlacksmith => [0.48, 0.32, 0.22, 1.0],
                    NpcArchetype::WayfinderScout => [0.34, 0.56, 0.34, 1.0],
                    NpcArchetype::MeadowHerbalist => [0.44, 0.66, 0.42, 1.0],
                    NpcArchetype::TownGuildmaster => [0.64, 0.22, 0.26, 1.0],
                    NpcArchetype::SkyCragDragonKeeper => [0.32, 0.44, 0.54, 1.0],
                };
                cmds.push(DrawCmd {
                    mesh: &gpu.humanoids.torso,
                    model: mat4_from_pos_yaw_scale(npc.pos + Vec3::Y * 0.56, npc.yaw, Vec3::ONE),
                    tint: robe,
                    emissive: 0.0,
                    outline: outlines,
                    use_grass_tex: false,
                });
                cmds.push(DrawCmd {
                    mesh: &gpu.humanoids.head,
                    model: mat4_from_pos_yaw_scale(npc.pos + Vec3::Y * 1.16, npc.yaw, Vec3::ONE),
                    tint: [0.96, 0.84, 0.72, 1.0],
                    emissive: 0.0,
                    outline: outlines,
                    use_grass_tex: false,
                });
            }

            // Fixed world-anchored Oakhaven ruin pillars (never follow player).
            for offset in [Vec3::new(-4.5, 0.0, -5.0), Vec3::new(4.8, 0.0, -5.6)] {
                let px = OAKHAVEN_WORLD_X + offset.x;
                let pz = OAKHAVEN_WORLD_Z + offset.z;
                let py = self.state.world.sample_height(px, pz);
                cmds.push(DrawCmd {
                    mesh: &gpu.pillar_mesh,
                    model: mat4_from_pos_yaw_scale(Vec3::new(px, py + 1.1, pz), 0.3, Vec3::ONE),
                    tint: [0.95, 0.90, 0.82, 1.0],
                    emissive: 0.0,
                    outline: outlines,
                    use_grass_tex: false,
                });
            }

            // Real nearby settlement buildings (within 180m).
            for s in self.state.settlements.settlements() {
                if dist_2d(leader_pos.x, leader_pos.z, s.center.x, s.center.z) > 180.0 + s.radius {
                    continue;
                }
                for b in &s.buildings {
                    if dist_2d(leader_pos.x, leader_pos.z, b.pos.x, b.pos.z) > 120.0 {
                        continue;
                    }
                    let sc = Vec3::splat(b.scale.max(0.5));
                    match b.kind {
                        BuildingKind::Cottage
                        | BuildingKind::Longhouse
                        | BuildingKind::BlacksmithForge
                        | BuildingKind::GuildHall
                        | BuildingKind::Stables => {
                            cmds.push(DrawCmd {
                                mesh: &gpu.props.cottage_wall,
                                model: mat4_from_pos_yaw_scale(b.pos + Vec3::Y * 1.4, b.yaw, sc),
                                tint: [0.88, 0.82, 0.72, 1.0],
                                emissive: 0.0,
                                outline: outlines,
                                use_grass_tex: false,
                            });
                            cmds.push(DrawCmd {
                                mesh: &gpu.props.cottage_roof,
                                model: mat4_from_pos_yaw_scale(b.pos + Vec3::Y * 2.7, b.yaw, sc),
                                tint: [0.68, 0.42, 0.24, 1.0],
                                emissive: 0.0,
                                outline: outlines,
                                use_grass_tex: false,
                            });
                        }
                        BuildingKind::Watchtower | BuildingKind::Gatehouse => {
                            cmds.push(DrawCmd {
                                mesh: &gpu.props.watchtower,
                                model: mat4_from_pos_yaw_scale(b.pos + Vec3::Y * 3.1, b.yaw, sc),
                                tint: [0.58, 0.50, 0.42, 1.0],
                                emissive: 0.0,
                                outline: outlines,
                                use_grass_tex: false,
                            });
                        }
                        _ => {}
                    }
                }
            }

            // Real nearby enemy camp props (within 150m).
            for c in self.state.camps.camps() {
                if dist_2d(leader_pos.x, leader_pos.z, c.center.x, c.center.z) > 150.0 + c.radius {
                    continue;
                }
                for b in c.props.iter().take(24) {
                    if dist_2d(leader_pos.x, leader_pos.z, b.pos.x, b.pos.z) > 110.0 {
                        continue;
                    }
                    let sc = Vec3::splat(b.scale.max(0.5));
                    match b.kind {
                        BuildingKind::WarTent => {
                            cmds.push(DrawCmd {
                                mesh: &gpu.props.war_tent,
                                model: mat4_from_pos_yaw_scale(b.pos, b.yaw, sc),
                                tint: [0.58, 0.20, 0.18, 1.0],
                                emissive: 0.0,
                                outline: outlines,
                                use_grass_tex: false,
                            });
                        }
                        BuildingKind::PalisadeWall | BuildingKind::SpikedBarricade => {
                            cmds.push(DrawCmd {
                                mesh: &gpu.props.palisade_post,
                                model: mat4_from_pos_yaw_scale(b.pos, b.yaw, sc),
                                tint: [0.40, 0.28, 0.18, 1.0],
                                emissive: 0.0,
                                outline: outlines,
                                use_grass_tex: false,
                            });
                        }
                        BuildingKind::ObsidianTower | BuildingKind::ObsidianWall => {
                            cmds.push(DrawCmd {
                                mesh: &gpu.props.watchtower,
                                model: mat4_from_pos_yaw_scale(b.pos + Vec3::Y * 3.1, b.yaw, sc),
                                tint: [0.22, 0.18, 0.24, 1.0],
                                emissive: 0.0,
                                outline: outlines,
                                use_grass_tex: false,
                            });
                        }
                        _ => {}
                    }
                }
            }

            // Deterministic stylized chibi trees scattered in nearby chunks.
            let cell = 22i32;
            let cx = (leader_pos.x / cell as f32).floor() as i32;
            let cz = (leader_pos.z / cell as f32).floor() as i32;
            for dz in -3..=3 {
                for dx in -3..=3 {
                    let gx = cx + dx;
                    let gz = cz + dz;
                    let h = ((gx.wrapping_mul(738_560_93)) ^ (gz.wrapping_mul(193_496_63))) as u32;
                    if !h.is_multiple_of(3) {
                        continue;
                    }
                    let tx = gx as f32 * cell as f32 + ((h & 0xFF) as f32 / 255.0 - 0.5) * 12.0;
                    let tz =
                        gz as f32 * cell as f32 + (((h >> 8) & 0xFF) as f32 / 255.0 - 0.5) * 12.0;
                    if dist_2d(tx, tz, OAKHAVEN_WORLD_X, OAKHAVEN_WORLD_Z) < 16.0 {
                        continue;
                    }
                    let (rw, _) = self.state.world.sample_road_weight(tx, tz);
                    if rw > 0.2 {
                        continue;
                    }
                    let ty = self.state.world.sample_height(tx, tz);
                    let sc = 0.85 + (((h >> 16) & 0xFF) as f32 / 255.0) * 0.55;
                    cmds.push(DrawCmd {
                        mesh: &gpu.props.tree_trunk,
                        model: mat4_from_pos_yaw_scale(Vec3::new(tx, ty, tz), 0.0, Vec3::splat(sc)),
                        tint: [0.44, 0.28, 0.18, 1.0],
                        emissive: 0.0,
                        outline: false,
                        use_grass_tex: false,
                    });
                    cmds.push(DrawCmd {
                        mesh: &gpu.props.tree_canopy,
                        model: mat4_from_pos_yaw_scale(
                            Vec3::new(tx, ty + 1.55 * sc, tz),
                            0.0,
                            Vec3::splat(sc),
                        ),
                        tint: [0.24, 0.54, 0.26, 1.0],
                        emissive: 0.0,
                        outline: false,
                        use_grass_tex: false,
                    });
                }
            }

            let draw_count = cmds.len().min(DRAW_POOL_CAP);
            for (i, cmd) in cmds.iter().take(draw_count).enumerate() {
                let slot = &gpu.draw_pool[i];
                let mu = ModelUniforms {
                    model: cmd.model.to_cols_array_2d(),
                    tint: cmd.tint,
                    mat_override: [0.0, 0.0, cmd.emissive, 0.0],
                };
                let ou = OutlineUniforms {
                    model: cmd.model.to_cols_array_2d(),
                    ink_color: [
                        INK_R as f32 / 255.0,
                        INK_G as f32 / 255.0,
                        INK_B as f32 / 255.0,
                        1.0,
                    ],
                    params: [DEFAULT_OUTLINE_WIDTH, 0.0, 0.0, 0.0],
                };
                gpu.queue
                    .write_buffer(&slot.model_buf, 0, bytemuck::bytes_of(&mu));
                gpu.queue
                    .write_buffer(&slot.outline_buf, 0, bytemuck::bytes_of(&ou));
            }

            let mut ribbon_verts: Vec<RibbonGpuVertex> = Vec::new();
            collect_ribbon_verts(&self.state.mounts.wing_trail_l, &mut ribbon_verts);
            collect_ribbon_verts(&self.state.mounts.wing_trail_r, &mut ribbon_verts);
            if !ribbon_verts.is_empty() {
                gpu.queue
                    .write_buffer(&gpu.ribbon_vb, 0, bytemuck::cast_slice(&ribbon_verts));
            }

            let surface_tex = match gpu.surface.get_current_texture() {
                Ok(t) => t,
                Err(wgpu::SurfaceError::Lost | wgpu::SurfaceError::Outdated) => {
                    gpu.surface.configure(&gpu.device, &gpu.config);
                    return;
                }
                Err(_) => return,
            };
            let surface_view = surface_tex
                .texture
                .create_view(&wgpu::TextureViewDescriptor::default());

            let mut encoder = gpu
                .device
                .create_command_encoder(&wgpu::CommandEncoderDescriptor {
                    label: Some("frame_encoder"),
                });

            {
                let mut sp = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                    label: Some("shadow_pass"),
                    color_attachments: &[],
                    depth_stencil_attachment: Some(wgpu::RenderPassDepthStencilAttachment {
                        view: &gpu.pipeline.shadow_view,
                        depth_ops: Some(wgpu::Operations {
                            load: wgpu::LoadOp::Clear(1.0),
                            store: wgpu::StoreOp::Store,
                        }),
                        stencil_ops: None,
                    }),
                    timestamp_writes: None,
                    occlusion_query_set: None,
                });
                sp.set_pipeline(&gpu.pipeline.shadow_pipeline);
                sp.set_bind_group(0, &gpu.pipeline.shadow_frame_bind_group, &[]);
                for (i, cmd) in cmds.iter().take(draw_count).enumerate() {
                    let slot = &gpu.draw_pool[i];
                    let mbg = if cmd.use_grass_tex {
                        &slot.model_bg_grass
                    } else {
                        &slot.model_bg_white
                    };
                    sp.set_bind_group(1, mbg, &[]);
                    sp.set_vertex_buffer(0, cmd.mesh.vertex_buffer.slice(..));
                    sp.set_index_buffer(cmd.mesh.index_buffer.slice(..), wgpu::IndexFormat::Uint32);
                    sp.draw_indexed(0..cmd.mesh.index_count, 0, 0..1);
                }
            }

            {
                let mut cp = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                    label: Some("scene_pass"),
                    color_attachments: &[Some(wgpu::RenderPassColorAttachment {
                        view: &gpu.pipeline.scene_color_view,
                        resolve_target: None,
                        ops: wgpu::Operations {
                            load: wgpu::LoadOp::Clear(wgpu::Color {
                                r: 0.36,
                                g: 0.54,
                                b: 0.80,
                                a: 1.0,
                            }),
                            store: wgpu::StoreOp::Store,
                        },
                    })],
                    depth_stencil_attachment: Some(wgpu::RenderPassDepthStencilAttachment {
                        view: &gpu.pipeline.scene_depth_view,
                        depth_ops: Some(wgpu::Operations {
                            load: wgpu::LoadOp::Clear(1.0),
                            store: wgpu::StoreOp::Store,
                        }),
                        stencil_ops: None,
                    }),
                    timestamp_writes: None,
                    occlusion_query_set: None,
                });
                cp.set_pipeline(&gpu.pipeline.sky_pipeline);
                cp.set_bind_group(0, &gpu.pipeline.sky_bind_group, &[]);
                cp.draw(0..3, 0..1);

                cp.set_pipeline(&gpu.pipeline.cel_pipeline);
                cp.set_bind_group(0, &gpu.pipeline.frame_bind_group, &[]);
                for (i, cmd) in cmds.iter().take(draw_count).enumerate() {
                    let slot = &gpu.draw_pool[i];
                    let mbg = if cmd.use_grass_tex {
                        &slot.model_bg_grass
                    } else {
                        &slot.model_bg_white
                    };
                    cp.set_bind_group(1, mbg, &[]);
                    cp.set_vertex_buffer(0, cmd.mesh.vertex_buffer.slice(..));
                    cp.set_index_buffer(cmd.mesh.index_buffer.slice(..), wgpu::IndexFormat::Uint32);
                    cp.draw_indexed(0..cmd.mesh.index_count, 0, 0..1);
                }

                cp.set_pipeline(&gpu.pipeline.outline_pipeline);
                cp.set_bind_group(0, &gpu.pipeline.frame_bind_group, &[]);
                for (i, cmd) in cmds.iter().take(draw_count).enumerate() {
                    if !cmd.outline {
                        continue;
                    }
                    cp.set_bind_group(1, &gpu.draw_pool[i].outline_bg, &[]);
                    cp.set_vertex_buffer(0, cmd.mesh.vertex_buffer.slice(..));
                    cp.set_index_buffer(cmd.mesh.index_buffer.slice(..), wgpu::IndexFormat::Uint32);
                    cp.draw_indexed(0..cmd.mesh.index_count, 0, 0..1);
                }

                if ribbon_verts.len() >= 4 {
                    cp.set_pipeline(&gpu.pipeline.ribbon_pipeline);
                    cp.set_bind_group(0, &gpu.pipeline.frame_bind_group, &[]);
                    cp.set_vertex_buffer(0, gpu.ribbon_vb.slice(..));
                    cp.draw(0..ribbon_verts.len() as u32, 0..1);
                }
            }

            {
                let mut pp = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                    label: Some("post_pass"),
                    color_attachments: &[Some(wgpu::RenderPassColorAttachment {
                        view: &surface_view,
                        resolve_target: None,
                        ops: wgpu::Operations {
                            load: wgpu::LoadOp::Clear(wgpu::Color::BLACK),
                            store: wgpu::StoreOp::Store,
                        },
                    })],
                    depth_stencil_attachment: None,
                    timestamp_writes: None,
                    occlusion_query_set: None,
                });
                pp.set_pipeline(&gpu.pipeline.post_pipeline);
                pp.set_bind_group(0, &gpu.pipeline.post_bind_group, &[]);
                pp.draw(0..3, 0..1);
            }

            let raw_input = gpu.egui_state.take_egui_input(gpu.window.as_ref());
            let full_output = gpu.egui_ctx.run(raw_input, |ctx| {
                hud_actions = draw_hud(ctx, &mut self.state);
            });
            gpu.egui_state
                .handle_platform_output(gpu.window.as_ref(), full_output.platform_output);
            let clipped = gpu
                .egui_ctx
                .tessellate(full_output.shapes, full_output.pixels_per_point);
            for (id, delta) in &full_output.textures_delta.set {
                gpu.egui_renderer
                    .update_texture(&gpu.device, &gpu.queue, *id, delta);
            }
            let screen_desc = egui_wgpu::ScreenDescriptor {
                size_in_pixels: [w, h],
                pixels_per_point: gpu.window.scale_factor() as f32,
            };
            gpu.egui_renderer
                .update_buffers(&gpu.device, &gpu.queue, &mut encoder, &clipped, &screen_desc);
            {
                let rpass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                    label: Some("egui_pass"),
                    color_attachments: &[Some(wgpu::RenderPassColorAttachment {
                        view: &surface_view,
                        resolve_target: None,
                        ops: wgpu::Operations {
                            load: wgpu::LoadOp::Load,
                            store: wgpu::StoreOp::Store,
                        },
                    })],
                    depth_stencil_attachment: None,
                    timestamp_writes: None,
                    occlusion_query_set: None,
                });
                let mut static_pass = rpass.forget_lifetime();
                gpu.egui_renderer
                    .render(&mut static_pass, &clipped, &screen_desc);
            }
            for id in &full_output.textures_delta.free {
                gpu.egui_renderer.free_texture(id);
            }

            gpu.queue.submit(Some(encoder.finish()));
            surface_tex.present();
        }

        self.apply_hud_actions(hud_actions);

        if let Some(left) = &mut self.smoke_frames_left {
            if *left <= 1 {
                event_loop.exit();
            } else {
                *left -= 1;
            }
        }
    }
}

impl ApplicationHandler for App {
    fn resumed(&mut self, event_loop: &ActiveEventLoop) {
        if self.init_started {
            return;
        }
        self.init_started = true;

        #[allow(unused_mut)]
        let mut attrs = Window::default_attributes().with_title(APP_TITLE);

        #[cfg(not(target_arch = "wasm32"))]
        {
            attrs = attrs.with_inner_size(LogicalSize::new(1280.0, 720.0));
        }

        #[cfg(target_arch = "wasm32")]
        {
            use wasm_bindgen::JsCast;
            use winit::platform::web::WindowAttributesExtWebSys;
            let (vw, vh) = web_viewport_size();
            if let Some(canvas) = web_sys::window()
                .and_then(|w| w.document())
                .and_then(|d| d.get_element_by_id("embercrest-canvas"))
                .and_then(|e| e.dyn_into::<web_sys::HtmlCanvasElement>().ok())
            {
                canvas.set_width(vw);
                canvas.set_height(vh);
                attrs = attrs.with_canvas(Some(canvas));
            }
        }

        let window = Arc::new(
            event_loop
                .create_window(attrs)
                .expect("Failed to create window"),
        );
        let terrain_data = build_terrain_patch(&self.state);
        let tier = self.state.graphics_tier;

        #[cfg(not(target_arch = "wasm32"))]
        {
            let gpu = pollster::block_on(init_gpu_async(window, terrain_data, tier));
            *self.gpu.borrow_mut() = Some(gpu);
        }
        #[cfg(target_arch = "wasm32")]
        {
            let slot = Rc::clone(&self.gpu);
            wasm_bindgen_futures::spawn_local(async move {
                let gpu = init_gpu_async(window.clone(), terrain_data, tier).await;
                *slot.borrow_mut() = Some(gpu);
                window.request_redraw();
            });
        }
    }

    fn window_event(
        &mut self,
        event_loop: &ActiveEventLoop,
        _window_id: WindowId,
        event: WindowEvent,
    ) {
        let consumed = if let Some(gpu) = self.gpu.borrow_mut().as_mut() {
            gpu.egui_state
                .on_window_event(gpu.window.as_ref(), &event)
                .consumed
        } else {
            false
        };

        match event {
            WindowEvent::CloseRequested => event_loop.exit(),
            WindowEvent::Resized(new_size) => {
                if let Some(gpu) = self.gpu.borrow_mut().as_mut() {
                    #[cfg(target_arch = "wasm32")]
                    let (w, h) = web_viewport_size();
                    #[cfg(not(target_arch = "wasm32"))]
                    let (w, h) = (new_size.width.max(1), new_size.height.max(1));
                    #[cfg(target_arch = "wasm32")]
                    let _ = new_size;
                    gpu.config.width = w;
                    gpu.config.height = h;
                    gpu.surface.configure(&gpu.device, &gpu.config);
                    gpu.pipeline.resize(&gpu.device, (w, h));
                }
            }
            WindowEvent::KeyboardInput { event: key_ev, .. } if !consumed => {
                if let PhysicalKey::Code(code) = key_ev.physical_key {
                    if key_ev.state == ElementState::Pressed {
                        self.audio_out.unlock();
                        self.keys.insert(code);
                        match code {
                            KeyCode::Escape => {
                                self.state.hud.show_settings = !self.state.hud.show_settings;
                            }
                            KeyCode::KeyM => {
                                self.state.hud.show_map = !self.state.hud.show_map;
                            }
                            KeyCode::KeyJ => {
                                self.state.hud.show_journal = !self.state.hud.show_journal;
                            }
                            KeyCode::KeyK => {
                                self.state.hud.show_skills = !self.state.hud.show_skills;
                            }
                            KeyCode::F2 => {
                                self.state.toggle_ai_party();
                            }
                            KeyCode::F3 => {
                                self.state.toggle_training_raiders();
                            }
                            KeyCode::F5 => {
                                if let Ok(j) = self.state.quick_save_json() {
                                    let _ = save_string(default_save_slot(), &j);
                                    self.state.push_toast("Quick saved!", 2.0);
                                }
                            }
                            KeyCode::F6 => {
                                self.state.hud.show_diagnostics = !self.state.hud.show_diagnostics;
                            }
                            KeyCode::F7 => {
                                if let Ok(j) = load_string(default_save_slot()) {
                                    let _ = self.state.quick_load_json(&j);
                                }
                            }
                            KeyCode::F8 => {
                                let on = self.state.touch.toggle_manual_override();
                                self.state.push_toast(
                                    if on {
                                        "Touch HUD forced ON"
                                    } else {
                                        "Touch HUD auto"
                                    },
                                    2.0,
                                );
                            }
                            KeyCode::F9 => {
                                let m = self.state.toggle_mute();
                                self.state
                                    .push_toast(if m { "Audio Muted" } else { "Audio ON" }, 1.8);
                            }
                            KeyCode::KeyH => {
                                self.state.toggle_horse_mount();
                            }
                            KeyCode::KeyG => {
                                self.state.toggle_drake_mount();
                            }
                            KeyCode::KeyE => self.pending_interact = true,
                            KeyCode::KeyQ => self.pending_potion = true,
                            KeyCode::Space => self.pending_dodge = true,
                            KeyCode::Enter if self.state.screen == AppScreen::CampfireSelect => {
                                self.state.select_class_and_begin(self.state.selected_class);
                            }
                            KeyCode::ArrowRight
                                if self.state.screen == AppScreen::CampfireSelect =>
                            {
                                let idx = (self.state.selected_class as u8 + 1) % 6;
                                self.state.selected_class = HeroClassId::from_u8(idx);
                            }
                            _ => {}
                        }
                    } else {
                        self.keys.remove(&code);
                    }
                }
            }
            WindowEvent::MouseInput {
                state: btn_state,
                button,
                ..
            } if !consumed => match button {
                MouseButton::Left if btn_state == ElementState::Pressed => {
                    self.audio_out.unlock();
                    self.state.mixer.unlock_on_gesture();
                    if self.keys.contains(&KeyCode::ShiftLeft) {
                        self.pending_heavy = true;
                    } else {
                        self.pending_attack = true;
                    }
                }
                MouseButton::Right => {
                    let down = btn_state == ElementState::Pressed;
                    if down && !self.right_mouse_down {
                        self.pending_parry = true;
                    }
                    self.right_mouse_down = down;
                }
                _ => {}
            },
            WindowEvent::CursorMoved { position, .. } if !consumed => {
                if let Some((lx, ly)) = self.last_mouse_pos {
                    if self.right_mouse_down {
                        let dx = (position.x - lx) as f32;
                        let dy = (position.y - ly) as f32;
                        self.state
                            .camera
                            .add_orbit_input(-dx * 0.006, dy * 0.005, 0.0);
                    }
                }
                self.last_mouse_pos = Some((position.x, position.y));
            }
            WindowEvent::MouseWheel { delta, .. } if !consumed => {
                let y = match delta {
                    MouseScrollDelta::LineDelta(_, dy) => dy,
                    MouseScrollDelta::PixelDelta(p) => (p.y as f32) * 0.05,
                };
                self.state.camera.add_orbit_input(0.0, 0.0, -y * 0.8);
            }
            WindowEvent::RedrawRequested => self.render_frame(event_loop),
            _ => {}
        }
    }

    fn about_to_wait(&mut self, _event_loop: &ActiveEventLoop) {
        if let Some(gpu) = self.gpu.borrow().as_ref() {
            gpu.window.request_redraw();
        }
    }
}

fn main() {
    #[cfg(target_arch = "wasm32")]
    {
        console_error_panic_hook::set_once();
        let prev_hook = std::panic::take_hook();
        std::panic::set_hook(Box::new(move |info| {
            web_show_error(&format!("PANIC: {info}"));
            prev_hook(info);
        }));
        let event_loop = EventLoop::new().expect("Failed to create EventLoop");
        event_loop.set_control_flow(ControlFlow::Poll);
        use winit::platform::web::EventLoopExtWebSys;
        event_loop.spawn_app(App::new(None));
    }

    #[cfg(not(target_arch = "wasm32"))]
    {
        let mut smoke_frames = None;
        let args: Vec<String> = std::env::args().collect();
        if let Some(pos) = args.iter().position(|a| a == "--smoke-frames") {
            smoke_frames = args.get(pos + 1).and_then(|s| s.parse::<u32>().ok());
        }
        let event_loop = EventLoop::new().expect("Failed to create EventLoop");
        event_loop.set_control_flow(ControlFlow::Poll);
        let mut app = App::new(smoke_frames);
        event_loop.run_app(&mut app).expect("EventLoop failed");
    }
}
