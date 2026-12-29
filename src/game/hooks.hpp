#pragma once
#include <string>

namespace cext::game {
/// Installs the hooks that let the campaign be extended. Returns why not, or an empty string.
std::string installHooks();
}  // namespace cext::game
