use std::collections::HashSet;

use embercrest_core::config::WORLD_SEED;
use embercrest_core::types::AshfangTier;
use embercrest_world::camps::{CampBuilder, CampZone};
use embercrest_world::npcs::NpcManager;
use embercrest_world::settlements::{SettlementBuilder, SettlementTier};
use embercrest_world::world_gen::WorldGen;

#[test]
fn open_world_villages_bridges_camps_and_stronghold() {
    let mut w1 = WorldGen::new(WORLD_SEED);
    let mut w2 = WorldGen::new(WORLD_SEED);
    let h1 = w1.sample_height(120.0, -240.0);
    let h2 = w2.sample_height(120.0, -240.0);
    assert!((h1 - h2).abs() < 1e-5);

    let mut sb = SettlementBuilder::new();
    sb.build_layout(&mut w1);
    let mut cb = CampBuilder::new();
    cb.build_layout(&mut w1, &sb);
    w1.finalize_layout();

    // Ensure w2 produces same layout height check.
    let mut sb2 = SettlementBuilder::new();
    sb2.build_layout(&mut w2);
    w2.finalize_layout();
    assert_eq!(w1.bridges().len(), w2.bridges().len());

    assert_eq!(sb.settlements().len(), 9);
    let hamlets = sb
        .settlements()
        .iter()
        .filter(|s| s.tier == SettlementTier::SmallHamlet)
        .count();
    let markets = sb
        .settlements()
        .iter()
        .filter(|s| s.tier == SettlementTier::MediumMarket)
        .count();
    let hubs = sb
        .settlements()
        .iter()
        .filter(|s| {
            matches!(
                s.tier,
                SettlementTier::WalledBastion | SettlementTier::SkyCragSanctuary
            )
        })
        .count();
    assert_eq!((hamlets, markets, hubs), (4, 3, 2));
    assert!(!w1.bridges().is_empty());
    assert!(cb.stronghold_camp_id().is_some());

    let mut found_malakor = false;
    let mut max_outer_tier = 0u8;
    let mut max_perim_tier = 0u8;
    for camp in cb.camps() {
        for sp in &camp.spawns {
            if sp.tier == AshfangTier::WarlordMalakor {
                found_malakor = true;
            }
            let tier_num = sp.tier as u8;
            if camp.zone == CampZone::OuterScout && tier_num > max_outer_tier {
                max_outer_tier = tier_num;
            }
            if camp.zone == CampZone::PerimeterWarCamp && tier_num > max_perim_tier {
                max_perim_tier = tier_num;
            }
        }
    }
    assert!(found_malakor);
    assert!(max_perim_tier >= max_outer_tier && max_perim_tier >= 3);
}

#[test]
fn all_six_npc_archetypes_populated() {
    let mut w = WorldGen::new(WORLD_SEED);
    let mut sb = SettlementBuilder::new();
    sb.build_layout(&mut w);
    w.finalize_layout();

    let mut npcs = NpcManager::new();
    npcs.build_layout(&w, &sb);
    let seen: HashSet<_> = npcs.npcs().iter().map(|u| u.archetype).collect();
    assert_eq!(seen.len(), 6);
}

#[test]
fn world_map_rgba_buffer_valid() {
    let w = WorldGen::new(WORLD_SEED);
    let rgba = w.generate_world_map_rgba(64);
    assert_eq!(rgba.len(), 64 * 64 * 4);
    assert!(rgba.iter().skip(3).step_by(4).all(|&a| a == 255));
}
