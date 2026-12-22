#include "entities/PlayerClass.hpp"

#include <algorithm>

namespace ec {

namespace {

std::array<PlayerClassDef, HERO_CLASS_COUNT> BuildHeroClasses() {
    std::array<PlayerClassDef, HERO_CLASS_COUNT> defs{};

    // 0. Vanguard Knight (Tank / Defender)
    {
        auto& c = defs[0];
        c.id = HeroClassId::VanguardKnight;
        c.role = PartyRole::Tank;
        c.name = "Vanguard Knight";
        c.roleTitle = "Tank / Defender";
        c.shortRoleTag = "TANK";
        c.tagline = "High HP & ironclad guard stability.";
        c.loreBlurb = "Sworn shield of Oakhaven who holds the line against Ashfang steel.";
        c.maxHp = 210.0f;
        c.maxStamina = 140.0f;
        c.maxMana = 70.0f;
        c.moveSpeed = 8.4f;
        c.critChance = 0.12f;
        c.guardStability = 1.45f;
        c.attackSpeed = 0.96f;
        c.skillNames = {"Slash", "Parry", "Charge", "Warcry"};
        c.style.skinColor = {246, 214, 186, 255};
        c.style.hairColor = {92, 62, 42, 255};
        c.style.irisColor = {48, 128, 224, 255};
        c.style.torsoColor = {202, 212, 228, 255}; // Polished silver plate
        c.style.tunicColor = {46, 92, 178, 255};   // Azure surcoat
        c.style.trimColor  = {238, 198, 92, 255};
        c.style.capeColor  = {48, 102, 198, 255};  // Azure cape & plume
        c.style.bootColor  = {122, 130, 144, 255};
        c.style.weaponColor = {230, 238, 250, 255};
        c.style.accentGlowColor = {112, 196, 255, 255};
        c.style.torsoMetallic = 0.85f;
        c.style.torsoRoughness = 0.28f;
        c.style.determinedBrows = true;
        c.style.headgear = HeadgearKind::SilverVisoredHelm;
        c.style.hair     = HairStyleKind::ShortTidy;
        c.style.backGear = BackGearKind::AzureCape;
        c.style.weapon   = WeaponKind::Broadsword;
        c.style.offhand  = OffhandKind::CrestShield;
    }

    // 1. Duelist Striker (Martial DPS)
    {
        auto& c = defs[1];
        c.id = HeroClassId::DuelistStriker;
        c.role = PartyRole::Striker;
        c.name = "Duelist Striker";
        c.roleTitle = "Martial DPS";
        c.shortRoleTag = "STRIKER";
        c.tagline = "High crit, rapid twin strikes & agile dodge.";
        c.loreBlurb = "Swift blade-dancer sworn to carve vengeance through the Ashfang ranks.";
        c.maxHp = 152.0f;
        c.maxStamina = 150.0f;
        c.maxMana = 80.0f;
        c.moveSpeed = 9.8f;
        c.critChance = 0.28f;
        c.guardStability = 0.92f;
        c.attackSpeed = 1.32f;
        c.skillNames = {"Flurry", "Deflect", "Dash Cut", "Crimson"};
        c.style.skinColor = {246, 214, 186, 255};
        c.style.hairColor = {84, 52, 36, 255};
        c.style.irisColor = {152, 86, 44, 255};
        c.style.torsoColor = {132, 58, 44, 255};   // Crimson-brown leather coat
        c.style.tunicColor = {88, 52, 38, 255};
        c.style.trimColor  = {224, 182, 86, 255};
        c.style.capeColor  = {196, 46, 48, 255};   // Flowing crimson scarf
        c.style.bootColor  = {72, 48, 36, 255};
        c.style.weaponColor = {220, 232, 246, 255};
        c.style.accentGlowColor = {255, 118, 86, 255};
        c.style.torsoMetallic = 0.14f;
        c.style.torsoRoughness = 0.56f;
        c.style.determinedBrows = true;
        c.style.headgear = HeadgearKind::None;
        c.style.hair     = HairStyleKind::SpikyChestnut;
        c.style.backGear = BackGearKind::CrimsonScarf;
        c.style.weapon   = WeaponKind::CurvedBlade;
        c.style.offhand  = OffhandKind::CurvedBladeOff;
    }

    // 2. Forest Ranger (Ranged Striker / Scout)
    {
        auto& c = defs[2];
        c.id = HeroClassId::ForestRanger;
        c.role = PartyRole::Scout;
        c.name = "Forest Ranger";
        c.roleTitle = "Ranged / Scout";
        c.shortRoleTag = "SCOUT";
        c.tagline = "Long-range precision & highest trail speed.";
        c.loreBlurb = "Tracker of Briarwood paths whose keen eye spots every hidden ambush.";
        c.maxHp = 148.0f;
        c.maxStamina = 145.0f;
        c.maxMana = 95.0f;
        c.moveSpeed = 10.4f;
        c.critChance = 0.24f;
        c.guardStability = 0.85f;
        c.attackSpeed = 1.18f;
        c.skillNames = {"Arrow", "Snipe", "Vault", "Track"};
        c.style.skinColor = {246, 214, 186, 255};
        c.style.hairColor = {112, 74, 44, 255};
        c.style.irisColor = {76, 168, 72, 255};
        c.style.torsoColor = {68, 134, 62, 255};   // Emerald tunic
        c.style.tunicColor = {104, 76, 48, 255};
        c.style.trimColor  = {148, 108, 60, 255};
        c.style.capeColor  = {58, 122, 58, 255};   // Emerald hood
        c.style.bootColor  = {92, 62, 40, 255};
        c.style.weaponColor = {196, 212, 224, 255};
        c.style.accentGlowColor = {148, 232, 124, 255};
        c.style.torsoMetallic = 0.06f;
        c.style.torsoRoughness = 0.72f;
        c.style.headgear = HeadgearKind::EmeraldHood;
        c.style.hair     = HairStyleKind::ShortTidy;
        c.style.backGear = BackGearKind::ArrowQuiver;
        c.style.weapon   = WeaponKind::HuntingKnife;
        c.style.offhand  = OffhandKind::RecurveBow;
    }

    // 3. Elemental Arcanist (Controller / Mage)
    {
        auto& c = defs[3];
        c.id = HeroClassId::ElementalArcanist;
        c.role = PartyRole::Arcanist;
        c.name = "Elemental Arcanist";
        c.roleTitle = "Controller / Mage";
        c.shortRoleTag = "ARCANIST";
        c.tagline = "Massive AoE spell power & mana ward.";
        c.loreBlurb = "Scholar of starfire who turns the ashes of Oakhaven into living arcane storms.";
        c.maxHp = 128.0f;
        c.maxStamina = 100.0f;
        c.maxMana = 165.0f;
        c.moveSpeed = 8.9f;
        c.critChance = 0.18f;
        c.guardStability = 0.80f;
        c.attackSpeed = 0.98f;
        c.skillNames = {"Frost", "Nova", "Blink", "Ward"};
        c.style.skinColor = {246, 214, 186, 255};
        c.style.hairColor = {76, 52, 44, 255};
        c.style.irisColor = {68, 124, 208, 255};
        c.style.torsoColor = {68, 62, 148, 255};   // Starry indigo robe
        c.style.tunicColor = {50, 46, 116, 255};
        c.style.trimColor  = {246, 206, 86, 255};  // Starry gold trim
        c.style.capeColor  = {78, 68, 158, 255};
        c.style.bootColor  = {68, 48, 40, 255};
        c.style.weaponColor = {122, 78, 48, 255};
        c.style.accentGlowColor = {92, 226, 255, 255}; // Glowing cyan crystal
        c.style.torsoMetallic = 0.16f;
        c.style.torsoRoughness = 0.56f;
        c.style.hasSpectacles = true;
        c.style.hasRobeSkirt = true;
        c.style.headgear = HeadgearKind::StarryWizardHat;
        c.style.hair     = HairStyleKind::ShortTidy;
        c.style.backGear = BackGearKind::StarryCloak;
        c.style.weapon   = WeaponKind::CrystalStaff;
        c.style.offhand  = OffhandKind::None;
    }

    // 4. Sun Cleric (Healer / Support)
    {
        auto& c = defs[4];
        c.id = HeroClassId::SunCleric;
        c.role = PartyRole::Cleric;
        c.name = "Sun Cleric";
        c.roleTitle = "Healer / Support";
        c.shortRoleTag = "CLERIC";
        c.tagline = "Party healing aura & radiant solar smite.";
        c.loreBlurb = "Bearer of the Dawnlight orb whose prayers mend shattered allies.";
        c.maxHp = 158.0f;
        c.maxStamina = 112.0f;
        c.maxMana = 150.0f;
        c.moveSpeed = 8.9f;
        c.critChance = 0.14f;
        c.guardStability = 1.05f;
        c.attackSpeed = 1.02f;
        c.skillNames = {"Smite", "Heal", "Aegis", "Sunburst"};
        c.style.skinColor = {246, 214, 186, 255};
        c.style.hairColor = {238, 204, 118, 255};  // Blonde hair
        c.style.irisColor = {224, 168, 48, 255};   // Warm golden eyes
        c.style.torsoColor = {244, 238, 226, 255}; // White-and-gold vestments
        c.style.tunicColor = {242, 206, 98, 255};
        c.style.trimColor  = {246, 198, 72, 255};
        c.style.capeColor  = {248, 242, 230, 255};
        c.style.bootColor  = {196, 154, 72, 255};
        c.style.weaponColor = {248, 208, 86, 255};
        c.style.accentGlowColor = {255, 224, 98, 255}; // Floating radiant orb
        c.style.torsoMetallic = 0.16f;
        c.style.torsoRoughness = 0.45f;
        c.style.hasRobeSkirt = true;
        c.style.headgear = HeadgearKind::GoldenHaloCirclet;
        c.style.hair     = HairStyleKind::LongBlonde;
        c.style.backGear = BackGearKind::WhiteGoldMantle;
        c.style.weapon   = WeaponKind::WingedMace;
        c.style.offhand  = OffhandKind::RadiantOrb;
    }

    // 5. Skald Bard (Tactical Buffer / Hybrid)
    {
        auto& c = defs[5];
        c.id = HeroClassId::SkaldBard;
        c.role = PartyRole::Bard;
        c.name = "Skald Bard";
        c.roleTitle = "Tactical Buffer";
        c.shortRoleTag = "BARD";
        c.tagline = "Haste chords, damage hymns & sonic parry.";
        c.loreBlurb = "Keeps Oakhaven's memory alive with songs that steel the party's courage.";
        c.maxHp = 146.0f;
        c.maxStamina = 128.0f;
        c.maxMana = 125.0f;
        c.moveSpeed = 9.5f;
        c.critChance = 0.20f;
        c.guardStability = 0.96f;
        c.attackSpeed = 1.15f;
        c.skillNames = {"Chord", "Sonic", "Haste", "Hymn"};
        c.style.skinColor = {246, 214, 186, 255};
        c.style.hairColor = {104, 68, 44, 255};
        c.style.irisColor = {122, 78, 48, 255};
        c.style.torsoColor = {48, 142, 138, 255};  // Teal doublet
        c.style.tunicColor = {132, 86, 50, 255};
        c.style.trimColor  = {238, 198, 92, 255};
        c.style.capeColor  = {42, 124, 122, 255};
        c.style.bootColor  = {92, 62, 42, 255};
        c.style.weaponColor = {184, 126, 68, 255}; // Warm lute wood
        c.style.accentGlowColor = {112, 245, 224, 255};
        c.style.torsoMetallic = 0.14f;
        c.style.torsoRoughness = 0.54f;
        c.style.headgear = HeadgearKind::TealFeatheredBeret;
        c.style.hair     = HairStyleKind::SoftBob;
        c.style.backGear = BackGearKind::ShortBardCape;
        c.style.weapon   = WeaponKind::OrnateLuteWand;
        c.style.offhand  = OffhandKind::SideRapier;
    }

    return defs;
}

} // namespace

const std::array<PlayerClassDef, HERO_CLASS_COUNT>& GetAllHeroClasses() {
    static const std::array<PlayerClassDef, HERO_CLASS_COUNT> kClasses = BuildHeroClasses();
    return kClasses;
}

const PlayerClassDef& GetHeroClassDef(HeroClassId id) {
    return GetHeroClassDef(static_cast<uint8_t>(id));
}

const PlayerClassDef& GetHeroClassDef(uint8_t id) {
    const int idx = std::clamp(static_cast<int>(id), 0, HERO_CLASS_COUNT - 1);
    return GetAllHeroClasses()[static_cast<size_t>(idx)];
}

std::array<HeroClassId, 3> GetComplementaryPartyClasses(HeroClassId leader) {
    // Carefully curated D&D 4-hero party compositions (always Tank + Healer + DPS/Control)
    switch (leader) {
        case HeroClassId::VanguardKnight:
            return {HeroClassId::DuelistStriker, HeroClassId::SunCleric, HeroClassId::ElementalArcanist};
        case HeroClassId::DuelistStriker:
            return {HeroClassId::VanguardKnight, HeroClassId::SunCleric, HeroClassId::ElementalArcanist};
        case HeroClassId::ForestRanger:
            return {HeroClassId::VanguardKnight, HeroClassId::SunCleric, HeroClassId::SkaldBard};
        case HeroClassId::ElementalArcanist:
            return {HeroClassId::VanguardKnight, HeroClassId::DuelistStriker, HeroClassId::SunCleric};
        case HeroClassId::SunCleric:
            return {HeroClassId::VanguardKnight, HeroClassId::DuelistStriker, HeroClassId::ForestRanger};
        case HeroClassId::SkaldBard:
            return {HeroClassId::VanguardKnight, HeroClassId::ForestRanger, HeroClassId::SunCleric};
    }
    return {HeroClassId::DuelistStriker, HeroClassId::SunCleric, HeroClassId::ElementalArcanist};
}

} // namespace ec
