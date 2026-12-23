#pragma once

#include <cstdint>
#include <vector>
#include "raylib.h"
#include "audio/SynthAudio.hpp"
#include "combat/CombatSystem.hpp"
#include "coop/PartySession.hpp"
#include "core/AutoUpdater.hpp"
#include "core/Config.hpp"
#include "entities/MountSystem.hpp"
#include "entities/NPCQuestGiver.hpp"
#include "entities/PlayerClass.hpp"
#include "render/ChibiSpriteRenderer.hpp"
#include "story/ProceduralDialogue.hpp"
#include "story/VengeanceStoryManager.hpp"
#include "world/CampBuilder.hpp"
#include "world/SettlementBuilder.hpp"

namespace ec {

struct HudActions {
    int  selectClass     = -1; // 0..5 clicked during prologue
    int  unlockSkillId   = -1; // 0..8 clicked in K Skill Tree
    int  equipWeaponId   = -1; // 0..8 clicked in K Weapon Loadout
    int  fastTravelVillage = -1; // Settlement index clicked on M World Map
    int  acceptQuestId   = -1;
    int  turnInQuestId   = -1;
    bool fastTravelOakhaven = false;
    bool fastTravelStronghold = false;
    bool startVengeance  = false;
    bool returnCampfire  = false;
    bool toggleAiParty   = false;
    bool toggleRaiders   = false;
    bool toggleSkillMenu = false;
    bool toggleWorldMap  = false;
    bool toggleJournal   = false;
    bool closeDialogue   = false;
    bool forgeEquippedWeapon = false;
    bool upgradePotion   = false;
    bool revealCamps     = false;
    bool drinkPotion     = false;
    bool dismissEpilogue = false;
    bool toggleDiagPanel = false;
    bool toggleTouchHud  = false;
    bool toggleMute      = false;
    int  diagForceLayer  = -1; // 0=Explore, 1=Combat, 2=Boss
    int  diagPlaySfx     = -1; // SfxKind cast
    bool diagHeroBark    = false;
    bool diagEnemyBark   = false;
    bool diagRollQuest   = false;
    float diagMusicDelta = 0.0f;
    float diagSfxDelta   = 0.0f;
    float diagVoiceDelta = 0.0f;
    bool toggleSettings  = false;
    bool toggleTier      = false;
    bool toggleFxaa      = false;
    bool toggleBloom     = false;
    bool toggleOutlines  = false;
    bool toggleHd2dSprites = false;
    bool toggleAutoUpdate = false;
    bool checkUpdatesNow = false;
    bool installUpdate   = false;
    bool quitGame        = false;
};

struct HudSettingsState {
    bool open            = false;
    bool skillMenuOpen   = false;
    bool worldMapOpen    = false;
    bool journalOpen     = false;
    bool diagPanelOpen   = false;
    bool touchHudEnabled = false;
    bool subtitlesEnabled = true;
    int  activeDialogueNpcId = -1;
    bool fxaaEnabled     = true;
    bool bloomEnabled    = true;
    bool outlinesEnabled = true;
    bool hd2dSpritesEnabled = true;
    GraphicsTier tier    = GraphicsTier::DesktopHigh;
    const char* tierName = "DesktopHigh";
    const Texture2D* worldMapTex = nullptr;
    const std::vector<Settlement>* settlements = nullptr;
    const std::vector<EnemyCamp>* camps = nullptr;
    const NpcManager* npcs = nullptr;
    const VengeanceStoryManager* story = nullptr;
    const ProceduralDialogueEngine* dialogue = nullptr;
    const SynthAudio* audio = nullptr;
    const MountSystem* mounts = nullptr;
    const ChibiSpriteRenderer* sprites = nullptr;
    const AutoUpdater* updater = nullptr;
    const NpcUnit* nearbyNpc = nullptr;
    const char* toastText = "";
    float toastAlpha = 0.0f;
    size_t residentChunks = 0;
    int instancedTrees = 0;
    int debugView = 0;
    Vector3 camPos{0.0f, 0.0f, 0.0f};
    float fogStart = FOG_START_DIST;
    float fogEnd = FOG_END_DIST;
};

class HudRenderer {
public:
    HudActions DrawCampfirePrologue(int selectedClass,
                                    const PartySession& party,
                                    float globalTime);

    HudActions DrawExplorationHud(const Camera3D& cam,
                                  const PartySession& party,
                                  const CombatSystem& combat,
                                  float cameraYawRad,
                                  float strongholdDistanceMeters,
                                  Vector3 strongholdPos,
                                  const HudSettingsState& settings,
                                  size_t heroTriCount,
                                  bool netActive);

private:
    static bool DrawFantasyButton(Rectangle rect, const char* label, Color bg, Color hover,
                                  Color border = {245, 212, 128, 220}, int fontSize = 15);
    static void DrawBar(float x, float y, float w, float h, float ratio, Color fill, Color bg);
    static void DrawChibiPortraitBadge(float cx, float cy, float radius, const PlayerClassDef& cls,
                                       const Texture2D* portrait = nullptr);
    static void DrawRoleIcon(Rectangle box, const PlayerClassDef& cls,
                             const Texture2D* portrait = nullptr);
};

} // namespace ec
