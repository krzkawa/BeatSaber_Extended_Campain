#include "main.hpp"

#include "game/extension.hpp"
#include "game/hooks.hpp"
#include "scotland2/shared/modloader.h"

// A copy of the list, for when the file on the headset is missing or cannot be read.
static constexpr char builtInLevels[] = {
#embed "../assets/levels.json"
};

static modloader::ModInfo modInfo{MOD_ID, VERSION, 0};

extern "C" __attribute__((visibility("default"))) void setup(CModInfo* info) noexcept {
    *info = modInfo.to_c();
    Paper::Logger::RegisterFileContextId(MOD_ID);
    logger.info("CampaignExtended {} set up", VERSION);
}

extern "C" __attribute__((visibility("default"))) void late_load() noexcept {
    cext::game::loadCatalog(LEVELS_FILE, {builtInLevels, sizeof(builtInLevels)});
    if (auto const error = cext::game::installHooks(); !error.empty())
        logger.critical("The campaign stays as it is: {}", error);
}
