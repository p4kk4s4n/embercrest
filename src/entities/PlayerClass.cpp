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
        c.style.skinColor = {246, 208, 178, 255};
        c.style.hairColor = {88, 56, 36, 255};
        c.style.irisColor = {42, 118, 212, 255};
        c.style.torsoColor = {196, 206, 220, 255}; // Brushed steel plate (artwork match)
        c.style.tunicColor = {42, 86, 164, 255};   // Royal azure surcoat
        c.style.trimColor  = {228, 184, 78, 255};  // Warm brass-gold trim
        c.style.capeColor  = {46, 98, 188, 255};   // Azure cape & plume
        c.style.bootColor  = {128, 136, 150, 255};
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
        c.style.skinColor = {245, 206, 176, 255};
        c.style.hairColor = {78, 48, 34, 255};
        c.style.irisColor = {138, 76, 40, 255};
        c.style.torsoColor = {142, 52, 48, 255};   // Crimson leather coat (artwork match)
        c.style.tunicColor = {82, 52, 38, 255};    // Saddle-brown straps
        c.style.trimColor  = {218, 172, 78, 255};
        c.style.capeColor  = {186, 44, 46, 255};   // Flowing crimson scarf
        c.style.bootColor  = {76, 48, 36, 255};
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
        c.style.skinColor = {246, 212, 182, 255};
        c.style.hairColor = {112, 72, 42, 255};
        c.style.irisColor = {74, 164, 62, 255};
        c.style.torsoColor = {78, 134, 62, 255};   // Woodland emerald tunic (artwork match)
        c.style.tunicColor = {108, 78, 48, 255};   // Warm leather belt/pouch
        c.style.trimColor  = {152, 108, 58, 255};
        c.style.capeColor  = {68, 128, 58, 255};   // Forest hood
        c.style.bootColor  = {96, 66, 42, 255};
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
        c.style.skinColor = {246, 216, 192, 255};
        c.style.hairColor = {76, 48, 38, 255};
        c.style.irisColor = {68, 122, 198, 255};
        c.style.torsoColor = {66, 62, 136, 255};   // Starry indigo-violet robe (artwork match)
        c.style.tunicColor = {54, 48, 112, 255};
        c.style.trimColor  = {240, 196, 82, 255};  // Warm star gold trim
        c.style.capeColor  = {86, 72, 148, 255};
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
        c.style.skinColor = {248, 218, 192, 255};
        c.style.hairColor = {234, 196, 114, 255};  // Warm honey blonde
        c.style.irisColor = {216, 158, 48, 255};   // Warm amber eyes
        c.style.torsoColor = {242, 232, 212, 255}; // Warm ivory vestments (artwork match)
        c.style.tunicColor = {236, 196, 88, 255};
        c.style.trimColor  = {238, 188, 68, 255};
        c.style.capeColor  = {246, 236, 216, 255};
        c.style.bootColor  = {194, 148, 66, 255};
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
        c.style.skinColor = {246, 212, 184, 255};
        c.style.hairColor = {98, 64, 42, 255};
        c.style.irisColor = {118, 74, 44, 255};
        c.style.torsoColor = {56, 142, 136, 255};  // Teal doublet (artwork match)
        c.style.tunicColor = {144, 96, 56, 255};   // Warm ochre-brown
        c.style.trimColor  = {234, 190, 84, 255};
        c.style.capeColor  = {48, 126, 122, 255};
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
