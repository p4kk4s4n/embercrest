use embercrest_core::math::ColorRgba;
use embercrest_core::rig_contract::{HeroClassId, HERO_CLASS_COUNT};
use serde::{Deserialize, Serialize};

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum PartyRole {
    #[default]
    Tank = 0,
    Striker = 1,
    Scout = 2,
    Arcanist = 3,
    Cleric = 4,
    Bard = 5,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum HeadgearKind {
    #[default]
    None = 0,
    SilverVisoredHelm = 1,
    EmeraldHood = 2,
    StarryWizardHat = 3,
    GoldenHaloCirclet = 4,
    TealFeatheredBeret = 5,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum HairStyleKind {
    #[default]
    ShortTidy = 0,
    SpikyChestnut = 1,
    LongBlonde = 2,
    SoftBob = 3,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum BackGearKind {
    #[default]
    None = 0,
    AzureCape = 1,
    CrimsonScarf = 2,
    ArrowQuiver = 3,
    StarryCloak = 4,
    WhiteGoldMantle = 5,
    ShortBardCape = 6,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum WeaponKind {
    #[default]
    Broadsword = 0,
    CurvedBlade = 1,
    HuntingKnife = 2,
    CrystalStaff = 3,
    WingedMace = 4,
    OrnateLuteWand = 5,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum OffhandKind {
    #[default]
    None = 0,
    CrestShield = 1,
    CurvedBladeOff = 2,
    RecurveBow = 3,
    RadiantOrb = 4,
    SideRapier = 5,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ChibiClassStyle {
    pub skin_color: ColorRgba,
    pub hair_color: ColorRgba,
    pub iris_color: ColorRgba,
    pub torso_color: ColorRgba,
    pub tunic_color: ColorRgba,
    pub trim_color: ColorRgba,
    pub cape_color: ColorRgba,
    pub boot_color: ColorRgba,
    pub weapon_color: ColorRgba,
    pub accent_glow_color: ColorRgba,
    pub torso_metallic: f32,
    pub torso_roughness: f32,
    pub determined_brows: bool,
    pub has_spectacles: bool,
    pub has_robe_skirt: bool,
    pub headgear: HeadgearKind,
    pub hair: HairStyleKind,
    pub back_gear: BackGearKind,
    pub weapon: WeaponKind,
    pub offhand: OffhandKind,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct PlayerClassDef {
    pub id: HeroClassId,
    pub role: PartyRole,
    pub name: &'static str,
    pub role_title: &'static str,
    pub short_role_tag: &'static str,
    pub tagline: &'static str,
    pub lore_blurb: &'static str,
    pub max_hp: f32,
    pub max_stamina: f32,
    pub max_mana: f32,
    pub move_speed: f32,
    pub crit_chance: f32,
    pub guard_stability: f32,
    pub attack_speed: f32,
    pub skill_names: [&'static str; 4],
    pub style: ChibiClassStyle,
}

const ALL_CLASSES: [PlayerClassDef; HERO_CLASS_COUNT] = [
    PlayerClassDef {
        id: HeroClassId::VanguardKnight,
        role: PartyRole::Tank,
        name: "Vanguard Knight",
        role_title: "Tank / Defender",
        short_role_tag: "TANK",
        tagline: "High HP & ironclad guard stability.",
        lore_blurb: "Sworn shield of Oakhaven who holds the line against Ashfang steel.",
        max_hp: 210.0,
        max_stamina: 140.0,
        max_mana: 70.0,
        move_speed: 8.4,
        crit_chance: 0.12,
        guard_stability: 1.45,
        attack_speed: 0.96,
        skill_names: ["Slash", "Parry", "Charge", "Warcry"],
        style: ChibiClassStyle {
            skin_color: ColorRgba::new(246, 208, 178, 255),
            hair_color: ColorRgba::new(88, 56, 36, 255),
            iris_color: ColorRgba::new(42, 118, 212, 255),
            torso_color: ColorRgba::new(196, 206, 220, 255),
            tunic_color: ColorRgba::new(42, 86, 164, 255),
            trim_color: ColorRgba::new(228, 184, 78, 255),
            cape_color: ColorRgba::new(46, 98, 188, 255),
            boot_color: ColorRgba::new(128, 136, 150, 255),
            weapon_color: ColorRgba::new(230, 238, 250, 255),
            accent_glow_color: ColorRgba::new(112, 196, 255, 255),
            torso_metallic: 0.85,
            torso_roughness: 0.28,
            determined_brows: true,
            has_spectacles: false,
            has_robe_skirt: false,
            headgear: HeadgearKind::SilverVisoredHelm,
            hair: HairStyleKind::ShortTidy,
            back_gear: BackGearKind::AzureCape,
            weapon: WeaponKind::Broadsword,
            offhand: OffhandKind::CrestShield,
        },
    },
    PlayerClassDef {
        id: HeroClassId::DuelistStriker,
        role: PartyRole::Striker,
        name: "Duelist Striker",
        role_title: "Martial DPS",
        short_role_tag: "STRIKER",
        tagline: "High crit, rapid twin strikes & agile dodge.",
        lore_blurb: "Swift blade-dancer sworn to carve vengeance through Ashfang ranks.",
        max_hp: 152.0,
        max_stamina: 150.0,
        max_mana: 80.0,
        move_speed: 9.8,
        crit_chance: 0.28,
        guard_stability: 0.92,
        attack_speed: 1.32,
        skill_names: ["Flurry", "Deflect", "Dash Cut", "Crimson"],
        style: ChibiClassStyle {
            skin_color: ColorRgba::new(245, 206, 176, 255),
            hair_color: ColorRgba::new(78, 48, 34, 255),
            iris_color: ColorRgba::new(138, 76, 40, 255),
            torso_color: ColorRgba::new(142, 52, 48, 255),
            tunic_color: ColorRgba::new(82, 52, 38, 255),
            trim_color: ColorRgba::new(218, 172, 78, 255),
            cape_color: ColorRgba::new(186, 44, 46, 255),
            boot_color: ColorRgba::new(76, 48, 36, 255),
            weapon_color: ColorRgba::new(220, 232, 246, 255),
            accent_glow_color: ColorRgba::new(255, 118, 86, 255),
            torso_metallic: 0.14,
            torso_roughness: 0.56,
            determined_brows: true,
            has_spectacles: false,
            has_robe_skirt: false,
            headgear: HeadgearKind::None,
            hair: HairStyleKind::SpikyChestnut,
            back_gear: BackGearKind::CrimsonScarf,
            weapon: WeaponKind::CurvedBlade,
            offhand: OffhandKind::CurvedBladeOff,
        },
    },
    PlayerClassDef {
        id: HeroClassId::ForestRanger,
        role: PartyRole::Scout,
        name: "Forest Ranger",
        role_title: "Ranged / Scout",
        short_role_tag: "SCOUT",
        tagline: "Long-range precision & highest trail speed.",
        lore_blurb: "Tracker of Briarwood paths whose keen eye spots every ambush.",
        max_hp: 148.0,
        max_stamina: 145.0,
        max_mana: 95.0,
        move_speed: 10.4,
        crit_chance: 0.24,
        guard_stability: 0.85,
        attack_speed: 1.18,
        skill_names: ["Arrow", "Snipe", "Vault", "Track"],
        style: ChibiClassStyle {
            skin_color: ColorRgba::new(246, 212, 182, 255),
            hair_color: ColorRgba::new(112, 72, 42, 255),
            iris_color: ColorRgba::new(74, 164, 62, 255),
            torso_color: ColorRgba::new(78, 134, 62, 255),
            tunic_color: ColorRgba::new(108, 78, 48, 255),
            trim_color: ColorRgba::new(152, 108, 58, 255),
            cape_color: ColorRgba::new(68, 128, 58, 255),
            boot_color: ColorRgba::new(96, 66, 42, 255),
            weapon_color: ColorRgba::new(196, 212, 224, 255),
            accent_glow_color: ColorRgba::new(148, 232, 124, 255),
            torso_metallic: 0.06,
            torso_roughness: 0.72,
            determined_brows: false,
            has_spectacles: false,
            has_robe_skirt: false,
            headgear: HeadgearKind::EmeraldHood,
            hair: HairStyleKind::ShortTidy,
            back_gear: BackGearKind::ArrowQuiver,
            weapon: WeaponKind::HuntingKnife,
            offhand: OffhandKind::RecurveBow,
        },
    },
    PlayerClassDef {
        id: HeroClassId::ElementalArcanist,
        role: PartyRole::Arcanist,
        name: "Elemental Arcanist",
        role_title: "Controller / Mage",
        short_role_tag: "ARCANIST",
        tagline: "Massive AoE spell power & mana ward.",
        lore_blurb: "Scholar of starfire who turns Oakhaven ashes into arcane storms.",
        max_hp: 128.0,
        max_stamina: 100.0,
        max_mana: 165.0,
        move_speed: 8.9,
        crit_chance: 0.18,
        guard_stability: 0.80,
        attack_speed: 0.98,
        skill_names: ["Frost", "Nova", "Blink", "Ward"],
        style: ChibiClassStyle {
            skin_color: ColorRgba::new(246, 216, 192, 255),
            hair_color: ColorRgba::new(76, 48, 38, 255),
            iris_color: ColorRgba::new(68, 122, 198, 255),
            torso_color: ColorRgba::new(66, 62, 136, 255),
            tunic_color: ColorRgba::new(54, 48, 112, 255),
            trim_color: ColorRgba::new(240, 196, 82, 255),
            cape_color: ColorRgba::new(86, 72, 148, 255),
            boot_color: ColorRgba::new(68, 48, 40, 255),
            weapon_color: ColorRgba::new(122, 78, 48, 255),
            accent_glow_color: ColorRgba::new(92, 226, 255, 255),
            torso_metallic: 0.16,
            torso_roughness: 0.56,
            determined_brows: false,
            has_spectacles: true,
            has_robe_skirt: true,
            headgear: HeadgearKind::StarryWizardHat,
            hair: HairStyleKind::ShortTidy,
            back_gear: BackGearKind::StarryCloak,
            weapon: WeaponKind::CrystalStaff,
            offhand: OffhandKind::None,
        },
    },
    PlayerClassDef {
        id: HeroClassId::SunCleric,
        role: PartyRole::Cleric,
        name: "Sun Cleric",
        role_title: "Healer / Support",
        short_role_tag: "CLERIC",
        tagline: "Party healing aura & radiant solar smite.",
        lore_blurb: "Bearer of the Dawnlight orb whose prayers mend shattered allies.",
        max_hp: 158.0,
        max_stamina: 112.0,
        max_mana: 150.0,
        move_speed: 8.9,
        crit_chance: 0.14,
        guard_stability: 1.05,
        attack_speed: 1.02,
        skill_names: ["Smite", "Heal", "Aegis", "Sunburst"],
        style: ChibiClassStyle {
            skin_color: ColorRgba::new(248, 218, 192, 255),
            hair_color: ColorRgba::new(234, 196, 114, 255),
            iris_color: ColorRgba::new(216, 158, 48, 255),
            torso_color: ColorRgba::new(242, 232, 212, 255),
            tunic_color: ColorRgba::new(236, 196, 88, 255),
            trim_color: ColorRgba::new(238, 188, 68, 255),
            cape_color: ColorRgba::new(246, 236, 216, 255),
            boot_color: ColorRgba::new(194, 148, 66, 255),
            weapon_color: ColorRgba::new(248, 208, 86, 255),
            accent_glow_color: ColorRgba::new(255, 224, 98, 255),
            torso_metallic: 0.16,
            torso_roughness: 0.45,
            determined_brows: false,
            has_spectacles: false,
            has_robe_skirt: true,
            headgear: HeadgearKind::GoldenHaloCirclet,
            hair: HairStyleKind::LongBlonde,
            back_gear: BackGearKind::WhiteGoldMantle,
            weapon: WeaponKind::WingedMace,
            offhand: OffhandKind::RadiantOrb,
        },
    },
    PlayerClassDef {
        id: HeroClassId::SkaldBard,
        role: PartyRole::Bard,
        name: "Skald Bard",
        role_title: "Tactical Buffer",
        short_role_tag: "BARD",
        tagline: "Haste chords, damage hymns & sonic parry.",
        lore_blurb: "Keeps Oakhaven's memory alive with songs that steel courage.",
        max_hp: 146.0,
        max_stamina: 128.0,
        max_mana: 125.0,
        move_speed: 9.5,
        crit_chance: 0.20,
        guard_stability: 0.96,
        attack_speed: 1.15,
        skill_names: ["Chord", "Sonic", "Haste", "Hymn"],
        style: ChibiClassStyle {
            skin_color: ColorRgba::new(246, 212, 184, 255),
            hair_color: ColorRgba::new(98, 64, 42, 255),
            iris_color: ColorRgba::new(118, 74, 44, 255),
            torso_color: ColorRgba::new(56, 142, 136, 255),
            tunic_color: ColorRgba::new(144, 96, 56, 255),
            trim_color: ColorRgba::new(234, 190, 84, 255),
            cape_color: ColorRgba::new(48, 126, 122, 255),
            boot_color: ColorRgba::new(92, 62, 42, 255),
            weapon_color: ColorRgba::new(184, 126, 68, 255),
            accent_glow_color: ColorRgba::new(112, 245, 224, 255),
            torso_metallic: 0.14,
            torso_roughness: 0.54,
            determined_brows: false,
            has_spectacles: false,
            has_robe_skirt: false,
            headgear: HeadgearKind::TealFeatheredBeret,
            hair: HairStyleKind::SoftBob,
            back_gear: BackGearKind::ShortBardCape,
            weapon: WeaponKind::OrnateLuteWand,
            offhand: OffhandKind::SideRapier,
        },
    },
];

pub fn get_all_hero_classes() -> &'static [PlayerClassDef; HERO_CLASS_COUNT] {
    &ALL_CLASSES
}

pub fn get_hero_class_def(id: HeroClassId) -> &'static PlayerClassDef {
    &ALL_CLASSES[id as usize]
}

pub const fn complementary_party_classes(leader: HeroClassId) -> [HeroClassId; 3] {
    match leader {
        HeroClassId::VanguardKnight => [
            HeroClassId::DuelistStriker,
            HeroClassId::SunCleric,
            HeroClassId::ElementalArcanist,
        ],
        HeroClassId::DuelistStriker => [
            HeroClassId::VanguardKnight,
            HeroClassId::SunCleric,
            HeroClassId::ElementalArcanist,
        ],
        HeroClassId::ForestRanger => [
            HeroClassId::VanguardKnight,
            HeroClassId::SunCleric,
            HeroClassId::SkaldBard,
        ],
        HeroClassId::ElementalArcanist => [
            HeroClassId::VanguardKnight,
            HeroClassId::DuelistStriker,
            HeroClassId::SunCleric,
        ],
        HeroClassId::SunCleric => [
            HeroClassId::VanguardKnight,
            HeroClassId::DuelistStriker,
            HeroClassId::ForestRanger,
        ],
        HeroClassId::SkaldBard => [
            HeroClassId::VanguardKnight,
            HeroClassId::ForestRanger,
            HeroClassId::SunCleric,
        ],
    }
}
