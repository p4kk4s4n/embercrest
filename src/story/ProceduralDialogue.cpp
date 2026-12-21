#include "story/ProceduralDialogue.hpp"

#include <algorithm>
#include <cmath>
#include "core/Config.hpp"

namespace ec {

namespace {

void ReplaceAll(std::string& s, const std::string& token, const std::string& val) {
    size_t pos = 0;
    while ((pos = s.find(token, pos)) != std::string::npos) {
        s.replace(pos, token.length(), val);
        pos += val.length();
    }
}

const char* CompassDirectionBetween(Vector3 from, Vector3 to) {
    const float dx = to.x - from.x;
    const float dz = to.z - from.z;
    const float deg = std::atan2(dx, -dz) * kRad2Deg;
    if (deg >= -22.5f && deg < 22.5f)   return "north";
    if (deg >= 22.5f && deg < 67.5f)    return "northeast";
    if (deg >= 67.5f && deg < 112.5f)   return "east";
    if (deg >= 112.5f && deg < 157.5f)  return "southeast";
    if (deg >= 157.5f || deg < -157.5f) return "south";
    if (deg >= -157.5f && deg < -112.5f) return "southwest";
    if (deg >= -112.5f && deg < -67.5f)  return "west";
    return "northwest";
}

} // namespace

ProceduralDialogueEngine::ProceduralDialogueEngine(uint64_t seed)
    : rng_(seed) {}

std::string ProceduralDialogueEngine::PickUnique(const std::string& key, const std::vector<std::string>& pool) {
    if (pool.empty()) return "";
    if (pool.size() == 1) return pool[0];

    auto& hist = recentHistory_[key];
    const size_t maxKeep = std::min<size_t>(16, pool.size() - 1);

    size_t chosen = rng_.NextU32() % pool.size();
    for (int tries = 0; tries < 24; ++tries) {
        const size_t cand = rng_.NextU32() % pool.size();
        if (std::find(hist.begin(), hist.end(), cand) == hist.end()) {
            chosen = cand;
            break;
        }
    }
    hist.push_back(chosen);
    while (hist.size() > maxKeep) hist.pop_front();
    return pool[chosen];
}

std::string ProceduralDialogueEngine::ExpandSlots(const std::string& tmpl,
                                                  const std::string& weapon,
                                                  const std::string& landmark,
                                                  const std::string& direction) {
    std::string out = tmpl;
    static const std::vector<std::string> kTerrains = {"cliff", "hill", "ridge", "crag", "slope", "mountain"};
    static const std::vector<std::string> kFoods    = {"meat pie", "hot stew", "honey loaf", "cheese wheel", "roasted turnip", "warm broth"};
    static const std::vector<std::string> kInsults  = {"glorified toaster", "ash-sniffing bully", "oversized kettle", "sooty menace", "dramatic firewood", "burnt crouton"};
    static const std::vector<std::string> kAdjs     = {"squeaky", "heavy", "stiff", "toasty", "exhausting", "stubborn"};

    ReplaceAll(out, "{terrain}", kTerrains[rng_.NextU32() % kTerrains.size()]);
    ReplaceAll(out, "{food}", kFoods[rng_.NextU32() % kFoods.size()]);
    ReplaceAll(out, "{insult}", kInsults[rng_.NextU32() % kInsults.size()]);
    ReplaceAll(out, "{adj}", kAdjs[rng_.NextU32() % kAdjs.size()]);
    ReplaceAll(out, "{weapon}", weapon.empty() ? "blade" : weapon);
    ReplaceAll(out, "{landmark}", landmark.empty() ? "the outer crag" : landmark);
    ReplaceAll(out, "{direction}", direction.empty() ? "northeast" : direction);
    return out;
}

std::string ProceduralDialogueEngine::GenerateHeroBark(HeroBarkTrigger trigger, const std::string& weaponName) {
    std::string line;
    switch (trigger) {
        case HeroBarkTrigger::SteepClimb: {
            static const std::vector<std::string> kOpen = {
                "Who builds a village up a {adj} {terrain} like this?",
                "My boots are filing a formal complaint about this {terrain}.",
                "Note to self: {adj} armor and uphill cardio do not mix.",
                "If this {terrain} gets any steeper I am rolling back down.",
                "Why did nobody invent stair-lifts in Embercrest?"
            };
            static const std::vector<std::string> kTail = {
                " Send help.", " Deep breaths.", " Almost there... maybe.", " Legs made of jelly.", " Totally heroic."
            };
            line = PickUnique("h_climb_a", kOpen) + PickUnique("h_climb_b", kTail);
            break;
        }
        case HeroBarkTrigger::LongTravelHunger: {
            static const std::vector<std::string> kOpen = {
                "I would trade this {weapon} for a fresh {food} right now.",
                "Please tell me the next tavern still has {food}.",
                "Day four of walking: thinking exclusively about {food}.",
                "My stomach is louder than a {insult} charging downhill.",
                "Vengeance is great, sure, but have you tried {food}?"
            };
            static const std::vector<std::string> kTail = {
                " Priorities!", " Walking builds appetite.", " No rations left.", " Just one bite.", " Stay focused."
            };
            line = PickUnique("h_food_a", kOpen) + PickUnique("h_food_b", kTail);
            break;
        }
        case HeroBarkTrigger::AshfangFire: {
            static const std::vector<std::string> kOpen = {
                "Charming smell. Like a {insult} and burnt {food}.",
                "Oh look, another {insult} waving fire around.",
                "These villains really committed to the soot aesthetic.",
                "Someone tell the Ashfang that subtle lighting exists.",
                "Right! Time to extinguish a {insult} with my {weapon}."
            };
            static const std::vector<std::string> kTail = {
                " Stand back!", " Hold my cape.", " Here we go!", " Classic Tuesday.", " Bring it on!"
            };
            line = PickUnique("h_fire_a", kOpen) + PickUnique("h_fire_b", kTail);
            break;
        }
        case HeroBarkTrigger::TimedParryRiposte: {
            static const std::vector<std::vector<std::string>> kSets = {{
                "Clang! Did you hear that ring? Pure textbook {weapon} work!",
                "Too slow, {insult}! Say hello to my counter-swing!",
                "Oh that felt GOOD. Somebody carve that into stone.",
                "Blocked, parried, embarrassed. Next volunteer please!",
                "Right on beat! That {weapon} practically sings!",
                "Ha! You telegraphed that swing from the next {terrain}!",
                "Zero damage, maximum style! Who taught you to swing?",
                "Denied! Now hold still while I collect my riposte!"
            }};
            static const std::vector<std::string> kTag = {"", " Boom!", " Clean!", " Encore!", " Easy!"};
            line = PickUnique("h_parry_a", kSets[0]) + PickUnique("h_parry_b", kTag);
            break;
        }
        case HeroBarkTrigger::LowHpPanic: {
            static const std::vector<std::string> kPool = {
                "Whoa! Okay, maybe that hit hurt a little!",
                "Where did I put that Herbalist potion? Quickly!",
                "Not dying before I taste one last {food}!",
                "Note to self: dodge the crimson runes next time!",
                "My armor is making {adj} crunching noises now!"
            };
            static const std::vector<std::string> kTag = {" Help!", " Gulp!", " Ouch!", " Run-roll!", " Focus!"};
            line = PickUnique("h_hp_a", kPool) + PickUnique("h_hp_b", kTag);
            break;
        }
        case HeroBarkTrigger::HorseMountRelief: {
            static const std::vector<std::string> kPool = {
                "Four hooves beat two sore feet every single day!",
                "Good steed! Finally, no more complaining about every {terrain}.",
                "Onward, noble Cinderhoof! Next stop: vengeance and {food}!",
                "Oh, sweet saddle comfort! Walking is officially cancelled.",
                "Road speed unlocked! Watch the wind in my hair!"
            };
            static const std::vector<std::string> kTag = {" Hyah!", " Let us ride!", " Trot on!", " Marvelous!", " Faster!"};
            line = PickUnique("h_horse_a", kPool) + PickUnique("h_horse_b", kTag);
            break;
        }
        case HeroBarkTrigger::DrakeLaunch: {
            static const std::vector<std::string> kPool = {
                "I AM RIDING A DRAGON! Eat dust, every {terrain} below!",
                "Airborne! Nobody tell the Elder how terrifyingly high this is!",
                "Sky-Drake online! Time to rain embers on the Ashfang!",
                "Best upgrade ever! Sorry, Cinderhoof, wings win today!",
                "WHOA! Hold on tight — next exit, the Stronghold!"
            };
            static const std::vector<std::string> kTag = {" Up!", " Soar!", " Dracarys!", " Yahoo!", " Fly!"};
            line = PickUnique("h_drake_a", kPool) + PickUnique("h_drake_b", kTag);
            break;
        }
        default:
            line = "Forward to Oakhaven's vengeance!";
            break;
    }
    return ExpandSlots(line, weaponName, "", "northeast");
}

std::string ProceduralDialogueEngine::GenerateEnemyBark(AshfangTier tier, EnemyBarkTrigger trigger) {
    const std::string key = "e_" + std::to_string(static_cast<int>(tier)) + "_" + std::to_string(static_cast<int>(trigger));
    static const std::vector<std::string> kAggro = {
        "Fresh kindling walks into our camp!",
        "Sound the wolf-horn! No mercy for stragglers!",
        "Your {weapon} will melt in our forge!",
        "You smell like Oakhaven ash, fool!",
        "Stand still so I can earn my rations!",
        "Intruders! Tear their banners down!"
    };
    static const std::vector<std::string> kCharge = {
        "Out of the way, pebble!",
        "Tusks and iron coming through!",
        "Trample them flat!",
        "No shield stops a charging war-boar!"
    };
    static const std::vector<std::string> kShield = {
        "Clang away, little flea!",
        "Ironhide holds the line!",
        "Break your blade against the wolf crest!"
    };
    static const std::vector<std::string> kSpell = {
        "Rise, crimson pyre!",
        "Dance inside the flame rune!",
        "Ember spirits, scorch their boots!"
    };
    static const std::vector<std::string> kLow = {
        "Bah! A lucky scratch!",
        "Back off, you pest!",
        "The Warlord will avenge us all!"
    };
    static const std::vector<std::string> kBoss = {
        "ENOUGH! Witness the fury of molten obsidian!",
        "Oakhaven fell in flames — now you join it!",
        "I am the ash-crowned tyrant! Kneel before the ember!"
    };
    static const std::vector<std::string> kGrunts = {" Grr!", " Hah!", " Die!", " Burn!", " Crush!"};

    const std::vector<std::string>* src = &kAggro;
    if (trigger == EnemyBarkTrigger::BoarCharge) src = &kCharge;
    else if (trigger == EnemyBarkTrigger::ShieldBash) src = &kShield;
    else if (trigger == EnemyBarkTrigger::CultistSpell) src = &kSpell;
    else if (trigger == EnemyBarkTrigger::LowHpDesperation) src = &kLow;
    else if (trigger == EnemyBarkTrigger::MalakorPhase2 || tier == AshfangTier::WarlordMalakor) src = &kBoss;

    return ExpandSlots(PickUnique(key, *src) + PickUnique("e_grunt", kGrunts), "blade", "Ashfang Keep", "northeast");
}

std::string ProceduralDialogueEngine::GenerateNpcGreeting(NpcArchetype arch, const std::string& villageName) {
    static const std::vector<std::string> kElder = {
        "Peace upon your footsteps here in {landmark}.",
        "Ah, a traveler bearing Oakhaven's courage in {landmark}!",
        "The wind whispers of the wolf crest beyond {landmark}."
    };
    static const std::vector<std::string> kSmith = {
        "Mind the sparks! Finest anvil in {landmark}!",
        "Bring me blueprints and gold, and I'll make that steel sing.",
        "Good hammer weather here in {landmark}."
    };
    static const std::vector<std::string> kScout = {
        "Maps fresh off the ink! Need a bearing from {landmark}?",
        "My spyglass saw campfire smoke {direction} of {landmark}.",
        "Roads are safer when you know where the bandits hide."
    };
    static const std::vector<std::string> kHerb = {
        "Fresh petals and healing dew from the meadows of {landmark}!",
        "Never march toward volcanic ash with an empty flask.",
        "Care for a stronger brew before heading {direction}?"
    };
    static const std::vector<std::string> kGuild = {
        "Gold awaits bold blades in {landmark}!",
        "Contracts are stacked high, hero. Pick your quarry.",
        "Sunspire honors those who keep our roads clear."
    };
    static const std::vector<std::string> kDrake = {
        "Feel that high wind? The Sky-Drake roost awaits a worthy rider.",
        "Shatter the Ashfang chains, and the skies of Embercrest are yours!",
        "Welcome up to {landmark}, where clouds touch stone."
    };

    const std::vector<std::string>* pool = &kElder;
    switch (arch) {
        case NpcArchetype::StoutBlacksmith:     pool = &kSmith; break;
        case NpcArchetype::WayfinderScout:      pool = &kScout; break;
        case NpcArchetype::MeadowHerbalist:     pool = &kHerb; break;
        case NpcArchetype::TownGuildmaster:     pool = &kGuild; break;
        case NpcArchetype::SkyCragDragonKeeper: pool = &kDrake; break;
        default: break;
    }
    return ExpandSlots(PickUnique("npc_" + std::to_string(static_cast<int>(arch)), *pool), "blade", villageName, "northeast");
}

QuestState ProceduralDialogueEngine::GenerateProceduralVillageQuest(int questId,
                                                                    NpcArchetype arch,
                                                                    const Settlement& village,
                                                                    const std::vector<EnemyCamp>& camps) {
    // Choose nearest non-stronghold camp for realistic world-graph linking
    Vector3 tgtPos{village.center.x + 220.0f, village.center.y, village.center.z - 220.0f};
    std::string campName = "Ashfang Outpost";
    float bestD = 999999.0f;
    float distStronghold = Dist2D(village.center.x, village.center.z, STRONGHOLD_WORLD_X, STRONGHOLD_WORLD_Z);
    for (const auto& c : camps) {
        if (c.zone == CampZone::AshfangStronghold) continue;
        const float d = Dist2D(village.center.x, village.center.z, c.center.x, c.center.z);
        if (d < bestD) {
            bestD = d;
            tgtPos = c.center;
            campName = c.name;
            distStronghold = c.distToStronghold;
        }
    }

    const std::string dir = CompassDirectionBetween(village.center, tgtPos);
    static const std::vector<std::string> kTitles = {
        "Overrun Mill Patrol",
        "Stolen Forge Ore",
        "Road Bandit Ambush",
        "Wildland Herb Gathering",
        "Scout Escort Sweep"
    };
    const int pick = static_cast<int>(rng_.NextU32() % kTitles.size());
    const float threatScale = ClampF(1.0f + (2500.0f - distStronghold) / 2500.0f, 1.0f, 2.0f);

    QuestState q;
    q.id = questId;
    q.isProcedural = true;
    q.isStoryQuest = false;
    q.villageId = village.id;
    q.targetPos = tgtPos;
    q.giverArchetype = arch;
    q.title = kTitles[static_cast<size_t>(pick)] + " (" + village.name + ")";
    q.description = ExpandSlots("Investigate {landmark} to the {direction} of " + village.name + ".", "blade", campName, dir);
    q.giverDialogue = GenerateNpcGreeting(arch, village.name) + " " +
                      ExpandSlots("Raiders hit {landmark} to the {direction}. Clear them out!", "blade", campName, dir);
    q.turnInDialogue = "Splendid work! " + village.name + " owes you a warm meal and honest coin.";
    q.objective = (pick == 1) ? QuestObjectiveKind::DefeatShieldBrute
                : ((pick == 3) ? QuestObjectiveKind::ClearMidPalisade : QuestObjectiveKind::ClearOuterCamp);
    q.requiredCount = (pick == 1) ? 2 : 1;
    q.currentCount = 0;
    q.rewardXp = static_cast<int>(110.0f * threatScale);
    q.rewardGold = static_cast<int>(55.0f * threatScale);
    q.rewardBlueprint = (pick == 1 || threatScale > 1.45f);
    q.rewardClueIndex = -1;
    q.status = QuestStatus::Available;
    return q;
}

void ProceduralDialogueEngine::PushWorldBark(const std::string& speaker, const std::string& text, Vector3 pos,
                                             VoiceRegisterKind reg, bool isHero, float duration) {
    activeBarks_.push_back({speaker, text, pos, reg, 0.0f, duration, isHero});
    if (activeBarks_.size() > 6) {
        activeBarks_.erase(activeBarks_.begin());
    }
    if (isHero) heroBarkCooldown_ = 9.0f;
}

void ProceduralDialogueEngine::Update(float dt) {
    heroBarkCooldown_ = std::max(0.0f, heroBarkCooldown_ - dt);
    for (size_t i = 0; i < activeBarks_.size();) {
        activeBarks_[i].age += dt;
        if (activeBarks_[i].age >= activeBarks_[i].duration) {
            activeBarks_.erase(activeBarks_.begin() + static_cast<long>(i));
        } else {
            ++i;
        }
    }
}

const ActiveBark* ProceduralDialogueEngine::LatestSubtitle() const {
    return activeBarks_.empty() ? nullptr : &activeBarks_.back();
}

} // namespace ec
