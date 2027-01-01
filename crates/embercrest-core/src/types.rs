use glam::Vec3;
use serde::{Deserialize, Serialize};

pub const ASHFANG_TIER_COUNT: usize = 6;
pub const NPC_ARCHETYPE_COUNT: usize = 6;
pub const WEAPON_COUNT: usize = 9;

/// Axis-aligned bounding box used for world/settlement/camp collisions.
#[derive(Clone, Copy, Debug, Default, PartialEq, Serialize, Deserialize)]
pub struct ColliderAabb {
    pub min: Vec3,
    pub max: Vec3,
}

impl ColliderAabb {
    pub const fn new(min: Vec3, max: Vec3) -> Self {
        Self { min, max }
    }
}

/// Ashfang Legion enemy tiers (Tier 0..5, with Warlord Malakor as boss).
#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum AshfangTier {
    #[default]
    RaiderScout = 0,
    CinderbowMarksman = 1,
    IronhideShieldBrute = 2,
    HexPyreCultist = 3,
    DreadBoarOutrider = 4,
    WarlordMalakor = 5,
}

impl AshfangTier {
    pub const ALL: [AshfangTier; ASHFANG_TIER_COUNT] = [
        AshfangTier::RaiderScout,
        AshfangTier::CinderbowMarksman,
        AshfangTier::IronhideShieldBrute,
        AshfangTier::HexPyreCultist,
        AshfangTier::DreadBoarOutrider,
        AshfangTier::WarlordMalakor,
    ];

    pub const fn from_u8(id: u8) -> Self {
        match id {
            1 => AshfangTier::CinderbowMarksman,
            2 => AshfangTier::IronhideShieldBrute,
            3 => AshfangTier::HexPyreCultist,
            4 => AshfangTier::DreadBoarOutrider,
            5 => AshfangTier::WarlordMalakor,
            _ => AshfangTier::RaiderScout,
        }
    }

    pub const fn name(self) -> &'static str {
        match self {
            AshfangTier::RaiderScout => "Ashfang Raider Scout",
            AshfangTier::CinderbowMarksman => "Cinderbow Marksman",
            AshfangTier::IronhideShieldBrute => "Ironhide Shield-Brute",
            AshfangTier::HexPyreCultist => "Hex-Pyre Cultist",
            AshfangTier::DreadBoarOutrider => "Dread-Boar Outrider",
            AshfangTier::WarlordMalakor => "Warlord Malakor",
        }
    }
}

/// Village quest-giving NPC archetypes across Embercrest.
#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum NpcArchetype {
    #[default]
    VillageElder = 0,
    StoutBlacksmith = 1,
    WayfinderScout = 2,
    MeadowHerbalist = 3,
    TownGuildmaster = 4,
    SkyCragDragonKeeper = 5,
}

impl NpcArchetype {
    pub const ALL: [NpcArchetype; NPC_ARCHETYPE_COUNT] = [
        NpcArchetype::VillageElder,
        NpcArchetype::StoutBlacksmith,
        NpcArchetype::WayfinderScout,
        NpcArchetype::MeadowHerbalist,
        NpcArchetype::TownGuildmaster,
        NpcArchetype::SkyCragDragonKeeper,
    ];

    pub const fn from_u8(id: u8) -> Self {
        match id {
            1 => NpcArchetype::StoutBlacksmith,
            2 => NpcArchetype::WayfinderScout,
            3 => NpcArchetype::MeadowHerbalist,
            4 => NpcArchetype::TownGuildmaster,
            5 => NpcArchetype::SkyCragDragonKeeper,
            _ => NpcArchetype::VillageElder,
        }
    }

    pub const fn name(self) -> &'static str {
        match self {
            NpcArchetype::VillageElder => "Village Elder",
            NpcArchetype::StoutBlacksmith => "Stout Blacksmith",
            NpcArchetype::WayfinderScout => "Wayfinder Scout",
            NpcArchetype::MeadowHerbalist => "Meadow Herbalist",
            NpcArchetype::TownGuildmaster => "Town Guildmaster",
            NpcArchetype::SkyCragDragonKeeper => "Dragon-Keeper",
        }
    }
}

/// Overhead quest beacon displayed above NPCs.
#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum QuestBeacon {
    #[default]
    None = 0,
    GoldStory = 1,
    SilverSide = 2,
    TurnIn = 3,
}

/// Canonical 9 equippable weapon identifiers.
#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum WeaponId {
    #[default]
    BroadswordAndShield = 0,
    Greatsword = 1,
    TwinCurvedSabers = 2,
    RecurveBow = 3,
    WingedMaceAndOrb = 4,
    PolearmHalberd = 5,
    CrystalStaff = 6,
    LuteWandAndRapier = 7,
    RunedWarHammer = 8,
}

impl WeaponId {
    pub const ALL: [WeaponId; WEAPON_COUNT] = [
        WeaponId::BroadswordAndShield,
        WeaponId::Greatsword,
        WeaponId::TwinCurvedSabers,
        WeaponId::RecurveBow,
        WeaponId::WingedMaceAndOrb,
        WeaponId::PolearmHalberd,
        WeaponId::CrystalStaff,
        WeaponId::LuteWandAndRapier,
        WeaponId::RunedWarHammer,
    ];

    pub const fn from_u8(id: u8) -> Self {
        match id {
            1 => WeaponId::Greatsword,
            2 => WeaponId::TwinCurvedSabers,
            3 => WeaponId::RecurveBow,
            4 => WeaponId::WingedMaceAndOrb,
            5 => WeaponId::PolearmHalberd,
            6 => WeaponId::CrystalStaff,
            7 => WeaponId::LuteWandAndRapier,
            8 => WeaponId::RunedWarHammer,
            _ => WeaponId::BroadswordAndShield,
        }
    }
}
