use std::cell::RefCell;
use std::collections::HashSet;
use std::rc::Rc;
use std::sync::Arc;

use embercrest_app::game_state::{AppScreen, GameState};
use embercrest_app::hud::{draw_hud, HudActions};
use embercrest_app::storage::{default_save_slot, load_string, save_string};
use embercrest_audio::engine::AudioBackend;
use embercrest_combat::combat::{CombatInput, EnemyState};
use embercrest_coop::party::PartySlotMode;
use embercrest_core::config::{
    APP_TITLE, DEFAULT_OUTLINE_WIDTH, INK_B, INK_G, INK_R, SHADOW_ORTHO_HALF, SUN_DIR_X, SUN_DIR_Y,
    SUN_DIR_Z,
};
use embercrest_core::input::{ActionBits, PlayerInputFrame};
use embercrest_core::math::{mat4_from_pos_yaw_scale, ColorRgba};
use embercrest_core::rig_contract::HeroClassId;
use embercrest_entities::player_class::get_hero_class_def;
use embercrest_render::pipeline::{
    GpuMesh, GpuTexture, ModelUniforms, OutlineUniforms, PointLight, PostUniforms, ShaderPipeline,
    SkyUniforms,
};
use embercrest_render::procedural_mesh::{
    build_beveled_box, build_loop_icosphere, build_superellipsoid, build_tapered_capsule, MeshData,
    MAT_CLOTH, MAT_FOLIAGE, MAT_SKIN, MAT_STONE, MAT_WOOD,
};
use embercrest_render::world_textures::WorldTextureSet;
use glam::{Mat4, Vec2, Vec3};
use winit::application::ApplicationHandler;
use winit::dpi::LogicalSize;
use winit::event::{ElementState, MouseButton, MouseScrollDelta, WindowEvent};
use winit::event_loop::{ActiveEventLoop, ControlFlow, EventLoop};
use winit::keyboard::{KeyCode, PhysicalKey};
use winit::window::{Window, WindowId};

const DRAW_POOL_CAP: usize = 64;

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
    hero_body_mesh: GpuMesh,
    hero_head_mesh: GpuMesh,
    pillar_mesh: GpuMesh,
    fire_orb_mesh: GpuMesh,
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

async fn init_gpu_async(
    window: Arc<Window>,
    terrain_data: MeshData,
    tier: embercrest_core::config::GraphicsTier,
) -> GpuState {
    let size = window.inner_size();
    let w = size.width.max(1);
    let h = size.height.max(1);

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
    let white = ColorRgba::new(255, 255, 255, 255);
    let body_data = build_tapered_capsule(0.32, 0.28, 0.68, (18, 8), white, MAT_CLOTH);
    let head_data = build_loop_icosphere(0.36, 2, white, MAT_SKIN);
    let pillar_data = build_beveled_box(
        Vec3::new(0.85, 2.2, 0.85),
        0.08,
        ColorRgba::new(178, 168, 152, 255),
        MAT_STONE,
    );
    let fire_data = build_superellipsoid(
        Vec3::new(0.34, 0.44, 0.34),
        (0.9, 0.9),
        (14, 10),
        ColorRgba::new(255, 162, 54, 255),
        MAT_WOOD,
    );
    let hero_body_mesh = ShaderPipeline::upload_mesh(&device, &queue, &body_data);
    let hero_head_mesh = ShaderPipeline::upload_mesh(&device, &queue, &head_data);
    let pillar_mesh = ShaderPipeline::upload_mesh(&device, &queue, &pillar_data);
    let fire_orb_mesh = ShaderPipeline::upload_mesh(&device, &queue, &fire_data);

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
        hero_body_mesh,
        hero_head_mesh,
        pillar_mesh,
        fire_orb_mesh,
        draw_pool,
    }
}

fn color_to_arr(c: ColorRgba) -> [f32; 4] {
    [
        c.r as f32 / 255.0,
        c.g as f32 / 255.0,
        c.b as f32 / 255.0,
        c.a as f32 / 255.0,
    ]
}

