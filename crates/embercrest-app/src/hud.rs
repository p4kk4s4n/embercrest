use egui::{
    Align2, Color32, ColorImage, Context, Frame, Margin, Pos2, RichText, Rounding, Stroke,
    TextureHandle, TextureOptions, Vec2,
};
use embercrest_audio::engine::AudioBusKind;
use embercrest_combat::skill_tree::{SkillBranch, SkillTree, ALL_SKILL_NODES};
use embercrest_combat::weapons::get_all_weapons;
use embercrest_coop::party::PartySlotMode;
use embercrest_core::config::{
    GraphicsTier, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z, WORLD_HALF_EXTENT, WORLD_SIZE_METERS,
};
use embercrest_core::rig_contract::{HeroClassId, HERO_CLASS_COUNT};
use embercrest_core::types::{NpcArchetype, WeaponId};
use embercrest_entities::player_class::get_hero_class_def;
use embercrest_story::story::QuestStatus;

use crate::game_state::{AppScreen, GameState};

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct HudActions {
    pub begin_class: Option<HeroClassId>,
    pub toggle_ai: bool,
    pub toggle_raiders: bool,
    pub toggle_horse: bool,
    pub toggle_drake: bool,
    pub drink_potion: bool,
    pub equip_weapon: Option<WeaponId>,
    pub apply_graphics_tier: Option<GraphicsTier>,
    pub trigger_quick_save: bool,
    pub trigger_quick_load: bool,
    pub trigger_update_check: bool,
}

#[derive(Clone)]
struct HudTextureCache {
    portraits: [Option<TextureHandle>; HERO_CLASS_COUNT],
    world_map: TextureHandle,
}

fn ensure_hud_textures(ctx: &Context, state: &GameState) -> HudTextureCache {
    let cache_id = egui::Id::new("embercrest_hud_tex_cache");
    if let Some(existing) = ctx.data(|d| d.get_temp::<HudTextureCache>(cache_id)) {
        return existing;
    }

    let portraits: [Option<TextureHandle>; HERO_CLASS_COUNT] = std::array::from_fn(|i| {
        let bank = state.portraits.as_ref()?;
        let cls = HeroClassId::from_u8(i as u8);
        let img = bank.get(cls);
        let ci = ColorImage::from_rgba_unmultiplied(
            [img.width as usize, img.height as usize],
            &img.pixels,
        );
        Some(ctx.load_texture(format!("portrait_{i}"), ci, TextureOptions::LINEAR))
    });

    let map_size = 256usize;
    let map_rgba = state.world.generate_world_map_rgba(map_size);
    let map_ci = ColorImage::from_rgba_unmultiplied([map_size, map_size], &map_rgba);
    let world_map = ctx.load_texture("world_map_256", map_ci, TextureOptions::LINEAR);

    let cache = HudTextureCache {
        portraits,
        world_map,
    };
    ctx.data_mut(|d| d.insert_temp(cache_id, cache.clone()));
    cache
}

fn fantasy_frame() -> Frame {
    Frame::none()
        .fill(Color32::from_rgba_unmultiplied(24, 24, 34, 224))
        .stroke(Stroke::new(1.5_f32, Color32::from_rgb(206, 166, 86)))
        .rounding(Rounding::same(8.0))
        .inner_margin(Margin::same(10.0))
}

fn gold() -> Color32 {
    Color32::from_rgb(245, 202, 92)
}

fn draw_bar(ui: &mut egui::Ui, label: &str, frac: f32, fill: Color32, w: f32) {
    let h = 11.0;
    let (rect, _) = ui.allocate_exact_size(Vec2::new(w, h), egui::Sense::hover());
    let painter = ui.painter();
    painter.rect_filled(rect, Rounding::same(3.0), Color32::from_rgb(36, 36, 48));
    let mut inner = rect;
    inner.set_width(rect.width() * frac.clamp(0.0, 1.0));
    painter.rect_filled(inner, Rounding::same(3.0), fill);
    painter.rect_stroke(
        rect,
        Rounding::same(3.0),
        Stroke::new(1.0_f32, Color32::from_rgb(84, 78, 92)),
    );
    painter.text(
        rect.center(),
        Align2::CENTER_CENTER,
        label,
        egui::FontId::proportional(9.5),
        Color32::WHITE,
    );
}

