use serde::{Deserialize, Serialize};

pub const WEAPON_ATLAS_OGG_PATH: &str = "assets/audio/sfx/9weapons_36takes.ogg";
pub const WEAPON_ATLAS_CSV_PATH: &str = "assets/audio/sfx/9weapons_36takes_cuesheet.csv";

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum MusicTrackId {
    #[default]
    Exploration = 0,
    Combat = 1,
    Boss = 2,
}

impl MusicTrackId {
    pub const ALL: [MusicTrackId; 3] = [
        MusicTrackId::Exploration,
        MusicTrackId::Combat,
        MusicTrackId::Boss,
    ];

    pub const fn rel_path(self) -> &'static str {
        match self {
            MusicTrackId::Exploration => "assets/audio/music/exploration_loop.ogg",
            MusicTrackId::Combat => "assets/audio/music/combat_loop.ogg",
            MusicTrackId::Boss => "assets/audio/music/boss_loop.ogg",
        }
    }
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum AmbienceId {
    #[default]
    ForestWind = 0,
    VillageForge = 1,
    MagicShimmer = 2,
    StrongholdLava = 3,
}

impl AmbienceId {
    pub const ALL: [AmbienceId; 4] = [
        AmbienceId::ForestWind,
        AmbienceId::VillageForge,
        AmbienceId::MagicShimmer,
        AmbienceId::StrongholdLava,
    ];

    pub const fn rel_path(self) -> &'static str {
        match self {
            AmbienceId::ForestWind => "assets/audio/ambience/forest_wind.ogg",
            AmbienceId::VillageForge => "assets/audio/ambience/village_forge.ogg",
            AmbienceId::MagicShimmer => "assets/audio/ambience/magic_shimmer.ogg",
            AmbienceId::StrongholdLava => "assets/audio/ambience/stronghold_lava.ogg",
        }
    }
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum SfxId {
    #[default]
    SwordSlash01 = 0,
    SwordSlash02 = 1,
    ParryPing = 2,
    BlockThud = 3,
    BowTwang = 4,
    SpellCast = 5,
    HealChime = 6,
    HorseHoof01 = 7,
    HorseHoof02 = 8,
    DragonWingbeat = 9,
    DrakefireRoar = 10,
    QuestComplete = 11,
    LevelUp = 12,
}

impl SfxId {
    pub const ALL: [SfxId; 13] = [
        SfxId::SwordSlash01,
        SfxId::SwordSlash02,
        SfxId::ParryPing,
        SfxId::BlockThud,
        SfxId::BowTwang,
        SfxId::SpellCast,
        SfxId::HealChime,
        SfxId::HorseHoof01,
        SfxId::HorseHoof02,
        SfxId::DragonWingbeat,
        SfxId::DrakefireRoar,
        SfxId::QuestComplete,
        SfxId::LevelUp,
    ];

    pub const fn rel_path(self) -> &'static str {
        match self {
            SfxId::SwordSlash01 => "assets/audio/sfx/sword_slash_01.ogg",
            SfxId::SwordSlash02 => "assets/audio/sfx/sword_slash_02.ogg",
            SfxId::ParryPing => "assets/audio/sfx/parry_ping.ogg",
            SfxId::BlockThud => "assets/audio/sfx/block_thud.ogg",
            SfxId::BowTwang => "assets/audio/sfx/bow_twang.ogg",
            SfxId::SpellCast => "assets/audio/sfx/spell_cast.ogg",
            SfxId::HealChime => "assets/audio/sfx/heal_chime.ogg",
            SfxId::HorseHoof01 => "assets/audio/sfx/horse_hoof_01.ogg",
            SfxId::HorseHoof02 => "assets/audio/sfx/horse_hoof_02.ogg",
            SfxId::DragonWingbeat => "assets/audio/sfx/dragon_wingbeat.ogg",
            SfxId::DrakefireRoar => "assets/audio/sfx/drakefire_roar.ogg",
            SfxId::QuestComplete => "assets/audio/sfx/quest_complete.ogg",
            SfxId::LevelUp => "assets/audio/sfx/level_up.ogg",
        }
    }
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum VoiceCueId {
    #[default]
    HeroBlip01 = 0,
    HeroParry01 = 1,
    HeroDrake01 = 2,
    NpcElder01 = 3,
    NpcBlacksmith01 = 4,
    NpcScout01 = 5,
    NpcHerbalist01 = 6,
    NpcGuildmaster01 = 7,
    NpcDragonkeeper01 = 8,
    EnemyGrunt01 = 9,
    EnemyAggro01 = 10,
    MalakorPhase2 = 11,
}

impl VoiceCueId {
    pub const ALL: [VoiceCueId; 12] = [
        VoiceCueId::HeroBlip01,
        VoiceCueId::HeroParry01,
        VoiceCueId::HeroDrake01,
        VoiceCueId::NpcElder01,
        VoiceCueId::NpcBlacksmith01,
        VoiceCueId::NpcScout01,
        VoiceCueId::NpcHerbalist01,
        VoiceCueId::NpcGuildmaster01,
        VoiceCueId::NpcDragonkeeper01,
        VoiceCueId::EnemyGrunt01,
        VoiceCueId::EnemyAggro01,
        VoiceCueId::MalakorPhase2,
    ];

    pub const fn rel_path(self) -> &'static str {
        match self {
            VoiceCueId::HeroBlip01 => "assets/audio/voice/hero_blip_01.ogg",
            VoiceCueId::HeroParry01 => "assets/audio/voice/hero_parry_01.ogg",
            VoiceCueId::HeroDrake01 => "assets/audio/voice/hero_drake_01.ogg",
            VoiceCueId::NpcElder01 => "assets/audio/voice/npc_elder_01.ogg",
            VoiceCueId::NpcBlacksmith01 => "assets/audio/voice/npc_blacksmith_01.ogg",
            VoiceCueId::NpcScout01 => "assets/audio/voice/npc_scout_01.ogg",
            VoiceCueId::NpcHerbalist01 => "assets/audio/voice/npc_herbalist_01.ogg",
            VoiceCueId::NpcGuildmaster01 => "assets/audio/voice/npc_guildmaster_01.ogg",
            VoiceCueId::NpcDragonkeeper01 => "assets/audio/voice/npc_dragonkeeper_01.ogg",
            VoiceCueId::EnemyGrunt01 => "assets/audio/voice/enemy_grunt_01.ogg",
            VoiceCueId::EnemyAggro01 => "assets/audio/voice/enemy_aggro_01.ogg",
            VoiceCueId::MalakorPhase2 => "assets/audio/voice/malakor_phase2.ogg",
        }
    }
}
