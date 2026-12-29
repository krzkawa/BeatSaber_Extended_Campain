#include "hooks.hpp"

#include <fmt/format.h>

#include "GlobalNamespace/AchievementsEvaluationHandler.hpp"
#include "GlobalNamespace/BeatmapLevelsModel.hpp"
#include "GlobalNamespace/IMissionNode.hpp"
#include "GlobalNamespace/IMissionNodesManager.hpp"
#include "GlobalNamespace/MissionCompletionResults.hpp"
#include "GlobalNamespace/MissionDataSO.hpp"
#include "GlobalNamespace/MissionNode.hpp"
#include "GlobalNamespace/MissionNodeSelectionManager.hpp"
#include "GlobalNamespace/MissionNodeVisualController.hpp"
#include "GlobalNamespace/MissionNodesManager.hpp"
#include "GlobalNamespace/MissionSelectionMapViewController.hpp"
#include "UnityEngine/Application.hpp"
#include "beatsaber-hook/shared/hooking.hpp"
#include "extension.hpp"
#include "main.hpp"

using namespace GlobalNamespace;
using namespace cext::game;

// The game walks from the first mission to all others here, once, and registers them for progress, saving and
// unlocking. Missions that are part of the tree by then are original ones as far as the game can tell.
MAKE_HOOK_MATCH(MissionNodesManager_Awake, &MissionNodesManager::Awake, void, MissionNodesManager* self) {
    extendCampaign(self);
    MissionNodesManager_Awake(self);
    checkGates(self);
}

// The game goes down every way from the first mission. Each time ways split and join, that doubles, and with as many as
// the added missions have it would take minutes. A mission that was set up already can only change by a cleared one
// before it, so everything else is skipped.
MAKE_HOOK_MATCH(
    MissionNodesManager_SetupNodeTree,
    &MissionNodesManager::SetupNodeTree,
    void,
    MissionNodesManager* self,
    MissionNodeVisualController* node,
    bool parentCleared
) {
    if (!parentCleared && node && node->_isInitialized && isAdded(node->_missionNode))
        return;
    MissionNodesManager_SetupNodeTree(self, node, parentCleared);
}

// "Clear all missions" must stay what it was: all original missions.
MAKE_HOOK_MATCH(
    AchievementsEvaluationHandler_HandleCampaignOverallStatsDataDidUpdate,
    &AchievementsEvaluationHandler::HandleCampaignOverallStatsDataDidUpdate,
    void,
    AchievementsEvaluationHandler* self,
    MissionCompletionResults* missionCompletionResults,
    IMissionNode* missionNode
) {
    OriginalMissionsOnly const hidden(self->_missionNodesManager ? i2c::try_cast<MissionNodesManager*>(self->_missionNodesManager) : nullptr);
    AchievementsEvaluationHandler_HandleCampaignOverallStatsDataDidUpdate(self, missionCompletionResults, missionNode);
}

// The game expects every mission's song to exist, which is not certain for songs that are installed separately.
MAKE_HOOK_MATCH(
    MissionSelectionMapViewController_HandleMissionNodeSelectionManagerDidSelectMissionNode,
    &MissionSelectionMapViewController::HandleMissionNodeSelectionManagerDidSelectMissionNode,
    void,
    MissionSelectionMapViewController* self,
    MissionNodeVisualController* missionNodeVisualController
) {
    MissionNode* const node = missionNodeVisualController->_missionNode;
    if (isAdded(node) && !isPlayable(node->_missionDataSO, self->_beatmapLevelsModel)) {
        logger.error("Mission {} needs the song {}, which is not installed in that difficulty", node->_numberPartName, node->_missionDataSO->_levelId);
        // show it as locked
        missionNodeVisualController->Setup(missionNodeVisualController->_cleared, false);
        self->_missionNodeSelectionManager->DeselectSelectedNode();
        return;
    }
    MissionSelectionMapViewController_HandleMissionNodeSelectionManagerDidSelectMissionNode(self, missionNodeVisualController);
}

// ---------------------------------------------------------------- installation

namespace {

struct HookEntry {
    char const* name;
    bool (*available)();
    bool (*install)();
};

template <typename T>
HookEntry entry() {
    return {
        T::name(),
        [] {
            try {
                auto method = T::addr();
                return method && method->methodPointer;
            } catch (std::exception const& e) {
                logger.critical("Looking for {} failed: {}", T::name(), e.what());
                return false;
            }
        },
        [] {
            auto priority = T::install_priority;
            auto result = flamingo::Install(flamingo::HookInfo{
                reinterpret_cast<void*>(T::hook()),
                reinterpret_cast<void*>(T::addr()->methodPointer),
                reinterpret_cast<void**>(T::trampoline()),
                flamingo::HookNameMetadata{.name = T::name()},
                std::move(priority),
            });
            if (!result.has_value()) {
                logger.critical("Could not hook {}: {}", T::name(), result.error());
                return false;
            }
            T::install_handle = result.value().returned_handle;
            return true;
        },
    };
}

}  // namespace

std::string cext::game::installHooks() {
    std::string const version = UnityEngine::Application::get_version();
    logger.info("Game version {}", version);
    if (!version.starts_with(SUPPORTED_GAME_VERSION))
        return fmt::format("this build supports Beat Saber {}, not {}", SUPPORTED_GAME_VERSION, version);

    HookEntry const hooks[] = {
        entry<hook_AchievementsEvaluationHandler_HandleCampaignOverallStatsDataDidUpdate>(),
        entry<hook_MissionSelectionMapViewController_HandleMissionNodeSelectionManagerDidSelectMissionNode>(),
        entry<hook_MissionNodesManager_SetupNodeTree>(),
        // last, because the others only matter once this one adds missions
        entry<hook_MissionNodesManager_Awake>(),
    };
    // look for all of them before changing anything
    for (auto const& hook : hooks)
        if (!hook.available())
            return fmt::format("the game no longer has {}", hook.name);
    for (auto const& hook : hooks)
        if (!hook.install())
            return fmt::format("could not hook {}", hook.name);
    logger.info("All {} hooks installed", std::size(hooks));
    return "";
}