fn draw_portrait(ui: &mut egui::Ui, cache: &HudTextureCache, cls: HeroClassId, size: f32) {
    if let Some(tex) = &cache.portraits[cls as usize] {
        let (rect, _) = ui.allocate_exact_size(Vec2::splat(size), egui::Sense::hover());
        ui.painter()
            .rect_filled(rect, Rounding::same(size * 0.2), Color32::from_rgb(36, 32, 48));
        ui.painter().image(
            tex.id(),
            rect.shrink(1.5),
            egui::Rect::from_min_max(Pos2::ZERO, Pos2::new(1.0, 1.0)),
            Color32::WHITE,
        );
        ui.painter().rect_stroke(
            rect,
            Rounding::same(size * 0.2),
            Stroke::new(1.5_f32, gold()),
        );
    }
}

/// Draws Campfire class selection or full Exploration fantasy HUD, overlays & Settings.
pub fn draw_hud(ctx: &Context, state: &mut GameState) -> HudActions {
    let mut actions = HudActions::default();
    let tex_cache = ensure_hud_textures(ctx, state);
    match state.screen {
        AppScreen::CampfireSelect => {
            draw_campfire_select(ctx, state, &tex_cache, &mut actions);
        }
        AppScreen::Exploring => {
            draw_exploration_hud(ctx, state, &tex_cache, &mut actions);
        }
    }
    if state.hud.show_settings {
        draw_settings_window(ctx, state, &mut actions);
    }
    if state.hud.show_diagnostics {
        draw_diagnostics_window(ctx, state);
    }
    if !state.toast_text.is_empty() && state.toast_timer > 0.0 {
        egui::Area::new(egui::Id::new("toast_banner"))
            .anchor(Align2::CENTER_TOP, Vec2::new(0.0, 74.0))
            .show(ctx, |ui| {
                fantasy_frame().show(ui, |ui| {
                    ui.label(RichText::new(&state.toast_text).color(gold()).strong());
                });
            });
    }
    actions
}

fn draw_campfire_select(
    ctx: &Context,
    state: &mut GameState,
    tex_cache: &HudTextureCache,
    actions: &mut HudActions,
) {
    egui::Area::new(egui::Id::new("campfire_title"))
        .anchor(Align2::CENTER_TOP, Vec2::new(0.0, 26.0))
        .show(ctx, |ui| {
            fantasy_frame().show(ui, |ui| {
                ui.vertical_centered(|ui| {
                    ui.label(
                        RichText::new("EMBERCREST: VENGEANCE OF OAKHAVEN")
                            .size(22.0)
                            .color(gold())
                            .strong(),
                    );
                    ui.label(
                        RichText::new("Choose your survivor at the twilight ruins campfire")
                            .color(Color32::from_rgb(220, 214, 198)),
                    );
                });
            });
        });

    egui::Area::new(egui::Id::new("campfire_selector"))
        .anchor(Align2::CENTER_BOTTOM, Vec2::new(0.0, -28.0))
        .show(ctx, |ui| {
            fantasy_frame().show(ui, |ui| {
                ui.horizontal(|ui| {
                    for cls in HeroClassId::ALL {
                        let def = get_hero_class_def(cls);
                        let selected = state.selected_class == cls;
                        let card_frame = Frame::none()
                            .fill(if selected {
                                Color32::from_rgb(66, 56, 86)
                            } else {
                                Color32::from_rgb(38, 38, 52)
                            })
                            .stroke(Stroke::new(
                                if selected { 2.0_f32 } else { 1.0_f32 },
                                if selected { gold() } else { Color32::GRAY },
                            ))
                            .rounding(Rounding::same(6.0))
                            .inner_margin(Margin::same(6.0));
                        let resp = card_frame
                            .show(ui, |ui| {
                                ui.set_min_width(126.0);
                                ui.vertical_centered(|ui| {
                                    draw_portrait(ui, tex_cache, cls, 46.0);
                                    ui.label(
                                        RichText::new(def.name)
                                            .size(12.0)
                                            .color(if selected { gold() } else { Color32::WHITE })
                                            .strong(),
                                    );
                                    ui.label(
                                        RichText::new(format!("[{}]", def.short_role_tag))
                                            .size(10.0)
                                            .color(Color32::from_rgb(212, 200, 174)),
                                    );
                                });
                            })
                            .response
                            .interact(egui::Sense::click());
                        if resp.clicked() {
                            state.selected_class = cls;
                        }
                    }
                });
                ui.add_space(6.0);
                let def = get_hero_class_def(state.selected_class);
                ui.horizontal(|ui| {
                    ui.label(RichText::new(def.role_title).color(gold()).strong());
                    ui.label("—");
                    ui.label(def.tagline);
                    ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                        let begin = egui::Button::new(
                            RichText::new("BEGIN JOURNEY").color(Color32::BLACK).strong(),
                        )
                        .fill(gold());
                        if ui.add_sized([160.0, 34.0], begin).clicked() {
                            actions.begin_class = Some(state.selected_class);
                        }
                    });
                });
            });
        });
}

