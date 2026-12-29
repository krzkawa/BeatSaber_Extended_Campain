#include "catalog.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "beatsaber-hook/shared/rapidjson/include/rapidjson/document.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/error/en.h"

namespace cext {

namespace {

using Json = rapidjson::Value;

[[noreturn]] void fail(std::string const& why) { throw std::runtime_error(why); }

std::string text(Json const& value, char const* what) {
    if (!value.IsString() || value.GetStringLength() == 0)
        fail(std::string(what) + " must be a text that is not empty");
    return {value.GetString(), value.GetStringLength()};
}

Json const* find(Json const& object, char const* key) {
    auto const it = object.FindMember(key);
    return it == object.MemberEnd() ? nullptr : &it->value;
}

Json const& require(Json const& object, char const* key) {
    if (auto value = find(object, key))
        return *value;
    fail(std::string("\"") + key + "\" is missing");
}

/// Refuses misspelled keys, which would otherwise be ignored without a word.
void onlyKeys(Json const& object, std::initializer_list<std::string_view> allowed) {
    for (auto const& member : object.GetObject()) {
        std::string_view const key(member.name.GetString(), member.name.GetStringLength());
        if (std::find(allowed.begin(), allowed.end(), key) == allowed.end())
            fail("unknown key \"" + std::string(key) + "\"");
    }
}

template <typename T, size_t N>
T choose(std::string const& name, char const* what, std::pair<std::string_view, T> const (&options)[N]) {
    std::string known;
    for (auto const& [option, value] : options) {
        if (option == name)
            return value;
        known += (known.empty() ? "" : ", ") + std::string(option);
    }
    fail(std::string("unknown ") + what + " \"" + name + "\"; use one of: " + known);
}

constexpr std::pair<std::string_view, int> kDifficulties[] = {{"Easy", 0}, {"Normal", 1}, {"Hard", 2}, {"Expert", 3}, {"ExpertPlus", 4}};
constexpr std::pair<std::string_view, int> kCharacteristics[] = {
    {"Standard", 0}, {"OneSaber", 1}, {"NoArrows", 3}, {"360Degree", 4}, {"90Degree", 5}};
constexpr std::pair<std::string_view, std::string_view> kObjectives[] = {
    {"score", "OBJECTIVE_SCORE"},
    {"combo", "OBJECTIVE_COMBO"},
    {"fullCombo", "OBJECTIVE_FULL_COMBO"},
    {"misses", "OBJECTIVE_MISS"},
    {"badCuts", "OBJECTIVE_BAD_CUTS"},
    {"handsMovement", "OBJECTIVE_HANDS_MOVEMENT"},
};

Objective objective(Json const& json) {
    if (!json.IsObject())
        fail("an objective must be an object");
    onlyKeys(json, {"type", "min", "max", "equal"});
    Objective out;
    auto const name = text(require(json, "type"), "\"type\"");
    // any other objective of the game can be named directly
    out.type = name.starts_with("OBJECTIVE_") ? name : std::string(choose(name, "objective", kObjectives));
    int given = 0;
    for (auto const& [key, compare] : {std::pair{"min", Objective::Compare::Min}, {"max", Objective::Compare::Max}, {"equal", Objective::Compare::Equal}}) {
        auto const value = find(json, key);
        if (!value)
            continue;
        if (!value->IsInt() || value->GetInt() < 0)
            fail(std::string("\"") + key + "\" must be a whole number, 0 or more");
        out.compare = compare;
        out.value = value->GetInt();
        given++;
    }
    int const wanted = out.type == "OBJECTIVE_FULL_COMBO" ? 0 : 1;
    if (given != wanted)
        fail(name + (wanted ? " needs exactly one of \"min\", \"max\" and \"equal\"" : " takes no number"));
    return out;
}

Modifiers modifiers(Json const& json) {
    if (!json.IsArray())
        fail("\"modifiers\" must be a list");
    using M = Modifiers;
    static constexpr std::pair<std::string_view, void (*)(M&)> known[] = {
        {"batteryEnergy", [](M& m) { m.batteryEnergy = true; }},
        {"instaFail", [](M& m) { m.instaFail = true; }},
        {"failOnSaberClash", [](M& m) { m.failOnSaberClash = true; }},
        {"noObstacles", [](M& m) { m.obstacles = M::Obstacles::None; }},
        {"fullHeightObstaclesOnly", [](M& m) { m.obstacles = M::Obstacles::FullHeightOnly; }},
        {"noBombs", [](M& m) { m.noBombs = true; }},
        {"fastNotes", [](M& m) { m.fastNotes = true; }},
        {"strictAngles", [](M& m) { m.strictAngles = true; }},
        {"disappearingArrows", [](M& m) { m.disappearingArrows = true; }},
        {"noArrows", [](M& m) { m.noArrows = true; }},
        {"ghostNotes", [](M& m) { m.ghostNotes = true; }},
        {"proMode", [](M& m) { m.proMode = true; }},
        {"smallCubes", [](M& m) { m.smallCubes = true; }},
        {"fasterSong", [](M& m) { m.speed = M::Speed::Faster; }},
        {"slowerSong", [](M& m) { m.speed = M::Speed::Slower; }},
        {"superFastSong", [](M& m) { m.speed = M::Speed::SuperFast; }},
    };
    M out;
    for (auto const& entry : json.GetArray())
        choose(text(entry, "a modifier"), "modifier", known)(out);
    return out;
}

Level level(Json const& json) {
    if (!json.IsObject())
        fail("a level must be an object");
    onlyKeys(json, {"id", "song", "difficulty", "characteristic", "objectives", "modifiers", "x", "branch", "deadEnd", "barrier"});
    Level out;
    out.id = text(require(json, "id"), "\"id\"");
    if (!std::all_of(out.id.begin(), out.id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; }))
        fail("\"id\" may only have a-z, 0-9 and -");
    out.song = text(require(json, "song"), "\"song\"");
    out.difficulty = choose(text(require(json, "difficulty"), "\"difficulty\""), "difficulty", kDifficulties);
    if (auto value = find(json, "characteristic"))
        out.characteristic = choose(text(*value, "\"characteristic\""), "characteristic", kCharacteristics);
    auto const& objectives = require(json, "objectives");
    if (!objectives.IsArray())
        fail("\"objectives\" must be a list");
    for (auto const& entry : objectives.GetArray()) {
        out.objectives.push_back(objective(entry));
        for (size_t i = 0; i + 1 < out.objectives.size(); i++)
            if (out.objectives[i].type == out.objectives.back().type)
                fail("the same objective is listed twice");
    }
    if (auto value = find(json, "modifiers"))
        out.modifiers = modifiers(*value);
    if (auto value = find(json, "x")) {
        if (!value->IsNumber() || !(std::abs(value->GetDouble()) <= 1))
            fail("\"x\" must be a number from -1 to 1");
        out.x = static_cast<float>(value->GetDouble());
    }
    for (auto const& [key, target] : {std::pair{"branch", &out.branch}, {"deadEnd", &out.deadEnd}, {"barrier", &out.barrier}})
        if (auto value = find(json, key)) {
            if (!value->IsBool())
                fail(std::string("\"") + key + "\" must be true or false");
            *target = value->GetBool();
        }
    if (out.deadEnd && !out.branch)
        fail("only a branch can be a dead end");
    if (out.barrier && out.branch)
        fail("a barrier belongs to the first mission of a number, not to a branch");
    return out;
}

}  // namespace

