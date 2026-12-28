use std::collections::HashSet;

use embercrest_core::config::WORLD_SEED;
use embercrest_core::types::{AshfangTier, NpcArchetype, WeaponId};
use embercrest_story::dialogue::{EnemyBarkTrigger, HeroBarkTrigger, ProceduralDialogueEngine};
use embercrest_story::save::{deserialize_snapshot, serialize_snapshot, SaveSnapshot};
use embercrest_story::story::{QuestStatus, VengeanceStoryManager};
use embercrest_world::camps::{CampBuilder, CampZone};
use embercrest_world::npcs::NpcManager;
use embercrest_world::settlements::SettlementBuilder;
use embercrest_world::world_gen::WorldGen;

#[test]
fn npcs_quests_forging_potions_and_triangulation() {
    let mut world = WorldGen::new(WORLD_SEED);
    let mut sb = SettlementBuilder::new();
    sb.build_layout(&mut world);
    world.finalize_layout();

    let mut npcs = NpcManager::new();
    npcs.build_layout(&world, &sb);
    let archs: HashSet<_> = npcs.npcs().iter().map(|u| u.archetype).collect();
    assert_eq!(archs.len(), 6);

    let mut story = VengeanceStoryManager::new();
    story.sync_npc_beacons(&mut npcs);

    assert!(story.accept_quest(0));
    story.on_camp_cleared(CampZone::OuterScout);
    assert_eq!(
        story.find_quest_by_id(0).map(|q| q.status),
        Some(QuestStatus::ReadyToTurnIn)
    );
    let (xp, _) = story.turn_in_quest(0).expect("quest 0 turn-in");
    assert!(xp > 0 && story.collected_clue_count() >= 1);

    // Blacksmith weapon forging Tier I -> II.
    story.add_gold(200);
    story.add_blueprints(1);
    assert!(story
        .forge_upgrade_weapon(WeaponId::BroadswordAndShield)
        .is_ok());
    assert_eq!(story.weapon_forge_tier(WeaponId::BroadswordAndShield), 2);
    assert!(story.weapon_forge_damage_mult(WeaponId::BroadswordAndShield) > 1.15);

    // Herbalist Q potion upgrade & drink.
    assert!(story.upgrade_healing_potion().is_ok());
    assert_eq!(story.max_potion_charges(), 4);
    assert!(story.potion_heal_amount() >= 75.0);
    let mut hp = 50.0;
    assert!(story.drink_healing_potion(&mut hp, 200.0));
    assert!(hp >= 124.0);

    // Triangulation milestones: 3 = cone, 6 = pinpoint + drake quest, 9 = seal broken.
    while story.collected_clue_count() < 3 {
        story.collect_next_uncollected_clue();
    }
    assert!(story.has_triangulation_cone() && !story.is_stronghold_pinpointed());
    while story.collected_clue_count() < 6 {
        story.collect_next_uncollected_clue();
    }
    assert!(story.is_stronghold_pinpointed());
    assert_eq!(
        story.find_quest_by_id(5).map(|q| q.status),
        Some(QuestStatus::Available)
    );
    while story.collected_clue_count() < 9 {
        story.collect_next_uncollected_clue();
    }
    assert!(story.is_stronghold_seal_broken());

    story.on_enemy_defeated(AshfangTier::WarlordMalakor);
    assert!(story.epilogue_triggered());
}

#[test]
fn procedural_dialogue_and_quest_stress_test() {
    let mut world = WorldGen::new(WORLD_SEED);
    let mut sb = SettlementBuilder::new();
    sb.build_layout(&mut world);
    let mut cb = CampBuilder::new();
    cb.build_layout(&mut world, &sb);
    world.finalize_layout();

    let mut eng = ProceduralDialogueEngine::new(0x1234_5678);
    let mut unique_parries = HashSet::new();
    let mut generated_quests = Vec::new();

    for i in 0..200u64 {
        eng.seed(10_000 + i * 31);
        let h_trig = HeroBarkTrigger::ALL[(i as usize) % HeroBarkTrigger::ALL.len()];
        let h_line = eng.generate_hero_bark(h_trig, "Greatsword");
        assert!(!h_line.is_empty());
        assert!(!h_line.contains('{') && !h_line.contains('}'));

        let tier = AshfangTier::ALL[(i as usize) % AshfangTier::ALL.len()];
        let e_trig = EnemyBarkTrigger::ALL[(i as usize) % EnemyBarkTrigger::ALL.len()];
        let e_line = eng.generate_enemy_bark(tier, e_trig);
        assert!(!e_line.is_empty());
        assert!(!e_line.contains('{') && !e_line.contains('}'));

        let arch = NpcArchetype::ALL[(i as usize) % NpcArchetype::ALL.len()];
        let village = &sb.settlements()[(i as usize) % sb.settlements().len()];
        let g_line = eng.generate_npc_greeting(arch, &village.name);
        assert!(!g_line.is_empty());
        assert!(!g_line.contains('{') && !g_line.contains('}'));

        let q = eng.generate_procedural_village_quest(100 + i as i32, arch, village, cb.camps());
        assert_eq!(q.village_id, Some(village.id));
        assert!(q.target_pos.is_finite());
        assert!(q.reward_xp > 0 && q.reward_gold > 0);
        assert!(!q.description.contains('{') && !q.giver_dialogue.contains('{'));
        if i < 5 {
            generated_quests.push(q);
        }
    }

    // Anti-repetition diversity >= 70% over 20 consecutive triggers.
    let mut div_eng = ProceduralDialogueEngine::new(0xABCD_EF01);
    for _ in 0..20 {
        unique_parries
            .insert(div_eng.generate_hero_bark(HeroBarkTrigger::TimedParryRiposte, "Sword"));
    }
    assert!(unique_parries.len() >= 14);

    // SaveSnapshot lossless JSON roundtrip including generated procedural quests.
    let snap = SaveSnapshot {
        gold: 420,
        clue_mask: 0b0001_0111,
        horse_unlocked: true,
        quests: generated_quests,
        ..SaveSnapshot::default()
    };
    let json = serialize_snapshot(&snap).expect("serialize snapshot");
    let loaded = deserialize_snapshot(&json).expect("deserialize snapshot");
    assert_eq!(snap, loaded);
}