fn draw_exploration_hud(
    ctx: &Context,
    state: &mut GameState,
    tex_cache: &HudTextureCache,
    actions: &mut HudActions,
) {
    let leader = state.party.slots()[0];
    let def = get_hero_class_def(leader.class_id);
    let hs = &state.combat.hero_states()[0];

    // Top-left hero portrait badge & 3 resource bars + 3 Co-Op party slots.
    egui::Area::new(egui::Id::new("hero_hud"))
        .anchor(Align2::LEFT_TOP, Vec2::new(14.0, 14.0))
        .show(ctx, |ui| {
            fantasy_frame().show(ui, |ui| {
                ui.horizontal(|ui| {
                    draw_portrait(ui, tex_cache, leader.class_id, 52.0);
                    ui.vertical(|ui| {
                        ui.horizontal(|ui| {
                            ui.label(
                                RichText::new(format!("LV {}", leader.level))
                                    .color(gold())
                                    .strong(),
                            );
                            ui.label(RichText::new(def.name).color(Color32::WHITE).strong());
                        });
                        draw_bar(
                            ui,
                            &format!("HP {}/{}", leader.hp as i32, leader.max_hp as i32),
                            leader.hp / leader.max_hp.max(1.0),
                            Color32::from_rgb(74, 178, 72),
                            176.0,
                        );
                        draw_bar(
                            ui,
                            &format!("STM {}/{}", leader.stamina as i32, leader.max_stamina as i32),
                            leader.stamina / leader.max_stamina.max(1.0),
                            Color32::from_rgb(228, 178, 54),
                            176.0,
                        );
                        draw_bar(
                            ui,
                            &format!("MP {}/{}", leader.mana as i32, leader.max_mana as i32),
                            leader.mana / leader.max_mana.max(1.0),
                            Color32::from_rgb(66, 146, 224),
                            176.0,
                        );
                    });
                });
            });
            ui.add_space(6.0);
            for i in 1..4 {
                let s = state.party.slots()[i];
                let pdef = get_hero_class_def(s.class_id);
                let tag = match s.mode {
                    PartySlotMode::Open => "[Open]",
                    PartySlotMode::AiCompanion => pdef.short_role_tag,
                    PartySlotMode::RemotePeer => "PEER",
                    PartySlotMode::LocalPlayer => "YOU",
                };
                fantasy_frame().show(ui, |ui| {
                    ui.horizontal(|ui| {
                        if s.mode != PartySlotMode::Open {
                            draw_portrait(ui, tex_cache, s.class_id, 26.0);
                        }
                        ui.label(RichText::new(format!("P{}: {tag}", i + 1)).color(gold()));
                        if s.mode != PartySlotMode::Open {
                            draw_bar(
                                ui,
                                "",
                                s.hp / s.max_hp.max(1.0),
                                Color32::from_rgb(86, 186, 92),
                                78.0,
                            );
                        }
                    });
                });
            }
        });

    // Top-center compass & clue ledger summary.
    let dx = STRONGHOLD_WORLD_X - leader.pos.x;
    let dz = STRONGHOLD_WORLD_Z - leader.pos.z;
    let sh_dist = (dx * dx + dz * dz).sqrt() as i32;
    egui::Area::new(egui::Id::new("compass_bar"))
        .anchor(Align2::CENTER_TOP, Vec2::new(0.0, 12.0))
        .show(ctx, |ui| {
            fantasy_frame().show(ui, |ui| {
                ui.label(
                    RichText::new(format!(
                        "W   N   NE   E   |   Stronghold: {sh_dist}m   |   Clues {}/9   |   {}g",
                        state.story.collected_clue_count(),
                        state.story.gold()
                    ))
                    .color(gold())
                    .strong(),
                );
            });
        });

    // Top-right quick buttons (shifted left on Web so HTML Fullscreen button never overlaps).
    let right_offset = if cfg!(target_arch = "wasm32") {
        -112.0
    } else {
        -14.0
    };
    egui::Area::new(egui::Id::new("top_right_btns"))
        .anchor(Align2::RIGHT_TOP, Vec2::new(right_offset, 14.0))
        .show(ctx, |ui| {
            fantasy_frame().show(ui, |ui| {
                ui.horizontal(|ui| {
                    if ui.button("Map [M]").clicked() {
                        state.hud.show_map = !state.hud.show_map;
                    }
                    if ui.button("Journal [J]").clicked() {
                        state.hud.show_journal = !state.hud.show_journal;
                    }
                    if ui.button("Skills [K]").clicked() {
                        state.hud.show_skills = !state.hud.show_skills;
                    }
                    if ui.button("Diag [F6]").clicked() {
                        state.hud.show_diagnostics = !state.hud.show_diagnostics;
                    }
                    if ui.button("Settings").clicked() {
                        state.hud.show_settings = !state.hud.show_settings;
                    }
                });
            });
        });

    // Bottom skill / potion / mount hotbar.
    egui::Area::new(egui::Id::new("bottom_hotbar"))
        .anchor(Align2::CENTER_BOTTOM, Vec2::new(0.0, -14.0))
        .show(ctx, |ui| {
            fantasy_frame().show(ui, |ui| {
                ui.horizontal(|ui| {
                    for (i, sname) in def.skill_names.iter().enumerate() {
                        let cd = hs.skill_cooldowns[i];
                        let label = if cd > 0.05 {
                            format!("{} {} ({:.1}s)", i + 1, sname, cd)
                        } else {
                            format!("{} {}", i + 1, sname)
                        };
                        let _ = ui.add_sized([92.0, 32.0], egui::Button::new(label));
                    }
                    let pot_lbl = format!(
                        "Q {}/{}",
                        state.story.potion_charges(),
                        state.story.max_potion_charges()
                    );
                    if ui.add_sized([74.0, 32.0], egui::Button::new(pot_lbl)).clicked() {
                        actions.drink_potion = true;
                    }
                    if ui.button("AI [F2]").clicked() {
                        actions.toggle_ai = true;
                    }
                    if ui.button("Raiders [F3]").clicked() {
                        actions.toggle_raiders = true;
                    }
                    if state.mounts.horse_unlocked() && ui.button("Horse [H]").clicked() {
                        actions.toggle_horse = true;
                    }
                    if state.mounts.drake_unlocked() && ui.button("Drake [G]").clicked() {
                        actions.toggle_drake = true;
                    }
                });
            });
        });

    // Subtitle ticker above hotbar.
    if state.hud.show_subtitles {
        if let Some(bark) = state.dialogue.latest_subtitle() {
            egui::Area::new(egui::Id::new("subtitle_ticker"))
                .anchor(Align2::CENTER_BOTTOM, Vec2::new(0.0, -76.0))
                .show(ctx, |ui| {
                    fantasy_frame().show(ui, |ui| {
                        ui.label(
                            RichText::new(format!("{}: \"{}\"", bark.speaker, bark.text))
                                .color(Color32::from_rgb(245, 236, 206)),
                        );
                    });
                });
        }
    }

    if state.hud.show_map {
        draw_map_window(ctx, state, tex_cache);
    }
    if state.hud.show_journal {
        draw_journal_window(ctx, state);
    }
    if state.hud.show_skills {
        draw_skills_window(ctx, state, actions);
    }
    if let Some(npc_id) = state.hud.active_npc_id {
        draw_npc_dialogue_window(ctx, state, npc_id);
    }

    state
        .touch
        .draw_overlay(ctx, state.mounts.is_airborne(), state.near_interactable());
}