Catalog parseCatalog(std::string const& json) {
    Catalog out;
    rapidjson::Document document;
    // iterative parsing cannot overflow the stack on deeply nested input
    document.Parse<rapidjson::kParseIterativeFlag | rapidjson::kParseValidateEncodingFlag>(json.data(), json.size());
    if (document.HasParseError()) {
        out.error = std::string("not valid JSON at character ") + std::to_string(document.GetErrorOffset()) + ": " +
                    rapidjson::GetParseError_En(document.GetParseError());
        return out;
    }
    auto const levels = document.IsObject() ? find(document, "levels") : nullptr;
    if (!levels || !levels->IsArray()) {
        out.error = "the file needs a list called \"levels\"";
        return out;
    }
    std::set<std::string> ids;
    int lanes = 0;
    for (auto const& entry : levels->GetArray()) {
        try {
            auto next = level(entry);
            if (!ids.insert(next.id).second)
                fail("the id \"" + next.id + "\" is used twice");
            if (next.branch && out.levels.empty())
                fail("the first entry cannot be a branch");
            lanes = next.branch ? lanes + 1 : 1;
            if (lanes > 4)
                fail("a number can have at most 4 missions");
            out.levels.push_back(std::move(next));
        } catch (std::runtime_error const& e) {
            out.error = "entry " + std::to_string(out.levels.size() + 1) + " is wrong, so the campaign ends before it: " + e.what();
            break;
        }
    }
    return out;
}

}  // namespace cext
