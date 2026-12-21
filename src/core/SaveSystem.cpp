#include "core/SaveSystem.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

#if defined(PLATFORM_WEB)
#include <emscripten.h>
#endif

namespace ec {

namespace SaveSystem {

namespace {

std::string SanitizeField(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c == '|' || c == '\n' || c == '\r' || c == '=') c = ' ';
    }
    return out;
}

} // namespace

std::string SerializeSnapshot(const SaveSnapshot& s) {
    std::ostringstream os;
    os << "version=6\n";
    os << "worldSeed=" << s.worldSeed << "\n";
    os << "classId=" << s.classId << "\n";
    os << "level=" << s.level << "\n";
    os << "xp=" << s.xp << "\n";
    os << "skillPoints=" << s.skillPoints << "\n";
    os << "posX=" << s.playerPos.x << "\n";
    os << "posY=" << s.playerPos.y << "\n";
    os << "posZ=" << s.playerPos.z << "\n";
    os << "weaponId=" << s.equippedWeaponId << "\n";
    os << "skillMask=" << s.skillTreeMask << "\n";
    os << "gold=" << s.gold << "\n";
    os << "blueprints=" << s.blueprints << "\n";
    os << "potionLvl=" << s.potionUpgradeLevel << "\n";
    os << "potionCharges=" << s.potionCharges << "\n";
    os << "clueMask=" << s.clueMask << "\n";
    os << "campsRevealed=" << (s.regionalCampsRevealed ? 1 : 0) << "\n";
    os << "horseUnlocked=" << (s.horseUnlocked ? 1 : 0) << "\n";
    os << "drakeFreed=" << (s.drakeFreed ? 1 : 0) << "\n";
    os << "drakeUnlocked=" << (s.drakeUnlocked ? 1 : 0) << "\n";
    os << "gateOpen=" << (s.strongholdGateOpen ? 1 : 0) << "\n";
    os << "epilogue=" << (s.epilogueTriggered ? 1 : 0) << "\n";
    os << "forgeTiers=";
    for (int i = 0; i < WEAPON_COUNT; ++i) {
        if (i > 0) os << ",";
        os << s.forgeTiers[static_cast<size_t>(i)];
    }
    os << "\n";

    os << "questCount=" << s.quests.size() << "\n";
    for (const auto& q : s.quests) {
        os << "quest=" << q.id << "|"
           << static_cast<int>(q.objective) << "|"
           << static_cast<int>(q.giverArchetype) << "|"
           << (q.isStoryQuest ? 1 : 0) << "|"
           << q.requiredCount << "|"
           << q.currentCount << "|"
           << q.rewardXp << "|"
           << q.rewardGold << "|"
           << q.rewardClueIndex << "|"
           << (q.rewardBlueprint ? 1 : 0) << "|"
           << (q.isProcedural ? 1 : 0) << "|"
           << q.villageId << "|"
           << q.targetPos.x << "|" << q.targetPos.y << "|" << q.targetPos.z << "|"
           << static_cast<int>(q.status) << "|"
           << SanitizeField(q.title) << "|"
           << SanitizeField(q.description) << "\n";
    }
    return os.str();
}

