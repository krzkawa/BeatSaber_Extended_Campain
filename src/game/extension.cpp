#include "extension.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

#include "../campaign/catalog.hpp"
#include "../campaign/layout.hpp"
#include "GlobalNamespace/BeatmapBasicData.hpp"
#include "GlobalNamespace/BeatmapCharacteristic.hpp"
#include "GlobalNamespace/BeatmapDifficulty.hpp"
#include "GlobalNamespace/BeatmapKey.hpp"
#include "GlobalNamespace/BeatmapLevel.hpp"
#include "GlobalNamespace/BeatmapLevelsModel.hpp"
#include "GlobalNamespace/GameplayModifiers.hpp"
#include "GlobalNamespace/MissionDataSO.hpp"
#include "GlobalNamespace/MissionNode.hpp"
#include "GlobalNamespace/MissionNodeConnection.hpp"
#include "GlobalNamespace/MissionNodeVisualController.hpp"
#include "GlobalNamespace/MissionNodesManager.hpp"
#include "GlobalNamespace/MissionObjective.hpp"
#include "GlobalNamespace/MissionObjectiveTypeSO.hpp"
#include "GlobalNamespace/MissionStage.hpp"
#include "GlobalNamespace/MissionStagesManager.hpp"
#include "GlobalNamespace/MissionToggle.hpp"
#include "HMUI/ButtonBinder.hpp"
#include "HMUI/ScrollView.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/HideFlags.hpp"
#include "UnityEngine/Object.hpp"
#include "UnityEngine/Rect.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "UnityEngine/Resources.hpp"
#include "UnityEngine/ScriptableObject.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/UI/Image.hpp"
#include "UnityEngine/Vector2.hpp"
#include "UnityEngine/Vector3.hpp"
#include "main.hpp"

using namespace GlobalNamespace;
using UnityEngine::Object;
using UnityEngine::RectTransform;
using UnityEngine::Transform;
using UnityEngine::Vector3;

namespace cext::game {

namespace {

Catalog catalog;

std::string toString(StringW text) { return text ? std::string(text) : std::string(); }

/// All missions reachable from this one, each once.
void collect(MissionNode* node, std::vector<MissionNode*>& found) {
    if (!node || std::find(found.begin(), found.end(), node) != found.end())
        return;
    found.push_back(node);
    if (auto children = node->_childNodes)
        for (auto child : children)
            collect(child, found);
}

Vector3 placeOf(MissionNode* node) { return node->_rectTransform->get_localPosition(); }

// ---------------------------------------------------------------- objectives

/// Uses the game's own objective types, so that its checkers, texts and number formats apply.
class Objectives {
   public:
    explicit Objectives(std::vector<MissionNode*> const& original) {
        for (auto type : UnityEngine::Resources::FindObjectsOfTypeAll<UnityW<MissionObjectiveTypeSO>>())
            if (type)
                types_.try_emplace(toString(type->get_objectiveName()), type.ptr());
        for (auto node : original) {
            if (!node->_missionDataSO || !node->_missionDataSO->_missionObjectives)
                continue;
            for (auto objective : node->_missionDataSO->_missionObjectives)
                if (objective && objective->_type)
                    // prefer the ones that are known to work in a mission
                    types_.insert_or_assign(toString(objective->_type->get_objectiveName()), objective->_type.ptr());
        }
    }

    bool has(std::string const& type) const { return types_.contains(type); }

    std::string names() const {
        std::string out;
        for (auto const& [name, type] : types_)
            out += (out.empty() ? "" : ", ") + name;
        return out;
    }

    ArrayW<MissionObjective*> make(std::vector<Objective> const& wanted) const {
        auto out = ArrayW<MissionObjective*>::New(wanted.size());
        for (size_t i = 0; i < wanted.size(); i++)
            out[i] = MissionObjective::New_ctor(
                types_.at(wanted[i].type), MissionObjective_ReferenceValueComparisonType(static_cast<int>(wanted[i].compare)), wanted[i].value
            );
        return out;
    }

