/// Painterly 3-band Cel-PBR shader with PCF shadows, Fresnel rim, point lights & fog.
pub const CHIBI_CEL_WGSL: &str = r#"
struct FrameUniforms {
    view_proj: mat4x4<f32>,
    light_vp: mat4x4<f32>,
    view_pos: vec4<f32>,
    sun_dir: vec4<f32>,
    fog_color: vec4<f32>,
    fog_params: vec4<f32>,
    point_pos: array<vec4<f32>, 4>,
    point_col: array<vec4<f32>, 4>,
};

struct ModelUniforms {
    model: mat4x4<f32>,
    tint: vec4<f32>,
    mat_override: vec4<f32>,
};

@group(0) @binding(0) var<uniform> frame: FrameUniforms;
@group(0) @binding(1) var shadow_map: texture_depth_2d;
@group(0) @binding(2) var shadow_sampler: sampler_comparison;

@group(1) @binding(0) var<uniform> model_u: ModelUniforms;
@group(1) @binding(1) var diffuse_tex: texture_2d<f32>;
@group(1) @binding(2) var diffuse_sampler: sampler;

struct VertexIn {
    @location(0) position: vec3<f32>,
    @location(1) normal: vec3<f32>,
    @location(2) uv: vec2<f32>,
    @location(3) mat_params: vec2<f32>,
    @location(4) color: vec4<f32>,
};

struct VertexOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) world_pos: vec3<f32>,
    @location(1) world_normal: vec3<f32>,
    @location(2) uv: vec2<f32>,
    @location(3) mat_params: vec2<f32>,
    @location(4) v_color: vec4<f32>,
    @location(5) light_pos: vec4<f32>,
};

@vertex
fn vs_main(vin: VertexIn) -> VertexOut {
    var vout: VertexOut;
    let wp = model_u.model * vec4<f32>(vin.position, 1.0);
    let wn = normalize((model_u.model * vec4<f32>(vin.normal, 0.0)).xyz);
    vout.clip_pos = frame.view_proj * wp;
    vout.world_pos = wp.xyz;
    vout.world_normal = wn;
    vout.uv = vin.uv;
    vout.mat_params = vin.mat_params;
    vout.v_color = vin.color * model_u.tint;
    vout.light_pos = frame.light_vp * wp;
    return vout;
}

fn sample_shadow_pcf(light_pos: vec4<f32>, ndotl: f32, inv_res: f32) -> f32 {
    let ndc = light_pos.xyz / max(light_pos.w, 0.0001);
    let uv = vec2<f32>(ndc.x * 0.5 + 0.5, -ndc.y * 0.5 + 0.5);
    let bias = max(0.0022 * (1.0 - ndotl), 0.0008);
    let depth = ndc.z - bias;
    var acc = 0.0;
    for (var y: i32 = -1; y <= 1; y = y + 1) {
        for (var x: i32 = -1; x <= 1; x = x + 1) {
            let offset = vec2<f32>(f32(x), f32(y)) * inv_res;
            acc = acc + textureSampleCompare(shadow_map, shadow_sampler, uv + offset, depth);
        }
    }
    let in_bounds = uv.x >= 0.0 && uv.x <= 1.0 && uv.y >= 0.0 && uv.y <= 1.0 && ndc.z <= 1.0;
    return select(1.0, acc / 9.0, in_bounds);
}

