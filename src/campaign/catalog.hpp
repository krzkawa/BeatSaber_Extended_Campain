#pragma once
// The list of added missions, as written in levels.json. No game code.
#include <optional>
#include <string>
#include <vector>

namespace cext {

struct Objective {
    enum class Compare { None, Equal, Max, Min };
    /// The game's own name for it, for example OBJECTIVE_SCORE.
    std::string type;
    Compare compare = Compare::None;
    int value = 0;
};

struct Modifiers {
    enum class Obstacles { All, FullHeightOnly, None };
    enum class Speed { Normal, Faster, Slower, SuperFast };
    Obstacles obstacles = Obstacles::All;
    Speed speed = Speed::Normal;
    bool batteryEnergy = false;
    bool instaFail = false;
    bool failOnSaberClash = false;
    bool noBombs = false;
    bool fastNotes = false;
    bool strictAngles = false;
    bool disappearingArrows = false;
    bool noArrows = false;
    bool ghostNotes = false;
    bool proMode = false;
    bool smallCubes = false;
};

struct Level {
    /// Names the mission's objects in the game.
    std::string id;
    /// The game's id of the song: "Origins", or "custom_level_<HASH>".
    std::string song;
    /// Values of the game's BeatmapDifficulty and BeatmapCharacteristic.
    int difficulty = 0;
    int characteristic = 0;
    std::vector<Objective> objectives;
    Modifiers modifiers;
    /// Sideways place on the map, from -1 (left edge of the original missions) to 1 (right edge).
    float x = 0;
    /// Shares its number with the entry before it, as 5b does with 5a.
    bool branch = false;
    /// A branch that leads nowhere, so nobody has to clear it.
    bool deadEnd = false;
    /// A barrier in front of this number opens after a number of cleared missions.
    bool barrier = false;
};

struct Catalog {
    std::vector<Level> levels;
    /// Why the list ends early or is empty. Empty if everything was read.
    std::string error;
};

/// Reads the list. A bad entry ends the list there, so that no later mission ever moves to another number.
Catalog parseCatalog(std::string const& json);

}  // namespace cext