struct App {
    state: GameState,
    gpu: Rc<RefCell<Option<GpuState>>>,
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
        Self {
            state,
            gpu: Rc::new(RefCell::new(None)),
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

        let mut hud_actions = HudActions::default();
        {
            let mut gpu_ref = self.gpu.borrow_mut();
            let Some(gpu) = gpu_ref.as_mut() else {
                return;
            };
            let w = gpu.config.width.max(1);
            let h = gpu.config.height.max(1);
            let aspect = w as f32 / h as f32;

            let leader_pos = self.state.party.slots()[0].pos;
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
            let fire_pos = leader_pos + Vec3::new(0.0, 0.8, -3.2);
            let lights = [PointLight {
                position: fire_pos,
                color: Vec3::new(1.0, 0.62, 0.28),
                radius: 16.0,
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

            let mut cmds: Vec<DrawCmd<'_>> = Vec::with_capacity(DRAW_POOL_CAP);
            cmds.push(DrawCmd {
                mesh: &gpu.terrain_mesh,
                model: Mat4::IDENTITY,
                tint: [1.0, 1.0, 1.0, 1.0],
                emissive: 0.0,
                outline: false,
                use_grass_tex: true,
            });
            cmds.push(DrawCmd {
                mesh: &gpu.fire_orb_mesh,
                model: mat4_from_pos_yaw_scale(fire_pos, 0.0, Vec3::ONE),
                tint: [1.0, 0.72, 0.28, 1.0],
                emissive: 1.2,
                outline: false,
                use_grass_tex: false,
            });

            for slot in self.state.party.slots() {
                if slot.mode == PartySlotMode::Open {
                    continue;
                }
                let def = get_hero_class_def(slot.class_id);
                cmds.push(DrawCmd {
                    mesh: &gpu.hero_body_mesh,
                    model: mat4_from_pos_yaw_scale(
                        slot.pos + Vec3::Y * 0.34,
                        slot.yaw,
                        Vec3::ONE,
                    ),
                    tint: color_to_arr(def.style.torso_color),
                    emissive: 0.0,
                    outline: self.state.hud.outlines_enabled,
                    use_grass_tex: false,
                });
                cmds.push(DrawCmd {
                    mesh: &gpu.hero_head_mesh,
                    model: mat4_from_pos_yaw_scale(
                        slot.pos + Vec3::Y * 1.18,
                        slot.yaw,
                        Vec3::ONE,
                    ),
                    tint: color_to_arr(def.style.skin_color),
                    emissive: 0.0,
                    outline: self.state.hud.outlines_enabled,
                    use_grass_tex: false,
                });
            }

            for r in self.state.combat.raiders().iter().take(12) {
                if r.state == EnemyState::Dead {
                    continue;
                }
                cmds.push(DrawCmd {
                    mesh: &gpu.hero_body_mesh,
                    model: mat4_from_pos_yaw_scale(
                        r.pos + Vec3::Y * 0.38,
                        r.yaw,
                        Vec3::splat(1.1),
                    ),
                    tint: [0.36, 0.22, 0.24, 1.0],
                    emissive: 0.0,
                    outline: self.state.hud.outlines_enabled,
                    use_grass_tex: false,
                });
                cmds.push(DrawCmd {
                    mesh: &gpu.hero_head_mesh,
                    model: mat4_from_pos_yaw_scale(
                        r.pos + Vec3::Y * 1.24,
                        r.yaw,
                        Vec3::splat(1.05),
                    ),
                    tint: [0.78, 0.56, 0.44, 1.0],
                    emissive: 0.0,
                    outline: self.state.hud.outlines_enabled,
                    use_grass_tex: false,
                });
            }

            for offset in [Vec3::new(-4.5, 0.0, -5.0), Vec3::new(4.8, 0.0, -5.6)] {
                let px = leader_pos.x + offset.x;
                let pz = leader_pos.z + offset.z;
                let py = self.state.world.sample_height(px, pz);
                cmds.push(DrawCmd {
                    mesh: &gpu.pillar_mesh,
                    model: mat4_from_pos_yaw_scale(Vec3::new(px, py + 1.1, pz), 0.3, Vec3::ONE),
                    tint: [0.95, 0.90, 0.82, 1.0],
                    emissive: 0.0,
                    outline: self.state.hud.outlines_enabled,
                    use_grass_tex: false,
                });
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
                sp.set_bind_group(0, &gpu.pipeline.frame_bind_group, &[]);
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
        let mut attrs = Window::default_attributes()
            .with_title(APP_TITLE)
            .with_inner_size(LogicalSize::new(1280.0, 720.0));

        #[cfg(target_arch = "wasm32")]
        {
            use wasm_bindgen::JsCast;
            use winit::platform::web::WindowAttributesExtWebSys;
            if let Some(canvas) = web_sys::window()
                .and_then(|w| w.document())
                .and_then(|d| d.get_element_by_id("embercrest-canvas"))
                .and_then(|e| e.dyn_into::<web_sys::HtmlCanvasElement>().ok())
            {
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
                    let w = new_size.width.max(1);
                    let h = new_size.height.max(1);
                    gpu.config.width = w;
                    gpu.config.height = h;
                    gpu.surface.configure(&gpu.device, &gpu.config);
                    gpu.pipeline.resize(&gpu.device, (w, h));
                }
            }
            WindowEvent::KeyboardInput { event: key_ev, .. } if !consumed => {
                if let PhysicalKey::Code(code) = key_ev.physical_key {
                    if key_ev.state == ElementState::Pressed {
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
