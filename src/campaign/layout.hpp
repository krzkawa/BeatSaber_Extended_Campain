#pragma once
// Works out numbers and places for the added missions from the ones the game already has. No game code.
#include <optional>
#include <string>
#include <vector>

namespace cext {

struct MapNode {
    int number = 0;
    float x = 0, y = 0;
};

/// What the list says about a mission's place.
struct Spot {
    /// Sideways place, -1 to 1.
    float x = 0;
    /// Shares its number with the one before it.
    bool branch = false;
    bool deadEnd = false;
    /// There is a barrier in front of this number.
    bool barrier = false;
};

struct Barrier {
    float y = 0;
    /// How many missions must be cleared, original ones included, to get past it.
    int clears = 0;
};

/// Clearing `from` opens `to`. Both count the added missions; -1 is the final original one.
struct Link {
    int from = 0, to = 0;
    bool operator==(Link const&) const = default;
};

struct Layout {
    std::vector<MapNode> nodes;
    /// For each node: 0 if it has its number for itself, or 'a', 'b' and so on.
    std::vector<char> letters;
    std::vector<Link> links;
    std::vector<Barrier> barriers;
    /// How much longer the map becomes, in the units of the missions' positions.
    float extraHeight = 0;
    /// 1 if the campaign climbs, -1 if it runs downwards.
    float direction = 1;
    /// Why nothing can be added, or empty.
    std::string error;
};

/// Continues the map past its last mission, in the direction it already runs. Missions are as far apart as the
/// original ones, but at least `minimumStep`.
/// Each branch goes on with the same letter on the next number. Where that number has fewer missions, the ways join, and
/// clearing any one of them is enough. Without `join`, only the first way goes on.
/// A barrier asks for nine tenths of the original missions, one mission of every added number before it, and half of the
/// other missions there. So it can always be opened, and never needs every branch.
Layout planLayout(std::vector<MapNode> const& original, std::vector<Spot> const& spots, float minimumStep, bool join);

}  // namespace cext
