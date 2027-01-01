use embercrest_core::config::TIMED_PARRY_WINDOW;
use embercrest_core::input::{ActionBits, PlayerInputFrame};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TouchPointSample {
    pub id: u64,
    pub x: f32,
    pub y: f32,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TouchOutput {
    pub move_x: f32,
    pub move_z: f32,
    pub cam_delta_yaw: f32,
    pub cam_delta_pitch: f32,
    pub attack_pressed: bool,
    pub heavy_pressed: bool,
    pub parry_tap_pressed: bool,
    pub block_held: bool,
    pub dodge_pressed: bool,
    pub ascend_held: bool,
    pub descend_held: bool,
    pub interact_pressed: bool,
    pub potion_pressed: bool,
    pub skill_pressed: [bool; 4],
    pub toggle_horse: bool,
    pub toggle_drake: bool,
    pub toggle_map: bool,
    pub toggle_journal: bool,
    pub toggle_skills: bool,
    pub toggle_mute: bool,
    pub toggle_settings: bool,
    pub toggle_lock_on: bool,
}

impl TouchOutput {
    pub fn action_bits(&self) -> ActionBits {
        let mut bits = ActionBits::NONE;
        if self.attack_pressed {
            bits |= ActionBits::ATTACK;
        }
        if self.heavy_pressed {
            bits |= ActionBits::HEAVY;
        }
        if self.skill_pressed[0] {
            bits |= ActionBits::SPELL1;
        }
        if self.skill_pressed[1] {
            bits |= ActionBits::SPELL2;
        }
        if self.skill_pressed[2] {
            bits |= ActionBits::SPELL3;
        }
        if self.block_held {
            bits |= ActionBits::BLOCK;
        }
        if self.parry_tap_pressed {
            bits |= ActionBits::PARRY_TAP;
        }
        if self.dodge_pressed {
            bits |= ActionBits::DODGE;
        }
        if self.toggle_horse {
            bits |= ActionBits::HORSE;
        }
        if self.toggle_drake {
            bits |= ActionBits::DRAGON;
        }
        if self.ascend_held {
            bits |= ActionBits::FLY_UP;
        }
        if self.descend_held {
            bits |= ActionBits::FLY_DOWN;
        }
        if self.interact_pressed {
            bits |= ActionBits::INTERACT;
        }
        if self.potion_pressed {
            bits |= ActionBits::FLASK;
        }
        bits
    }

    pub fn into_input_frame(self, tick: u32, class_id: u8, yaw: f32, pitch: f32) -> PlayerInputFrame {
        let mut frame = PlayerInputFrame {
            tick,
            slot_index: 0,
            class_id,
            move_x: PlayerInputFrame::quantize_axis(self.move_x),
            move_z: PlayerInputFrame::quantize_axis(self.move_z),
            aim_yaw_deg10: PlayerInputFrame::quantize_angle_deg10(yaw),
            aim_pitch_deg10: PlayerInputFrame::quantize_angle_deg10(pitch),
            action_bits: 0,
            state_checksum: 0,
        };
        frame.set_actions(self.action_bits());
        frame
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
struct CircleControl {
    cx: f32,
    cy: f32,
    r: f32,
}

impl CircleControl {
    fn contains(self, x: f32, y: f32) -> bool {
        let dx = x - self.cx;
        let dy = y - self.cy;
        dx * dx + dy * dy <= self.r * self.r
    }
}

#[derive(Clone, Copy, Debug)]
struct TouchLayout {
    left_stick: CircleControl,
    cam_stick: CircleControl,
    attack_btn: CircleControl,
    parry_btn: CircleControl,
    dodge_btn: CircleControl,
    descend_btn: CircleControl,
    interact_btn: CircleControl,
    potion_btn: CircleControl,
    skill_btns: [CircleControl; 4],
    horse_btn: CircleControl,
    drake_btn: CircleControl,
    map_btn: CircleControl,
    journal_btn: CircleControl,
    skills_btn: CircleControl,
    mute_btn: CircleControl,
    settings_btn: CircleControl,
}

impl TouchLayout {
    fn compute(w: f32, h: f32) -> Self {
        let s = (w.min(h) / 720.0).clamp(0.65, 1.35);
        let left_stick = CircleControl {
            cx: 120.0 * s,
            cy: h - 130.0 * s,
            r: 72.0 * s,
        };
        let cam_stick = CircleControl {
            cx: w - 280.0 * s,
            cy: h - 220.0 * s,
            r: 56.0 * s,
        };
        let attack_btn = CircleControl {
            cx: w - 102.0 * s,
            cy: h - 110.0 * s,
            r: 48.0 * s,
        };
        let parry_btn = CircleControl {
            cx: w - 196.0 * s,
            cy: h - 98.0 * s,
            r: 36.0 * s,
        };
        let dodge_btn = CircleControl {
            cx: w - 106.0 * s,
            cy: h - 210.0 * s,
            r: 36.0 * s,
        };
        let descend_btn = CircleControl {
            cx: w - 106.0 * s,
            cy: h - 294.0 * s,
            r: 30.0 * s,
        };
        let interact_btn = CircleControl {
            cx: w - 202.0 * s,
            cy: h - 188.0 * s,
            r: 30.0 * s,
        };
        let potion_btn = CircleControl {
            cx: w - 290.0 * s,
            cy: h - 96.0 * s,
            r: 28.0 * s,
        };
        let skill_btns = [
            CircleControl {
                cx: w - 376.0 * s,
                cy: h - 68.0 * s,
                r: 24.0 * s,
            },
            CircleControl {
                cx: w - 432.0 * s,
                cy: h - 68.0 * s,
                r: 24.0 * s,
            },
            CircleControl {
                cx: w - 488.0 * s,
                cy: h - 68.0 * s,
                r: 24.0 * s,
            },
            CircleControl {
                cx: w - 544.0 * s,
                cy: h - 68.0 * s,
                r: 24.0 * s,
            },
        ];
        let horse_btn = CircleControl {
            cx: 66.0 * s,
            cy: h - 246.0 * s,
            r: 26.0 * s,
        };
        let drake_btn = CircleControl {
            cx: 132.0 * s,
            cy: h - 246.0 * s,
            r: 26.0 * s,
        };
        let top_y = 34.0 * s;
        let top_r = 22.0 * s;
        let map_btn = CircleControl {
            cx: w - 240.0 * s,
            cy: top_y,
            r: top_r,
        };
        let journal_btn = CircleControl {
            cx: w - 190.0 * s,
            cy: top_y,
            r: top_r,
        };
        let skills_btn = CircleControl {
            cx: w - 140.0 * s,
            cy: top_y,
            r: top_r,
        };
        let mute_btn = CircleControl {
            cx: w - 90.0 * s,
            cy: top_y,
            r: top_r,
        };
        let settings_btn = CircleControl {
            cx: w - 40.0 * s,
            cy: top_y,
            r: top_r,
        };
        Self {
            left_stick,
            cam_stick,
            attack_btn,
            parry_btn,
            dodge_btn,
            descend_btn,
            interact_btn,
            potion_btn,
            skill_btns,
            horse_btn,
            drake_btn,
            map_btn,
            journal_btn,
            skills_btn,
            mute_btn,
            settings_btn,
        }
    }
}

/// Independent touch-ID multi-touch virtual controller feeding Slot 0 `PlayerInputFrame`.
#[derive(Clone, Debug)]
pub struct TouchController {
    pub manual_override: bool,
    auto_detected: bool,
    left_stick_id: Option<u64>,
    left_stick_vec: (f32, f32),
    cam_stick_id: Option<u64>,
    cam_stick_vec: (f32, f32),
    orbit_drag_id: Option<u64>,
    orbit_last_pos: (f32, f32),
    parry_id: Option<u64>,
    parry_hold_sec: f32,
    dodge_id: Option<u64>,
    descend_id: Option<u64>,
    prev_touch_ids: Vec<u64>,
    last_right_tap_sec: f32,
    elapsed_sec: f32,
    pub last_output: TouchOutput,
}

impl Default for TouchController {
    fn default() -> Self {
        Self::new()
    }
}

impl TouchController {
    pub fn new() -> Self {
        Self {
            manual_override: false,
            auto_detected: false,
            left_stick_id: None,
            left_stick_vec: (0.0, 0.0),
            cam_stick_id: None,
            cam_stick_vec: (0.0, 0.0),
            orbit_drag_id: None,
            orbit_last_pos: (0.0, 0.0),
            parry_id: None,
            parry_hold_sec: 0.0,
            dodge_id: None,
            descend_id: None,
            prev_touch_ids: Vec::new(),
            last_right_tap_sec: -10.0,
            elapsed_sec: 0.0,
            last_output: TouchOutput::default(),
        }
    }

    pub fn is_visible(&self) -> bool {
        self.manual_override || self.auto_detected
    }

    pub fn toggle_manual_override(&mut self) -> bool {
        self.manual_override = !self.manual_override;
        self.manual_override
    }

    pub fn left_stick_offset(&self) -> (f32, f32) {
        self.left_stick_vec
    }

    pub fn cam_stick_offset(&self) -> (f32, f32) {
        self.cam_stick_vec
    }

    pub fn update(
        &mut self,
        points: &[TouchPointSample],
        viewport_w: f32,
        viewport_h: f32,
        airborne: bool,
        dt: f32,
    ) -> TouchOutput {
        self.elapsed_sec += dt.max(0.0);
        if !points.is_empty() {
            self.auto_detected = true;
        }
        let mut out = TouchOutput::default();
        if !self.is_visible() {
            self.last_output = out;
            return out;
        }

        let layout = TouchLayout::compute(viewport_w.max(320.0), viewport_h.max(240.0));
        let find_pt = |id: u64| -> Option<&TouchPointSample> { points.iter().find(|p| p.id == id) };

        // Release ended touches and emit tap-vs-hold parry detection.
        if let Some(id) = self.left_stick_id {
            if find_pt(id).is_none() {
                self.left_stick_id = None;
                self.left_stick_vec = (0.0, 0.0);
            }
        }
        if let Some(id) = self.cam_stick_id {
            if find_pt(id).is_none() {
                self.cam_stick_id = None;
                self.cam_stick_vec = (0.0, 0.0);
            }
        }
        if let Some(id) = self.orbit_drag_id {
            if find_pt(id).is_none() {
                self.orbit_drag_id = None;
            }
        }
        if let Some(id) = self.parry_id {
            if find_pt(id).is_none() {
                if self.parry_hold_sec < TIMED_PARRY_WINDOW {
                    out.parry_tap_pressed = true;
                }
                self.parry_id = None;
                self.parry_hold_sec = 0.0;
            } else {
                self.parry_hold_sec += dt.max(0.0);
                out.block_held = true;
            }
        }
        if let Some(id) = self.dodge_id {
            if find_pt(id).is_none() {
                self.dodge_id = None;
            } else {
                out.ascend_held = airborne;
            }
        }
        if let Some(id) = self.descend_id {
            if find_pt(id).is_none() {
                self.descend_id = None;
            } else if airborne {
                out.descend_held = true;
            }
        }

        // Process newly pressed touch IDs independently.
        for pt in points {
            let is_new = !self.prev_touch_ids.contains(&pt.id);
            if !is_new {
                continue;
            }
            if layout.map_btn.contains(pt.x, pt.y) {
                out.toggle_map = true;
            } else if layout.journal_btn.contains(pt.x, pt.y) {
                out.toggle_journal = true;
            } else if layout.skills_btn.contains(pt.x, pt.y) {
                out.toggle_skills = true;
            } else if layout.mute_btn.contains(pt.x, pt.y) {
                out.toggle_mute = true;
            } else if layout.settings_btn.contains(pt.x, pt.y) {
                out.toggle_settings = true;
            } else if layout.horse_btn.contains(pt.x, pt.y) {
                out.toggle_horse = true;
            } else if layout.drake_btn.contains(pt.x, pt.y) {
                out.toggle_drake = true;
            } else if layout.attack_btn.contains(pt.x, pt.y) {
                out.attack_pressed = true;
            } else if layout.parry_btn.contains(pt.x, pt.y) && self.parry_id.is_none() {
                self.parry_id = Some(pt.id);
                self.parry_hold_sec = 0.0;
                out.parry_tap_pressed = true;
                out.block_held = true;
            } else if layout.dodge_btn.contains(pt.x, pt.y) {
                self.dodge_id = Some(pt.id);
                out.dodge_pressed = true;
                if airborne {
                    out.ascend_held = true;
                }
            } else if airborne && layout.descend_btn.contains(pt.x, pt.y) {
                self.descend_id = Some(pt.id);
                out.descend_held = true;
            } else if layout.interact_btn.contains(pt.x, pt.y) {
                out.interact_pressed = true;
            } else if layout.potion_btn.contains(pt.x, pt.y) {
                out.potion_pressed = true;
            } else if let Some(idx) = layout.skill_btns.iter().position(|b| b.contains(pt.x, pt.y)) {
                out.skill_pressed[idx] = true;
            } else if layout.left_stick.contains(pt.x, pt.y) && self.left_stick_id.is_none() {
                self.left_stick_id = Some(pt.id);
            } else if layout.cam_stick.contains(pt.x, pt.y) && self.cam_stick_id.is_none() {
                self.cam_stick_id = Some(pt.id);
            } else if pt.x >= viewport_w * 0.45 && self.orbit_drag_id.is_none() {
                if self.elapsed_sec - self.last_right_tap_sec <= 0.30 {
                    out.toggle_lock_on = true;
                    self.last_right_tap_sec = -10.0;
                } else {
                    self.last_right_tap_sec = self.elapsed_sec;
                }
                self.orbit_drag_id = Some(pt.id);
                self.orbit_last_pos = (pt.x, pt.y);
            }
        }

        // Track continuous left joystick motion.
        if let Some(id) = self.left_stick_id {
            if let Some(pt) = find_pt(id) {
                let nx = ((pt.x - layout.left_stick.cx) / layout.left_stick.r).clamp(-1.0, 1.0);
                let ny = ((pt.y - layout.left_stick.cy) / layout.left_stick.r).clamp(-1.0, 1.0);
                self.left_stick_vec = (nx, ny);
                out.move_x = nx;
                out.move_z = -ny;
            }
        }

        // Track continuous Right Virtual Camera Stick (`CAM`).
        if let Some(id) = self.cam_stick_id {
            if let Some(pt) = find_pt(id) {
                let nx = ((pt.x - layout.cam_stick.cx) / layout.cam_stick.r).clamp(-1.0, 1.0);
                let ny = ((pt.y - layout.cam_stick.cy) / layout.cam_stick.r).clamp(-1.0, 1.0);
                self.cam_stick_vec = (nx, ny);
                out.cam_delta_yaw += -nx * 2.4 * dt.max(0.0);
                out.cam_delta_pitch += ny * 1.6 * dt.max(0.0);
            }
        }

        // Track right-screen orbit drag.
        if let Some(id) = self.orbit_drag_id {
            if let Some(pt) = find_pt(id) {
                let dx = pt.x - self.orbit_last_pos.0;
                let dy = pt.y - self.orbit_last_pos.1;
                self.orbit_last_pos = (pt.x, pt.y);
                out.cam_delta_yaw += -dx * 0.0065;
                out.cam_delta_pitch += dy * 0.0052;
            }
        }

        self.prev_touch_ids.clear();
        self.prev_touch_ids.extend(points.iter().map(|p| p.id));
        self.last_output = out;
        out
    }

    /// Renders translucent chibi-styled touch controls on top of the active `egui` viewport.
    pub fn draw_overlay(&self, ctx: &egui::Context, airborne: bool, near_interactable: bool) {
        if !self.is_visible() {
            return;
        }
        let rect = ctx.screen_rect();
        let layout = TouchLayout::compute(rect.width(), rect.height());
        let painter = ctx.layer_painter(egui::LayerId::new(
            egui::Order::Foreground,
            egui::Id::new("touch_hud"),
        ));

        let draw_btn = |c: CircleControl, label: &str, fill: egui::Color32, stroke_c: egui::Color32| {
            let center = egui::pos2(rect.left() + c.cx, rect.top() + c.cy);
            painter.circle_filled(center, c.r, fill);
            painter.circle_stroke(center, c.r, egui::Stroke::new(2.0_f32, stroke_c));
            painter.text(
                center,
                egui::Align2::CENTER_CENTER,
                label,
                egui::FontId::proportional((c.r * 0.42).clamp(11.0, 20.0)),
                egui::Color32::from_rgb(248, 240, 218),
            );
        };

        let bg = egui::Color32::from_rgba_unmultiplied(30, 28, 42, 138);
        let rim = egui::Color32::from_rgba_unmultiplied(228, 196, 118, 210);
        let gold = egui::Color32::from_rgba_unmultiplied(245, 192, 66, 235);

        // Left thumb joystick.
        let ls = egui::pos2(rect.left() + layout.left_stick.cx, rect.top() + layout.left_stick.cy);
        painter.circle_filled(ls, layout.left_stick.r, bg);
        painter.circle_stroke(ls, layout.left_stick.r, egui::Stroke::new(2.0_f32, rim));
        let knob = egui::pos2(
            ls.x + self.left_stick_vec.0 * layout.left_stick.r * 0.55,
            ls.y + self.left_stick_vec.1 * layout.left_stick.r * 0.55,
        );
        painter.circle_filled(knob, layout.left_stick.r * 0.34, rim);

        // Right virtual camera stick (`CAM`).
        let cs = egui::pos2(rect.left() + layout.cam_stick.cx, rect.top() + layout.cam_stick.cy);
        painter.circle_filled(cs, layout.cam_stick.r, bg);
        painter.circle_stroke(cs, layout.cam_stick.r, egui::Stroke::new(1.8_f32, rim));
        let cknob = egui::pos2(
            cs.x + self.cam_stick_vec.0 * layout.cam_stick.r * 0.52,
            cs.y + self.cam_stick_vec.1 * layout.cam_stick.r * 0.52,
        );
        painter.circle_filled(cknob, layout.cam_stick.r * 0.30, gold);
        painter.text(
            egui::pos2(cs.x, cs.y - layout.cam_stick.r - 10.0),
            egui::Align2::CENTER_CENTER,
            "CAM",
            egui::FontId::proportional(11.0),
            gold,
        );

        draw_btn(layout.attack_btn, "ATK", egui::Color32::from_rgba_unmultiplied(166, 56, 48, 175), gold);
        draw_btn(layout.parry_btn, "PRY", egui::Color32::from_rgba_unmultiplied(64, 112, 184, 165), rim);
        draw_btn(layout.dodge_btn, if airborne { "UP" } else { "DOD" }, bg, rim);
        if airborne {
            draw_btn(layout.descend_btn, "DN", bg, gold);
        }
        let int_rim = if near_interactable { gold } else { rim };
        let int_fill = if near_interactable {
            egui::Color32::from_rgba_unmultiplied(198, 148, 42, 200)
        } else {
            bg
        };
        draw_btn(layout.interact_btn, "E", int_fill, int_rim);
        draw_btn(
            layout.potion_btn,
            "Q",
            egui::Color32::from_rgba_unmultiplied(54, 148, 86, 170),
            rim,
        );
        for (i, &b) in layout.skill_btns.iter().enumerate() {
            draw_btn(b, &format!("{}", i + 1), bg, rim);
        }
        draw_btn(layout.horse_btn, "HRS", bg, rim);
        draw_btn(layout.drake_btn, "DRK", bg, rim);
        draw_btn(layout.map_btn, "M", bg, rim);
        draw_btn(layout.journal_btn, "J", bg, rim);
        draw_btn(layout.skills_btn, "K", bg, rim);
        draw_btn(layout.mute_btn, "S", bg, rim);
        draw_btn(layout.settings_btn, "*", bg, rim);
    }
}
