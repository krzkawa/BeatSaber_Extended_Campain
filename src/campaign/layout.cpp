#include "layout.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace cext {

Layout planLayout(std::vector<MapNode> const& original, std::vector<Spot> const& spots, float minimumStep, bool join) {
    Layout out;
    // a number can have several missions, such as 5a and 5b, at slightly different heights
    std::map<int, std::pair<float, int>> rows;
    for (auto const& node : original) {
        auto& [sum, count] = rows[node.number];
        sum += node.y;
        count++;
    }
    auto const height = [](auto const& row) { return row.second.first / static_cast<float>(row.second.second); };
    float const climb = rows.size() < 2 ? 0 : height(*rows.rbegin()) - height(*rows.begin());
    if (!(std::abs(climb) > 0)) {
        out.error = "the original campaign map has no direction to continue in";
        return out;
    }
    // the campaign climbs from the bottom of the map to the top, but nothing here depends on that
    out.direction = climb > 0 ? 1.f : -1.f;
    float const step = std::max(std::abs(climb) / static_cast<float>(rows.size() - 1), minimumStep);
    float end = original.front().y;
    for (auto const& node : original)
        end = out.direction > 0 ? std::max(end, node.y) : std::min(end, node.y);
    auto const [left, right] = std::minmax_element(original.begin(), original.end(), [](auto const& a, auto const& b) { return a.x < b.x; });
    float const centre = (left->x + right->x) / 2, reach = (right->x - left->x) / 2;
    std::vector<std::vector<int>> added;
    for (size_t i = 0; i < spots.size(); i++) {
        if (!spots[i].branch || added.empty())
            added.emplace_back();
        added.back().push_back(static_cast<int>(i));
        auto const beyond = static_cast<int>(added.size());
        if (spots[i].barrier) {
            int const numbers = beyond - 1, branches = static_cast<int>(i) - numbers;
            out.barriers.push_back({end + out.direction * step * (static_cast<float>(beyond) - 0.5f), static_cast<int>(original.size()) * 9 / 10 + numbers + branches / 2});
        }
        out.nodes.push_back({rows.rbegin()->first + beyond, centre + spots[i].x * reach, end + out.direction * step * static_cast<float>(beyond)});
    }
    out.extraHeight = step * static_cast<float>(added.size());

    out.letters.resize(spots.size());
    std::vector<int> before{-1};
    for (auto const& row : added) {
        auto const goesOn = [&](size_t lane) { return lane < before.size() && (before[lane] < 0 || !spots[before[lane]].deadEnd); };
        for (size_t lane = 0; lane < row.size(); lane++) {
            if (row.size() > 1)
                out.letters[row[lane]] = static_cast<char>('a' + lane);
            out.links.push_back({before[goesOn(lane) ? lane : 0], row[lane]});
        }
        for (size_t lane = row.size(); join && lane < before.size(); lane++)
            if (goesOn(lane))
                out.links.push_back({before[lane], row.back()});
        before = row;
    }
    return out;
}

}  // namespace cext