@fragment
fn fs_main(fin: VertexOut) -> @location(0) vec4<f32> {
    let tex_col = textureSample(diffuse_tex, diffuse_sampler, fin.uv);
    let albedo = tex_col.rgb * fin.v_color.rgb;
    let norm = normalize(fin.world_normal);
    let sun_dir = normalize(frame.sun_dir.xyz);
    let view_dir = normalize(frame.view_pos.xyz - fin.world_pos);
    let half_vec = normalize(sun_dir + view_dir);

    let ndotl = max(dot(norm, sun_dir), 0.0);
    let inv_res = 1.0 / max(frame.fog_params.w, 512.0);
    let shadow = sample_shadow_pcf(fin.light_pos, ndotl, inv_res);

    // Hue-preserving 3-band Half-Lambert cel shading matching warm painterly artwork.
    let half_lambert = dot(norm, sun_dir) * 0.5 + 0.5;
    let lit_term = half_lambert * mix(0.45, 1.0, shadow);
    let band1 = smoothstep(0.32, 0.42, lit_term);
    let band2 = smoothstep(0.68, 0.78, lit_term);
    let shadow_tint = albedo * vec3<f32>(0.60, 0.56, 0.68);
    let mid_tone = albedo * vec3<f32>(0.96, 0.94, 0.92);
    let sun_tone = albedo * vec3<f32>(1.12, 1.04, 0.92);
    var color = mix(shadow_tint, mid_tone, band1);
    color = mix(color, sun_tone, band2);

    // Material parameters (optionally overridden by uniform).
    let use_ov = model_u.mat_override.w > 0.5;
    let metallic = select(fin.mat_params.x, model_u.mat_override.x, use_ov);
    let roughness = select(fin.mat_params.y, model_u.mat_override.y, use_ov);
    let emissive = model_u.mat_override.z;

    // Subtle Blinn-Phong metallic specular highlight.
    let shininess = mix(96.0, 10.0, clamp(roughness, 0.0, 1.0));
    let spec_raw = pow(max(dot(norm, half_vec), 0.0), shininess);
    let spec_mask = smoothstep(0.35, 0.55, spec_raw);
    let spec_col = mix(vec3<f32>(1.0, 0.96, 0.88), albedo, metallic);
    color = color + spec_col * spec_mask * mix(0.14, 0.58, metallic) * shadow;

    // Warm Schlick Fresnel rim light.
    let fresnel = pow(1.0 - max(dot(norm, view_dir), 0.0), 3.0);
    let rim = smoothstep(0.42, 0.78, fresnel) * (0.20 + 0.25 * shadow);
    color = color + vec3<f32>(1.0, 0.90, 0.72) * rim;

    // Local warm point lights (campfires, forges, spells).
    let pt_count = i32(frame.sun_dir.w + 0.5);
    for (var i: i32 = 0; i < 4; i = i + 1) {
        if (i < pt_count) {
            let to_l = frame.point_pos[i].xyz - fin.world_pos;
            let dist = length(to_l);
            let rad = max(frame.point_pos[i].w, 0.01);
            let atten = clamp(1.0 - dist / rad, 0.0, 1.0);
            let ldir = to_l / max(dist, 0.001);
            let p_ndotl = max(dot(norm, ldir), 0.0);
            color = color + albedo * frame.point_col[i].rgb * (p_ndotl * atten * atten);
        }
    }

    color = color + albedo * emissive;

    // Atmospheric horizon fog capped at 0.75.
    let dist_cam = length(frame.view_pos.xyz - fin.world_pos);
    let fog_f = smoothstep(frame.fog_params.x, frame.fog_params.y, dist_cam) * 0.75;
    let lit_no_fog = color;
    let final_col = mix(color, frame.fog_color.rgb, fog_f);

    let dbg = i32(frame.fog_params.z + 0.5);
    var out_rgb = final_col;
    if (dbg == 1) {
        out_rgb = albedo;
    } else if (dbg == 2) {
        out_rgb = lit_no_fog;
    } else if (dbg == 3) {
        out_rgb = vec3<f32>(shadow, shadow, shadow);
    } else if (dbg == 4) {
        out_rgb = vec3<f32>(fog_f, fog_f, fog_f);
    } else if (dbg == 5) {
        out_rgb = norm * 0.5 + vec3<f32>(0.5, 0.5, 0.5);
    }
    return vec4<f32>(out_rgb, 1.0);
}
"#;

/// Inverted-hull smooth-normal ink outline shader scaled by camera distance.
pub const OUTLINE_WGSL: &str = r#"
struct FrameUniforms {
    view_proj: mat4x4<f32>,
    light_vp: mat4x4<f32>,
    view_pos: vec4<f32>,
    sun_dir: vec4<f32>,
    fog_color: vec4<f32>,
    fog_params: vec4<f32>,
    point_pos: array<vec4<f32>, 4>,
    point_col: array<vec4<f32>, 4>,
};

struct OutlineUniforms {
    model: mat4x4<f32>,
    ink_color: vec4<f32>,
    params: vec4<f32>,
};

@group(0) @binding(0) var<uniform> frame: FrameUniforms;
@group(1) @binding(0) var<uniform> outline_u: OutlineUniforms;

struct VertexIn {
    @location(0) position: vec3<f32>,
    @location(1) normal: vec3<f32>,
};

struct VertexOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) fog_f: f32,
};