fn draw_map_window(ctx: &Context, state: &mut GameState, tex_cache: &HudTextureCache) {
    let mut open = state.hud.show_map;
    egui::Window::new("World Map & Clue Triangulation [M]")
        .open(&mut open)
        .default_size([560.0, 400.0])
        .show(ctx, |ui| {
            ui.horizontal(|ui| {
                // Hillshaded 256x256 topographic world map scaled to 320x320.
                let map_side = 320.0;
                let (rect, _) = ui.allocate_exact_size(Vec2::splat(map_side), egui::Sense::hover());
                let painter = ui.painter();
                painter.image(
                    tex_cache.world_map.id(),
                    rect,
                    egui::Rect::from_min_max(Pos2::ZERO, Pos2::new(1.0, 1.0)),
                    Color32::WHITE,
                );
                painter.rect_stroke(rect, Rounding::same(4.0), Stroke::new(1.5_f32, gold()));

                let to_map = |wx: f32, wz: f32| -> Pos2 {
                    let u = ((wx + WORLD_HALF_EXTENT) / WORLD_SIZE_METERS).clamp(0.0, 1.0);
                    let v = ((wz + WORLD_HALF_EXTENT) / WORLD_SIZE_METERS).clamp(0.0, 1.0);
                    Pos2::new(rect.left() + u * rect.width(), rect.top() + v * rect.height())
                };

                // 3-Clue NE triangulation cone toward Stronghold.
                if state.story.has_triangulation_cone() {
                    let origin = to_map(state.party.slots()[0].pos.x, state.party.slots()[0].pos.z);
                    let sh = to_map(STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
                    let dir = (sh - origin).normalized();
                    let perp = Vec2::new(-dir.y, dir.x);
                    let len = (sh - origin).length().max(40.0);
                    let left_pt = origin + dir * len - perp * (len * 0.24);
                    let right_pt = origin + dir * len + perp * (len * 0.24);
                    painter.add(egui::Shape::convex_polygon(
                        vec![origin, left_pt, right_pt],
                        Color32::from_rgba_unmultiplied(245, 192, 66, 46),
                        Stroke::new(1.0_f32, Color32::from_rgba_unmultiplied(245, 192, 66, 130)),
                    ));
                }

                // Settlements.
                for s in state.settlements.settlements() {
                    let p = to_map(s.center.x, s.center.z);
                    let col = if s.discovered {
                        Color32::from_rgb(92, 224, 118)
                    } else {
                        Color32::from_rgb(168, 168, 178)
                    };
                    painter.circle_filled(p, 4.5, col);
                    painter.circle_stroke(p, 4.5, Stroke::new(1.0_f32, Color32::BLACK));
                }

                // Camps (revealed or cleared).
                if state.story.regional_camps_revealed() || state.camps.cleared_count() > 0 {
                    for c in state.camps.camps() {
                        let p = to_map(c.center.x, c.center.z);
                        let col = if c.cleared {
                            Color32::from_rgb(120, 120, 132)
                        } else {
                            Color32::from_rgb(232, 74, 62)
                        };
                        painter.circle_filled(p, 3.2, col);
                    }
                }

                // Ashfang Stronghold marker (NE).
                if state.story.is_stronghold_pinpointed() {
                    let sh = to_map(STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
                    painter.circle_filled(sh, 7.0, Color32::from_rgb(255, 76, 48));
                    painter.circle_stroke(sh, 7.0, Stroke::new(2.0_f32, gold()));
                }

                // Player marker (gold dot + facing tick).
                let leader = state.party.slots()[0];
                let pp = to_map(leader.pos.x, leader.pos.z);
                let tip = Pos2::new(pp.x + leader.yaw.sin() * 10.0, pp.y + leader.yaw.cos() * 10.0);
                painter.line_segment([pp, tip], Stroke::new(2.0_f32, gold()));
                painter.circle_filled(pp, 4.5, gold());
                painter.circle_stroke(pp, 4.5, Stroke::new(1.2_f32, Color32::BLACK));

                ui.add_space(10.0);
                ui.vertical(|ui| {
                    ui.label(
                        RichText::new(format!(
                            "Settlements: {}/{}",
                            state.settlements.discovered_count(),
                            state.settlements.settlements().len()
                        ))
                        .color(gold()),
                    );
                    ui.label(format!(
                        "Camps Cleared: {}/{}",
                        state.camps.cleared_count(),
                        state.camps.camps().len()
                    ));
                    ui.label(format!(
                        "Clues: {}/9  ({})",
                        state.story.collected_clue_count(),
                        if state.story.is_stronghold_seal_broken() {
                            "SEAL SHATTERED"
                        } else {
                            "SEALED"
                        }
                    ));
                    ui.separator();
                    for s in state.settlements.settlements() {
                        let mark = if s.discovered { "[Found]" } else { "[?]" };
                        ui.label(format!("{mark} {}", s.name));
                    }
                });
            });
        });
    state.hud.show_map = open;
}

fn draw_journal_window(ctx: &Context, state: &mut GameState) {
    let mut open = state.hud.show_journal;
    egui::Window::new("Quest Journal & Clue Ledger [J]")
        .open(&mut open)
        .default_size([500.0, 340.0])
        .show(ctx, |ui| {
            egui::ScrollArea::vertical().show(ui, |ui| {
                ui.label(RichText::new("Active & Available Quests").color(gold()).strong());
                for q in state.story.quests() {
                    let st = match q.status {
                        QuestStatus::Locked => "Locked",
                        QuestStatus::Available => "Available",
                        QuestStatus::Active => "Active",
                        QuestStatus::ReadyToTurnIn => "Ready!",
                        QuestStatus::Completed => "Done",
                    };
                    ui.label(format!(
                        "[{st}] {} ({}/{})",
                        q.title, q.current_count, q.required_count
                    ));
                }
                ui.separator();
                ui.label(RichText::new("Clue Relics").color(gold()).strong());
                for c in state.story.clues() {
                    let tag = if c.collected { "[X]" } else { "[ ]" };
                    ui.label(format!("{tag} {}", c.name));
                }
            });
        });
    state.hud.show_journal = open;
}

fn draw_skills_window(ctx: &Context, state: &mut GameState, actions: &mut HudActions) {
    let mut open = state.hud.show_skills;
    egui::Window::new("Skill Tree & 9-Weapon Loadout [K]")
        .open(&mut open)
        .default_size([560.0, 380.0])
        .show(ctx, |ui| {
            let hs = &mut state.combat.hero_states_mut()[0];
            ui.label(
                RichText::new(format!("Available Skill Points: {}", hs.skill_points))
                    .color(gold())
                    .strong(),
            );
            ui.columns(3, |cols| {
                let branches = [
                    SkillBranch::MartialMastery,
                    SkillBranch::ArcaneAndFaith,
                    SkillBranch::RiderAndBeastbond,
                ];
                for (ci, br) in branches.iter().enumerate() {
                    cols[ci].label(RichText::new(SkillTree::branch_name(*br)).color(gold()));
                    for node in ALL_SKILL_NODES.iter().filter(|n| n.branch == *br) {
                        let unlocked = hs.skill_tree.is_unlocked(node.id);
                        let lbl = if unlocked {
                            format!("[OK] {}", node.name)
                        } else {
                            format!("{} ({} SP)", node.name, node.cost)
                        };
                        let btn = egui::Button::new(lbl);
                        if cols[ci].add_enabled(!unlocked, btn).clicked() {
                            let _ = hs.skill_tree.unlock(node.id, &mut hs.skill_points);
                        }
                        cols[ci].label(RichText::new(node.desc).small());
                    }
                }
            });
            ui.separator();
            ui.label(RichText::new("Weapon Loadout (9 Weapons)").color(gold()).strong());
            let equipped = hs.weapon_id;
            ui.horizontal_wrapped(|ui| {
                for w in get_all_weapons() {
                    let is_eq = w.id == equipped;
                    let tier = state.story.weapon_forge_tier(w.id);
                    let lbl = if is_eq {
                        format!("* {} (T{tier})", w.short_name)
                    } else {
                        format!("{} (T{tier})", w.short_name)
                    };
                    if ui.button(lbl).clicked() {
                        actions.equip_weapon = Some(w.id);
                    }
                }
            });
        });
    state.hud.show_skills = open;
}

fn draw_npc_dialogue_window(ctx: &Context, state: &mut GameState, npc_id: i32) {
    let Some(npc) = state.npcs.find_by_id(npc_id).cloned() else {
        state.hud.active_npc_id = None;
        return;
    };
    let mut open = true;
    egui::Window::new(format!("{} — {}", npc.name, npc.title))
        .open(&mut open)
        .default_size([400.0, 220.0])
        .show(ctx, |ui| {
            if let Some(q) = state.story.find_quest_for_npc(&npc).cloned() {
                ui.label(RichText::new(&q.title).color(gold()).strong());
                ui.label(&q.giver_dialogue);
                ui.add_space(6.0);
                if q.status == QuestStatus::Available && ui.button("Accept Quest").clicked() {
                    state.story.accept_quest(q.id);
                    state.story.sync_npc_beacons(&mut state.npcs);
                } else if q.status == QuestStatus::ReadyToTurnIn
                    && ui.button("Turn In Quest").clicked()
                {
                    if let Some((_xp, msg)) = state.story.turn_in_quest(q.id) {
                        state.push_toast(msg, 3.6);
                    }
                    state.story.sync_npc_beacons(&mut state.npcs);
                }
            }
            ui.separator();
            match npc.archetype {
                NpcArchetype::StoutBlacksmith => {
                    let wid = state.combat.hero_states()[0].weapon_id;
                    if ui.button("Forge Equipped Weapon").clicked() {
                        match state.story.forge_upgrade_weapon(wid) {
                            Ok(msg) => state.push_toast(msg, 3.0),
                            Err(e) => state.push_toast(e, 2.5),
                        }
                    }
                }
                NpcArchetype::MeadowHerbalist => {
                    if ui.button("Upgrade Healing Potion Flask").clicked() {
                        match state.story.upgrade_healing_potion() {
                            Ok(msg) => state.push_toast(msg, 3.0),
                            Err(e) => state.push_toast(e, 2.5),
                        }
                    }
                }
                NpcArchetype::WayfinderScout => {
                    if ui.button("Reveal Regional Ashfang Camps").clicked() {
                        match state.story.reveal_regional_camps() {
                            Ok(msg) => state.push_toast(msg, 3.0),
                            Err(e) => state.push_toast(e, 2.5),
                        }
                    }
                }
                _ => {}
            }
        });
    if !open {
        state.hud.active_npc_id = None;
    }
}

fn draw_diagnostics_window(ctx: &Context, state: &mut GameState) {
    let mut open = state.hud.show_diagnostics;
    let (ogg, atlas, proc_ph) = state.audio.asset_source_counts();
    egui::Window::new("Audio & Engine Diagnostics [F6]")
        .open(&mut open)
        .default_size([360.0, 190.0])
        .show(ctx, |ui| {
            ui.label(format!("FPS Estimate: {:.1}", state.fps_estimate));
            ui.label(format!("Tick: {}", state.tick));
            ui.label(format!("Active Mixer Voices: {}", state.mixer.active_voice_count()));
            ui.separator();
            ui.label(RichText::new("Audio Asset Sources").color(gold()).strong());
            ui.label(format!("OGG Files Loaded: {ogg}"));
            ui.label(format!("Weapon Atlas Slices (CSV): {atlas}"));
            ui.label(format!("Procedural Placeholders: {proc_ph}"));
        });
    state.hud.show_diagnostics = open;
}

fn draw_settings_window(ctx: &Context, state: &mut GameState, actions: &mut HudActions) {
    let mut open = state.hud.show_settings;
    egui::Window::new("Settings & App Updates [Esc]")
        .open(&mut open)
        .default_size([400.0, 420.0])
        .show(ctx, |ui| {
            ui.label(RichText::new("Graphics & Controls").color(gold()).strong());
            ui.horizontal(|ui| {
                if ui
                    .selectable_label(
                        state.graphics_tier == GraphicsTier::DesktopHigh,
                        "Desktop High (2048px)",
                    )
                    .clicked()
                {
                    state.graphics_tier = GraphicsTier::DesktopHigh;
                    actions.apply_graphics_tier = Some(GraphicsTier::DesktopHigh);
                }
                if ui
                    .selectable_label(
                        state.graphics_tier == GraphicsTier::MobileWebBalanced,
                        "Balanced (1024px)",
                    )
                    .clicked()
                {
                    state.graphics_tier = GraphicsTier::MobileWebBalanced;
                    actions.apply_graphics_tier = Some(GraphicsTier::MobileWebBalanced);
                }
            });
            ui.checkbox(&mut state.hud.fxaa_enabled, "FXAA Anti-Aliasing");
            ui.checkbox(&mut state.hud.bloom_enabled, "Warm Bloom");
            ui.checkbox(&mut state.hud.outlines_enabled, "Chibi Ink Outlines");
            ui.checkbox(&mut state.hud.show_subtitles, "Dialogue Subtitles");
            ui.checkbox(&mut state.touch.manual_override, "Force Touch HUD [F8]");

            ui.separator();
            ui.label(RichText::new("Audio Buses (4-Bus Mixer)").color(gold()).strong());
            let vols = state.mixer.bus_volumes();
            let bus_defs = [
                (AudioBusKind::Music, "Music"),
                (AudioBusKind::Ambience, "Ambience"),
                (AudioBusKind::Sfx, "SFX"),
                (AudioBusKind::Voice, "Voice"),
            ];
            for (i, (kind, name)) in bus_defs.iter().enumerate() {
                let mut v = vols[i];
                if ui.add(egui::Slider::new(&mut v, 0.0..=1.0).text(*name)).changed() {
                    state.set_bus_volume(*kind, v);
                }
            }
            if ui
                .button(if state.mixer.is_muted() {
                    "Unmute Master [F9]"
                } else {
                    "Mute Master [F9]"
                })
                .clicked()
            {
                state.toggle_mute();
            }

            ui.separator();
            ui.label(RichText::new("Save & Load").color(gold()).strong());
            ui.horizontal(|ui| {
                if ui.button("Quick Save [F5]").clicked() {
                    actions.trigger_quick_save = true;
                }
                if ui.button("Quick Load [F7]").clicked() {
                    actions.trigger_quick_load = true;
                }
            });

            ui.separator();
            ui.label(RichText::new("App Updates").color(gold()).strong());
            ui.label(format!("Installed: v{}", state.updater.installed_version()));
            let latest = state.updater.latest_version();
            ui.label(format!(
                "Latest: {}",
                if latest.is_empty() { "Unknown" } else { latest }
            ));
            ui.label(format!("Status: {}", state.updater.status_label()));
            let mut auto = state.updater.is_auto_update_enabled();
            if ui.checkbox(&mut auto, "Auto-Update").changed() {
                state.updater.set_auto_update_enabled(auto);
            }
            if ui.button("Check for Updates").clicked() {
                actions.trigger_update_check = true;
            }
        });
    state.hud.show_settings = open;
}
