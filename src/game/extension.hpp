#pragma once
#include <string>

namespace GlobalNamespace {
class BeatmapLevelsModel;
class MissionDataSO;
class MissionNode;
class MissionNodesManager;
}  // namespace GlobalNamespace

namespace cext::game {

/// The name of every added mission's object starts with this. Original missions' names never do.
constexpr char const* kMissionIdPrefix = "CampaignExtended.";

/// Reads levels.json, or takes `builtIn` if there is no such file. Call once at startup.
void loadCatalog(std::string const& path, std::string const& builtIn);

/// Adds the missions after the original ones. Must run before the game collects its missions.
/// Does nothing if they are already there. If anything is not as expected, no mission is added
/// and the original ones keep working.
void extendCampaign(GlobalNamespace::MissionNodesManager* manager);

/// Makes sure that the gate that never opens is beyond the added missions. Call after the game collected its missions.
void checkGates(GlobalNamespace::MissionNodesManager* manager);

bool isAdded(GlobalNamespace::MissionNode* node);

/// Whether the game has this added mission's song in the wanted difficulty. Corrects capital letters in the song's id.
bool isPlayable(GlobalNamespace::MissionDataSO* mission, GlobalNamespace::BeatmapLevelsModel* songs);

/// Hides the added missions from the game for as long as it exists.
class OriginalMissionsOnly {
   public:
    explicit OriginalMissionsOnly(GlobalNamespace::MissionNodesManager* manager);
    ~OriginalMissionsOnly();
    OriginalMissionsOnly(OriginalMissionsOnly const&) = delete;

   private:
    GlobalNamespace::MissionNodesManager* manager_;
    void* all_ = nullptr;
};

}  // namespace cext::game