@vertex
fn vs_main(vin: VertexIn) -> VertexOut {
    var vout: VertexOut;
    let wp = outline_u.model * vec4<f32>(vin.position, 1.0);
    let wn = normalize((outline_u.model * vec4<f32>(vin.normal, 0.0)).xyz);
    let dist = length(frame.view_pos.xyz - wp.xyz);
    let width = outline_u.params.x * clamp(dist * 0.14, 0.65, 2.2);
    let extruded = wp.xyz + wn * width;
    vout.clip_pos = frame.view_proj * vec4<f32>(extruded, 1.0);
    vout.fog_f = smoothstep(frame.fog_params.x, frame.fog_params.y, dist) * 0.75;
    return vout;
}

@fragment
fn fs_main(fin: VertexOut) -> @location(0) vec4<f32> {
    let rgb = mix(outline_u.ink_color.rgb, frame.fog_color.rgb, fin.fog_f);
    return vec4<f32>(rgb, 1.0);
}
"#;

/// Directional light-space shadow depth pass shader.
pub const SHADOW_WGSL: &str = r#"
struct FrameUniforms {
    view_proj: mat4x4<f32>,
    light_vp: mat4x4<f32>,
    view_pos: vec4<f32>,
    sun_dir: vec4<f32>,
    fog_color: vec4<f32>,
    fog_params: vec4<f32>,
    point_pos: array<vec4<f32>, 4>,
    point_col: array<vec4<f32>, 4>,
};

struct ModelUniforms {
    model: mat4x4<f32>,
    tint: vec4<f32>,
    mat_override: vec4<f32>,
};

@group(0) @binding(0) var<uniform> frame: FrameUniforms;
@group(1) @binding(0) var<uniform> model_u: ModelUniforms;

@vertex
fn vs_main(@location(0) position: vec3<f32>) -> @builtin(position) vec4<f32> {
    let wp = model_u.model * vec4<f32>(position, 1.0);
    return frame.light_vp * wp;
}
"#;

/// Procedural warm daylight sky gradient with soft drifting clouds.
pub const SKY_WGSL: &str = r#"
struct SkyUniforms {
    horizon_color: vec4<f32>,
    zenith_color: vec4<f32>,
    params: vec4<f32>,
};

@group(0) @binding(0) var<uniform> sky: SkyUniforms;

struct VertexOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) idx: u32) -> VertexOut {
    var pos = array<vec2<f32>, 3>(
        vec2<f32>(-1.0, -1.0),
        vec2<f32>(3.0, -1.0),
        vec2<f32>(-1.0, 3.0),
    );
    var vout: VertexOut;
    let p = pos[idx];
    vout.clip_pos = vec4<f32>(p, 0.9999, 1.0);
    vout.uv = vec2<f32>(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
    return vout;
}

@fragment
fn fs_main(fin: VertexOut) -> @location(0) vec4<f32> {
    let t = clamp(1.0 - fin.uv.y, 0.0, 1.0);
    var col = mix(sky.horizon_color.rgb, sky.zenith_color.rgb, pow(t, 0.72));
    let drift = sky.params.x * 0.02;
    let cloud_u = fin.uv.x * 4.5 + drift;
    let cloud_v = fin.uv.y * 3.0;
    let puff = sin(cloud_u * 2.1 + sin(cloud_v * 3.3)) * cos(cloud_u * 1.3 - cloud_v * 2.2);
    let mask = smoothstep(0.32, 0.78, puff) * smoothstep(0.15, 0.55, t) * (1.0 - smoothstep(0.75, 0.98, t));
    col = mix(col, vec3<f32>(1.0, 0.97, 0.90), mask * 0.52);
    return vec4<f32>(col, 1.0);
}
"#;

/// Fullscreen FXAA + subtle warm bloom + ACES fitted tonemap & painterly color grade.
pub const POST_FXAA_BLOOM_WGSL: &str = r#"
struct PostUniforms {
    resolution: vec4<f32>,
    params: vec4<f32>,
};

@group(0) @binding(0) var<uniform> post_u: PostUniforms;
@group(0) @binding(1) var scene_tex: texture_2d<f32>;
@group(0) @binding(2) var scene_sampler: sampler;

struct VertexOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) idx: u32) -> VertexOut {
    var pos = array<vec2<f32>, 3>(
        vec2<f32>(-1.0, -1.0),
        vec2<f32>(3.0, -1.0),
        vec2<f32>(-1.0, 3.0),
    );
    var vout: VertexOut;
    let p = pos[idx];
    vout.clip_pos = vec4<f32>(p, 0.0, 1.0);
    vout.uv = vec2<f32>(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
    return vout;
}

fn luma(c: vec3<f32>) -> f32 {
    return dot(c, vec3<f32>(0.299, 0.587, 0.114));
}

fn aces_tonemap(x: vec3<f32>) -> vec3<f32> {
    let a = 2.51;
    let b = 0.03;
    let c = 2.43;
    let d = 0.59;
    let e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), vec3<f32>(0.0), vec3<f32>(1.0));
}