bool DeserializeSnapshot(const std::string& text, SaveSnapshot& out) {
    if (text.empty()) return false;
    std::istringstream is(text);
    std::string line;
    bool hasVersion = false;
    out.quests.clear();

    while (std::getline(is, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq);
        const std::string v = line.substr(eq + 1);

        try {
            if (k == "version")            hasVersion = (std::stoi(v) >= 6);
            else if (k == "worldSeed")     out.worldSeed = std::stoull(v);
            else if (k == "classId")       out.classId = std::stoi(v);
            else if (k == "level")         out.level = std::stoi(v);
            else if (k == "xp")            out.xp = std::stoi(v);
            else if (k == "skillPoints")   out.skillPoints = std::stoi(v);
            else if (k == "posX")          out.playerPos.x = std::stof(v);
            else if (k == "posY")          out.playerPos.y = std::stof(v);
            else if (k == "posZ")          out.playerPos.z = std::stof(v);
            else if (k == "weaponId")      out.equippedWeaponId = std::stoi(v);
            else if (k == "skillMask")     out.skillTreeMask = static_cast<uint32_t>(std::stoul(v));
            else if (k == "gold")          out.gold = std::stoi(v);
            else if (k == "blueprints")    out.blueprints = std::stoi(v);
            else if (k == "potionLvl")     out.potionUpgradeLevel = std::stoi(v);
            else if (k == "potionCharges") out.potionCharges = std::stoi(v);
            else if (k == "clueMask")      out.clueMask = static_cast<uint16_t>(std::stoul(v));
            else if (k == "campsRevealed") out.regionalCampsRevealed = (std::stoi(v) != 0);
            else if (k == "horseUnlocked") out.horseUnlocked = (std::stoi(v) != 0);
            else if (k == "drakeFreed")    out.drakeFreed = (std::stoi(v) != 0);
            else if (k == "drakeUnlocked") out.drakeUnlocked = (std::stoi(v) != 0);
            else if (k == "gateOpen")      out.strongholdGateOpen = (std::stoi(v) != 0);
            else if (k == "epilogue")      out.epilogueTriggered = (std::stoi(v) != 0);
            else if (k == "forgeTiers") {
                std::istringstream fs(v);
                std::string tok;
                int idx = 0;
                while (std::getline(fs, tok, ',') && idx < WEAPON_COUNT) {
                    out.forgeTiers[static_cast<size_t>(idx++)] = std::clamp(std::stoi(tok), 1, 3);
                }
            } else if (k == "quest") {
                std::vector<std::string> parts;
                std::istringstream qs(v);
                std::string tok;
                while (std::getline(qs, tok, '|')) parts.push_back(tok);
                if (parts.size() >= 18) {
                    QuestState q{};
                    q.id = std::stoi(parts[0]);
                    q.objective = static_cast<QuestObjectiveKind>(std::stoi(parts[1]));
                    q.giverArchetype = static_cast<NpcArchetype>(std::stoi(parts[2]));
                    q.isStoryQuest = (std::stoi(parts[3]) != 0);
                    q.requiredCount = std::stoi(parts[4]);
                    q.currentCount = std::stoi(parts[5]);
                    q.rewardXp = std::stoi(parts[6]);
                    q.rewardGold = std::stoi(parts[7]);
                    q.rewardClueIndex = std::stoi(parts[8]);
                    q.rewardBlueprint = (std::stoi(parts[9]) != 0);
                    q.isProcedural = (std::stoi(parts[10]) != 0);
                    q.villageId = std::stoi(parts[11]);
                    q.targetPos = {std::stof(parts[12]), std::stof(parts[13]), std::stof(parts[14])};
                    q.status = static_cast<QuestStatus>(std::stoi(parts[15]));
                    q.title = parts[16];
                    q.description = parts[17];
                    out.quests.push_back(std::move(q));
                }
            }
        } catch (...) {
            return false;
        }
    }
    return hasVersion;
}

bool WriteSaveFile(const std::string& path, const SaveSnapshot& snap) {
    const std::string blob = SerializeSnapshot(snap);
#if defined(PLATFORM_WEB)
    EM_ASM({
        try {
            window.localStorage.setItem("embercrest_save_v6", UTF8ToString($0));
        } catch (e) {}
    }, blob.c_str());
    (void)path;
    return true;
#else
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs << blob;
    return ofs.good();
#endif
}

bool ReadSaveFile(const std::string& path, SaveSnapshot& outSnap) {
#if defined(PLATFORM_WEB)
    char* raw = reinterpret_cast<char*>(EM_ASM_PTR({
        try {
            var s = window.localStorage.getItem("embercrest_save_v6");
            if (!s) return 0;
            var len = lengthBytesUTF8(s) + 1;
            var buf = _malloc(len);
            stringToUTF8(s, buf, len);
            return buf;
        } catch (e) {
            return 0;
        }
    }));
    (void)path;
    if (!raw) return false;
    const std::string blob(raw);
    std::free(raw);
    return DeserializeSnapshot(blob, outSnap);
#else
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return DeserializeSnapshot(ss.str(), outSnap);
#endif
}

} // namespace SaveSystem

} // namespace ec