   private:
    std::map<std::string, MissionObjectiveTypeSO*> types_;
};

GameplayModifiers* makeModifiers(Modifiers const& m) {
    return GameplayModifiers::New_ctor(
        m.batteryEnergy ? GameplayModifiers_EnergyType::Battery : GameplayModifiers_EnergyType::Bar, false, m.instaFail, m.failOnSaberClash,
        GameplayModifiers_EnabledObstacleType(static_cast<int>(m.obstacles)), m.noBombs, m.fastNotes, m.strictAngles, m.disappearingArrows,
        GameplayModifiers_SongSpeed(static_cast<int>(m.speed)), m.noArrows, m.ghostNotes, m.proMode, false, m.smallCubes
    );
}

// ---------------------------------------------------------------- missions

MissionDataSO* makeMission(Level const& level, Objectives const& objectives) {
    auto mission = UnityEngine::ScriptableObject::CreateInstance<UnityW<MissionDataSO>>();
    mission->set_name(kMissionIdPrefix + level.id);
    mission->set_hideFlags(UnityEngine::HideFlags::DontUnloadUnusedAsset);
    mission->_levelId = level.song;
    mission->_songName = level.song;
    mission->_beatmapDifficulty = BeatmapDifficulty(level.difficulty);
    mission->_beatmapCharacteristic = BeatmapCharacteristic(level.characteristic);
    mission->_missionObjectives = objectives.make(level.objectives);
    mission->_gameplayModifiers = makeModifiers(level.modifiers);
    return mission;
}

/// Copies an original mission's button and gives it our mission.
void addNode(MissionNode* pattern, Level const& level, MapNode const& place, std::string const& letter, Objectives const& objectives, std::vector<MissionNode*>& created) {
    auto parent = pattern->get_transform()->get_parent();
    auto node = Object::Instantiate<UnityW<MissionNode>>(UnityW<MissionNode>(pattern), parent.ptr(), false);
    created.push_back(node);
    node->_childNodes = ArrayW<UnityW<MissionNode>>::New(0);
    node->_missionDataSO = makeMission(level, objectives);
    node->_numberPartName = place.number;
    node->_letterPartName = letter;
    node->get_gameObject()->set_name(kMissionIdPrefix + level.id);
    auto position = placeOf(pattern);
    position.x = place.x;
    position.y = place.y;
    node->_rectTransform->set_localPosition(position);
    node->_missionNodeVisualController->_missionToggle->SetText(node->get_formattedMissionNodeName());
}

/// The game makes a mission's id from its number and letter, and saves progress by it. Two missions with one id would
/// share their progress.
void checkIds(std::vector<MissionNode*> const& original, std::vector<MissionNode*> const& created) {
    std::set<std::string> ids;
    for (auto node : original)
        ids.insert(toString(node->get_missionId()));
    for (auto node : created) {
        auto const id = toString(node->get_missionId());
        if (id.empty() || !ids.insert(id).second)
            throw std::runtime_error("mission " + std::to_string(node->_numberPartName) + " would get the id \"" + id + "\", which is empty or taken");
        if (!isAdded(node))
            throw std::runtime_error("mission " + std::to_string(node->_numberPartName) + " cannot be told from an original one");
    }
    logger.info("Added missions have the ids {1} to {2}, after {0} original ones", original.size(), toString(created.front()->get_missionId()), toString(created.back()->get_missionId()));
}

/// Runs a step that only affects looks. If it fails, the missions stay.
template <class Step>
void optional(char const* what, Step const& step) {
    try {
        step();
        return;
    } catch (std::exception const& e) {
        logger.error("Could not add {}: {}", what, e.what());
    } catch (...) {
        logger.error("Could not add {}: the game reported an error", what);
    }
}

void connect(MissionNodeConnection* pattern, MissionNode* from, MissionNode* to) {
    auto parent = pattern->get_transform()->get_parent();
    auto line = Object::Instantiate<UnityW<MissionNodeConnection>>(UnityW<MissionNodeConnection>(pattern), parent.ptr(), false);
    line->Setup(from->_missionNodeVisualController, to->_missionNodeVisualController);
    line->UpdateConnectionRectTransform();
}

// ---------------------------------------------------------------- map

/// Repeats the map picture past its end until the new part is covered. Every other copy is upside down, so that
/// neighbours meet without a visible edge.
void extendPicture(RectTransform* content, float extra, float direction) {
    for (auto picture : content->GetComponentsInChildren<UnityW<UnityEngine::UI::Image>>(true)) {
        if (toString(picture->get_name()) != "Map")
            continue;
        auto original = picture->get_rectTransform();
        auto const scale = original->get_localScale();
        auto rect = original->get_rect();
        float const height = rect.get_height() * scale.y;
        if (original->get_childCount() > 0 || !(height > 0))
            break;
        // where the copies start, seen from the picture's own position
        float const edge = (direction > 0 ? rect.get_yMax() : rect.get_yMin()) * scale.y;
        // a sane limit, in case the picture is not what we think it is
        int const copies = static_cast<int>(std::min(std::ceil(extra / height), 20.f));
        for (int i = 1; i <= copies; i++) {
            bool const flipped = i % 2 == 1;
            auto copy = Object::Instantiate<UnityW<UnityEngine::UI::Image>>(picture, original->get_parent().ptr(), false);
            auto place = copy->get_rectTransform();
            place->SetSiblingIndex(original->GetSiblingIndex() + i);
            auto position = original->get_localPosition();
            position.y += flipped ? 2 * edge + direction * static_cast<float>(i - 1) * height : direction * static_cast<float>(i) * height;
            place->set_localPosition(position);
            place->set_localScale({scale.x, flipped ? -scale.y : scale.y, scale.z});
        }
        return;
    }
    logger.warn("The map picture was not found or cannot be copied, so the added missions have no picture behind them");
}

/// Makes the scrolled area longer where the campaign ends, without moving or stretching anything that is in it.
void extendMap(HMUI::ScrollView* scroll, float extra, float direction) {
    RectTransform* const content = scroll->_contentRectTransform;
    struct Place {
        Transform* transform;
        RectTransform* rect;  // not everything has a size
        Vector3 position;
        float height;
    };
    std::vector<Place> places;
    int const count = content->get_childCount();
    for (int i = 0; i < count; i++) {
        Transform* const child = content->GetChild(i);
        auto const rect = i2c::try_cast<RectTransform*>(child);
        places.push_back({child, rect, child->get_localPosition(), rect ? rect->get_rect().get_height() : 0});
    }
    // the end that stays where it is
    auto const start = [&] {
        auto rect = content->get_rect();
        return direction > 0 ? rect.get_yMin() : rect.get_yMax();
    };
    float const before = start(), height = content->get_rect().get_height();
    content->SetSizeWithCurrentAnchors(UnityEngine::RectTransform_Axis::Vertical, height + extra);
    float const moved = start() - before;
    for (auto& [child, rect, position, size] : places) {
        if (rect && rect->get_rect().get_height() != size)
            rect->SetSizeWithCurrentAnchors(UnityEngine::RectTransform_Axis::Vertical, size);
        position.y += moved;
        child->set_localPosition(position);
    }
    logger.info("The map grew from {} to {}", height, content->get_rect().get_height());
    optional("the map picture", [&] { extendPicture(content, extra, direction); });
    // It measures itself once, when it wakes up. If that has happened already, let it start over.
    if (scroll->_buttonBinder) {
        scroll->OnDestroy();
        scroll->Awake();
    }
}

HMUI::ScrollView* scrollViewAround(MissionNode* node) {
    for (Transform* at = node->get_transform(); at; at = at->get_parent())
        if (auto scroll = at->GetComponent<UnityW<HMUI::ScrollView>>())
            return scroll;
    return nullptr;
}

bool isBarrier(MissionStage* gate) { return toString(gate->get_gameObject()->get_name()).starts_with(kMissionIdPrefix); }

/// The game always needs one gate that is still locked, and nothing beyond that gate can be played. The original one
/// that never opens is right after the final original mission, hidden by the end of the map, so it has to move past
/// our missions. Moves only gates that are still in the way, so it can be called again.
bool moveLastGate(std::set<MissionStage*> const& gates, MissionNode* final, MissionNode* last, int originalMissions, int allMissions) {
    float const before = placeOf(final).y, after = placeOf(last).y;
    bool found = false;
    for (auto gate : gates) {
        if (isBarrier(gate))
            continue;
        auto position = gate->_rectTransform->get_localPosition();
        logger.info("Gate at height {} opens after {} missions", position.y, gate->_minimumMissionsToUnlock);
        if (gate->_minimumMissionsToUnlock <= originalMissions)
            continue;
        found = true;
        // our missions count as cleared ones too and must not open it
        gate->_minimumMissionsToUnlock = std::max(gate->_minimumMissionsToUnlock, allMissions + 1);
        if ((position.y - after) * (after - before) > 0)
            continue;
        position.y += after - before;
        gate->_rectTransform->set_localPosition(position);
        logger.info("It never opens, so it was moved to height {}, beyond the last mission at {}", position.y, after);
    }
    return found;
}

void addGates(std::set<MissionStage*>& gates, ArrayW<UnityW<MissionStage>> const& more) {
    if (more)
        for (auto gate : more)
            if (gate && gate->_rectTransform)
                gates.insert(gate.ptr());
}

/// Where barriers go on the map that was extended last.
std::vector<Barrier> barriers;

/// Copies one of the game's gates for each barrier and lists them the way the game does, by number of missions.
void addBarriers(MissionStagesManager* manager, std::set<MissionStage*> const& gates, int originalMissions) {
    if (gates.empty() || barriers.empty() || std::any_of(gates.begin(), gates.end(), [](auto gate) { return isBarrier(gate); }))
        return;
    std::vector<MissionStage*> all(gates.begin(), gates.end());
    // an ordinary one if there is one, not the one that never opens
    auto const pattern = *std::min_element(all.begin(), all.end(), [](auto a, auto b) { return a->_minimumMissionsToUnlock < b->_minimumMissionsToUnlock; });
    int least = 0;
    for (auto gate : gates)
        if (gate->_minimumMissionsToUnlock <= originalMissions)
            least = std::max(least, gate->_minimumMissionsToUnlock);
    for (auto const& barrier : barriers) {
        auto gate = Object::Instantiate<UnityW<MissionStage>>(UnityW<MissionStage>(pattern), pattern->get_transform()->get_parent().ptr(), false);
        gate->get_gameObject()->set_name(std::string(kMissionIdPrefix) + "barrier");
        // the game expects gates that are further on to need more missions
        gate->_minimumMissionsToUnlock = std::max(barrier.clears, least);
        auto position = pattern->_rectTransform->get_localPosition();
        position.y = barrier.y;
        gate->_rectTransform->set_localPosition(position);
        all.push_back(gate);
    }
    std::stable_sort(all.begin(), all.end(), [](auto a, auto b) { return a->_minimumMissionsToUnlock < b->_minimumMissionsToUnlock; });
    auto list = ArrayW<UnityW<MissionStage>>::New(all.size());
    for (size_t i = 0; i < all.size(); i++)
        list[i] = all[i];
    manager->_missionStages = list;
    logger.info("Added {} barriers, which open after {} to {} missions", barriers.size(), barriers.front().clears, barriers.back().clears);
}

void extend(MissionNodesManager* manager, std::vector<MissionNode*>& created) {
    MissionNode* const final = manager->_finalMissionNode;
    std::vector<MissionNode*> original;
    collect(manager->_rootMissionNode, original);
    if (!final || std::find(original.begin(), original.end(), final) == original.end())
        throw std::runtime_error("the final original mission was not found");
    if (std::any_of(original.begin(), original.end(), isAdded))
        return;

    barriers.clear();
    auto levels = catalog.levels;
    Objectives const objectives(original);
    for (size_t i = 0; i < levels.size(); i++) {
        for (auto const& objective : levels[i].objectives) {
            if (objectives.has(objective.type))
                continue;
            logger.error(
                "The game has no objective {}, so the campaign ends before \"{}\". It has: {}", objective.type, levels[i].id, objectives.names()
            );
            levels.resize(i);
            break;
        }
    }
    if (levels.empty())
        return;

    // The final mission's button may look special, so copy the one before it.
    MissionNode* pattern = nullptr;
    for (auto node : original)
        if (node != final && node->get_transform()->get_parent() == final->get_transform()->get_parent() &&
            (!pattern || node->_numberPartName > pattern->_numberPartName))
            pattern = node;
    if (!pattern)
        throw std::runtime_error("there is no original mission next to the final one to copy");
    auto const scroll = scrollViewAround(final);
    if (!scroll || !scroll->_contentRectTransform)
        throw std::runtime_error("the scrolled part of the campaign map was not found");
    if (!manager->_missionStagesManager)
        throw std::runtime_error("the gates of the campaign map were not found");

    std::vector<MapNode> places;
    for (auto node : original)
        places.push_back({node->_numberPartName, placeOf(node).x, placeOf(node).y});
    std::vector<Spot> spots;
    for (auto const& level : levels)
        spots.push_back({level.x, level.branch, level.deadEnd, level.barrier});
    // Joining ways needs a game that opens a mission after any one of those before it. The original campaign shows
    // whether it does: it would not have such missions otherwise.
    std::map<MissionNode*, int> ways;
    bool joins = false, capitals = false;
    for (auto node : original) {
        auto const letter = toString(node->_letterPartName);
        capitals |= !letter.empty() && letter[0] >= 'A' && letter[0] <= 'Z';
        if (node->_childNodes)
            for (auto child : node->_childNodes)
                joins |= child && ++ways[child.ptr()] > 1;
    }
    logger.info("Original branches: letters are {}, ways {}", capitals ? "capitals" : "small", joins ? "join again" : "never join");
    // a little more than touching each other
    auto const layout = planLayout(places, spots, pattern->_rectTransform->get_rect().get_height() * 1.25f, joins);
    logger.info(
        "The original campaign has {} missions, from {} at height {} to {} at height {}; the last one is {}", original.size(),
        original.front()->_numberPartName, placeOf(original.front()).y, final->_numberPartName, placeOf(final).y, layout.direction > 0 ? "above" : "below"
    );
    if (!layout.error.empty())
        throw std::runtime_error(layout.error);

    // The campaign works without lines, so they are no reason to give up.
    MissionNodeConnection* line = nullptr;
    if (manager->_connectionsParentObject)
        for (auto candidate : manager->_connectionsParentObject->GetComponentsInChildren<UnityW<MissionNodeConnection>>(true)) {
            line = candidate;
            break;
        }
    if (!line)
        logger.warn("The original campaign has no line to copy, so the added missions are not joined by lines");

    for (size_t i = 0; i < levels.size(); i++) {
        char const letter = layout.letters[i];
        addNode(pattern, levels[i], layout.nodes[i], letter ? std::string(1, capitals ? static_cast<char>(letter - 'a' + 'A') : letter) : "", objectives, created);
    }
    checkIds(original, created);

    // positions of missions are in their parent's units, the size of the map is in its own
    auto parent = final->get_transform()->get_parent();
    RectTransform* const content = scroll->_contentRectTransform;
    auto const heightIn = [&](float y) { return content->InverseTransformPoint(parent->TransformPoint(Vector3{0, y, 0})).y; };
    float const unit = heightIn(1) - heightIn(0);
    extendMap(scroll, layout.extraHeight * unit, layout.direction);

    // the game fills its own list of gates only when it wakes up, which is after this
    std::set<MissionStage*> gates;
    addGates(gates, scroll->GetComponentsInChildren<UnityW<MissionStage>>(true));
    addGates(gates, manager->_missionStagesManager->GetComponentsInChildren<UnityW<MissionStage>>(true));
    addGates(gates, manager->_missionStagesManager->_missionStages);
    auto const count = static_cast<int>(original.size());
    if (!moveLastGate(gates, final, created.back(), count, count + static_cast<int>(created.size())))
        logger.info("No gate that never opens was found yet");

    // the game's list of gates is complete only after it wakes up, so checkGates adds them
    barriers = layout.barriers;

    // Joining them to the original campaign comes last: until here, the game cannot reach them.
    for (auto const& link : layout.links) {
        MissionNode* const from = link.from < 0 ? final : created[link.from];
        MissionNode* const node = created[link.to];
        if (line)
            optional("a line", [&] { connect(line, from, node); });
        auto const old = from->_childNodes;
        auto const count = old ? old.size() : 0;
        auto children = ArrayW<UnityW<MissionNode>>::New(count + 1);
        for (size_t i = 0; i < count; i++)
            children[i] = old[i];
        children[count] = node;
        from->_childNodes = children;
    }
    logger.info(
        "Added {} missions, {} to {}, after {} original ones", created.size(), created.front()->_numberPartName, created.back()->_numberPartName,
        original.size()
    );
}

/// Takes out everything the original campaign may already lead to.
void remove(MissionNodesManager* manager, std::vector<MissionNode*> const& created) {
    if (MissionNode* const final = manager->_finalMissionNode; final && final->_childNodes) {
        std::vector<MissionNode*> kept;
        for (auto child : final->_childNodes)
            if (child && !isAdded(child))
                kept.push_back(child);
        auto children = ArrayW<UnityW<MissionNode>>::New(kept.size());
        for (size_t i = 0; i < kept.size(); i++)
            children[i] = kept[i];
        final->_childNodes = children;
    }
    if (manager->_connectionsParentObject)
        for (auto line : manager->_connectionsParentObject->GetComponentsInChildren<UnityW<MissionNodeConnection>>(true))
            if (line->_childMissionNode && isAdded(line->_childMissionNode->_missionNode))
                Object::DestroyImmediate(line->get_gameObject());
    for (auto node : created)
        Object::DestroyImmediate(node->get_gameObject());
}

}  // namespace

void loadCatalog(std::string const& path, std::string const& builtIn) {
    std::ifstream file(path, std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(file), {}};
    if (text.empty()) {
        logger.error("Cannot read {}, so the missions that came with the mod are used", path);
        text = builtIn;
    }
    catalog = parseCatalog(text);
    if (!catalog.error.empty())
        logger.error("{}: {}", path, catalog.error);
    logger.info("Read {} missions", catalog.levels.size());
}

void extendCampaign(MissionNodesManager* manager) {
    std::vector<MissionNode*> created;
    try {
        extend(manager, created);
        return;
    } catch (std::exception const& e) {
        logger.critical("The campaign was not extended: {}", e.what());
    } catch (...) {
        // an exception of the game itself is not a std::exception
        logger.critical("The campaign was not extended: the game reported an error");
    }
    try {
        remove(manager, created);
    } catch (...) {
        logger.critical("Could not remove all added missions");
    }
}

void checkGates(MissionNodesManager* manager) {
    try {
        MissionNode* last = nullptr;
        int added = 0;
        if (!manager->_allMissionNodes || !manager->_missionStagesManager)
            return;
        for (auto node : manager->_allMissionNodes)
            if (isAdded(node)) {
                added++;
                if (!last || node->_numberPartName > last->_numberPartName)
                    last = node;
            }
        if (!last)
            return;
        std::set<MissionStage*> gates;
        addGates(gates, manager->_missionStagesManager->_missionStages);
        auto const all = static_cast<int>(manager->_allMissionNodes.size());
        if (!moveLastGate(gates, manager->_finalMissionNode, last, all - added, all))
            logger.warn("The original campaign has no gate that never opens");
        else
            addBarriers(manager->_missionStagesManager, gates, all - added);
    } catch (std::exception const& e) {
        logger.error("Could not check the gates: {}", e.what());
    } catch (...) {
        logger.error("Could not check the gates: the game reported an error");
    }
}

bool isAdded(MissionNode* node) {
    return node && node->_missionDataSO && toString(node->_missionDataSO->get_name()).starts_with(kMissionIdPrefix);
}

bool isPlayable(MissionDataSO* mission, BeatmapLevelsModel* songs) {
    auto const song = songs->GetBeatmapLevel(mission->_levelId, true);
    if (!song)
        return false;
    // the game itself compares ids exactly
    mission->_levelId = song->levelID;
    return song->GetDifficultyBeatmapData(mission->get_beatmapKey()) != nullptr;
}

OriginalMissionsOnly::OriginalMissionsOnly(MissionNodesManager* manager) : manager_(manager) {
    if (!manager || !manager->_allMissionNodes)
        return;
    auto const all = manager->_allMissionNodes;
    std::vector<MissionNode*> original;
    for (auto node : all)
        if (!isAdded(node))
            original.push_back(node);
    if (original.size() == all.size())
        return;
    auto shown = ArrayW<UnityW<MissionNode>>::New(original.size());
    for (size_t i = 0; i < original.size(); i++)
        shown[i] = original[i];
    all_ = all.convert();
    manager->_allMissionNodes = shown;
}

OriginalMissionsOnly::~OriginalMissionsOnly() {
    if (all_)
        manager_->_allMissionNodes = ArrayW<UnityW<MissionNode>>(all_);
}

}  // namespace cext::game