@fragment
fn fs_main(fin: VertexOut) -> @location(0) vec4<f32> {
    let inv_res = vec2<f32>(1.0 / max(post_u.resolution.x, 1.0), 1.0 / max(post_u.resolution.y, 1.0));
    let c_mid = textureSampleLevel(scene_tex, scene_sampler, fin.uv, 0.0).rgb;
    let c_n = textureSampleLevel(scene_tex, scene_sampler, fin.uv + vec2<f32>(0.0, -inv_res.y), 0.0).rgb;
    let c_s = textureSampleLevel(scene_tex, scene_sampler, fin.uv + vec2<f32>(0.0, inv_res.y), 0.0).rgb;
    let c_w = textureSampleLevel(scene_tex, scene_sampler, fin.uv + vec2<f32>(-inv_res.x, 0.0), 0.0).rgb;
    let c_e = textureSampleLevel(scene_tex, scene_sampler, fin.uv + vec2<f32>(inv_res.x, 0.0), 0.0).rgb;

    let l_m = luma(c_mid);
    let l_min = min(l_m, min(min(luma(c_n), luma(c_s)), min(luma(c_w), luma(c_e))));
    let l_max = max(l_m, max(max(luma(c_n), luma(c_s)), max(luma(c_w), luma(c_e))));
    let edge = clamp((l_max - l_min) * 3.2, 0.0, 1.0);
    let fxaa_col = mix(c_mid, (c_n + c_s + c_w + c_e) * 0.25, edge * 0.65);

    var color = select(c_mid, fxaa_col, post_u.params.x > 0.5);

    // Subtle warm bright-pass bloom.
    let avg = (c_n + c_s + c_w + c_e + c_mid) * 0.2;
    let bright = max(avg - vec3<f32>(0.88, 0.88, 0.88), vec3<f32>(0.0));
    color = color + bright * post_u.params.y;

    // ACES grade (exposure 1.05), +15% saturation, mild contrast S-curve, warm vignette.
    color = aces_tonemap(color * 1.05);
    let lum = luma(color);
    color = mix(vec3<f32>(lum), color, 1.15);
    let s_curve = color * color * (vec3<f32>(3.0) - 2.0 * color);
    color = mix(color, s_curve, 0.25);

    let vig_d = length(fin.uv - vec2<f32>(0.5, 0.5));
    let vig = 1.0 - smoothstep(0.45, 0.92, vig_d) * 0.16;
    color = color * vig;

    return vec4<f32>(clamp(color, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
"#;

/// Glowing vertex-colored Hermite weapon/spell slash ribbon shader.
pub const RIBBON_WGSL: &str = r#"
struct FrameUniforms {
    view_proj: mat4x4<f32>,
    light_vp: mat4x4<f32>,
    view_pos: vec4<f32>,
    sun_dir: vec4<f32>,
    fog_color: vec4<f32>,
    fog_params: vec4<f32>,
    point_pos: array<vec4<f32>, 4>,
    point_col: array<vec4<f32>, 4>,
};

@group(0) @binding(0) var<uniform> frame: FrameUniforms;

struct VertexIn {
    @location(0) position: vec3<f32>,
    @location(1) color: vec4<f32>,
};

struct VertexOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) v_color: vec4<f32>,
};

@vertex
fn vs_main(vin: VertexIn) -> VertexOut {
    var vout: VertexOut;
    vout.clip_pos = frame.view_proj * vec4<f32>(vin.position, 1.0);
    vout.v_color = vin.color;
    return vout;
}

@fragment
fn fs_main(fin: VertexOut) -> @location(0) vec4<f32> {
    return fin.v_color;
}
"#;

pub const ALL_SHADERS: [(&str, &str); 6] = [
    ("chibi_cel", CHIBI_CEL_WGSL),
    ("outline", OUTLINE_WGSL),
    ("shadow", SHADOW_WGSL),
    ("sky", SKY_WGSL),
    ("post_fxaa_bloom", POST_FXAA_BLOOM_WGSL),
    ("ribbon", RIBBON_WGSL),
];
