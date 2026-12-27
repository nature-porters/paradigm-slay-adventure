// =============================================================================
// File: Classes/network/CoopRunStateCodec.cpp
// Owner: D
// Cooperative adventure snapshot serialization and validation.
// =============================================================================

#include "network/CoopRunStateCodec.h"

#include <algorithm>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <stdexcept>
#include <utility>

#include <nlohmann_json/json.hpp>

namespace ccg {
    namespace {

        using Json = nlohmann::json;

        constexpr int kMaxMapNodes = 256;
        constexpr int kMaxMapRows = 64;
        constexpr int kMaxDeckSize = 512;
        constexpr int kMaxRelics = 256;
        constexpr int kMaxRewardChoices = 16;
        constexpr int kMaxEventOptions = 16;

        bool Fail(
            std::string* error,
            const std::string& message
        ) {
            if (error) {
                *error = message;
            }
            return false;
        }

        // Read integers without silently accepting floating-point
        // values or overflowing the destination type.
        uint64_t ReadUnsigned(const Json& value) {
            if (value.is_number_unsigned()) {
                return value.get<uint64_t>();
            }

            if (value.is_number_integer()) {
                const auto number = value.get<int64_t>();

                if (number >= 0) {
                    return static_cast<uint64_t>(number);
                }
            }

            throw std::runtime_error(
                "Expected unsigned integer"
            );
        }

        uint32_t ReadUint32(const Json& value) {
            const auto number = ReadUnsigned(value);

            if (number > std::numeric_limits<uint32_t>::max()) {
                throw std::runtime_error(
                    "Unsigned integer overflow"
                );
            }

            return static_cast<uint32_t>(number);
        }

        int ReadInt(const Json& value) {
            if (value.is_number_unsigned()) {
                const auto number = value.get<uint64_t>();

                if (number >
                    static_cast<uint64_t>(
                        std::numeric_limits<int>::max()
                        )) {
                    throw std::runtime_error(
                        "Integer overflow"
                    );
                }

                return static_cast<int>(number);
            }

            if (!value.is_number_integer()) {
                throw std::runtime_error(
                    "Expected integer"
                );
            }

            const auto number = value.get<int64_t>();

            if (number < std::numeric_limits<int>::min() ||
                number > std::numeric_limits<int>::max()) {
                throw std::runtime_error(
                    "Integer overflow"
                );
            }

            return static_cast<int>(number);
        }

        std::vector<int> ReadIntArray(
            const Json& value,
            size_t limit
        ) {
            if (!value.is_array() || value.size() > limit) {
                throw std::runtime_error(
                    "Invalid integer array"
                );
            }

            std::vector<int> result;

            for (const auto& item : value) {
                result.push_back(ReadInt(item));
            }

            return result;
        }

        template <typename T>
        std::vector<T> ReadStringArray(
            const Json& value,
            size_t limit
        ) {
            if (!value.is_array() || value.size() > limit) {
                throw std::runtime_error(
                    "Invalid string array"
                );
            }

            std::vector<T> result;

            for (const auto& item : value) {
                result.push_back(item.get<T>());
            }

            return result;
        }

        template <typename T>
        bool ValidIds(
            const std::vector<T>& values,
            size_t limit
        ) {
            if (values.size() > limit) {
                return false;
            }

            for (const auto& value : values) {
                if (value.empty() || value.size() > 128) {
                    return false;
                }
            }

            return true;
        }

        // -----------------------------------------------------------------------------
        // Map node serialization
        // -----------------------------------------------------------------------------

        Json EncodeNode(const MapNode& node) {
            return Json{
                {"id", node.id},
                {"row", node.row},
                {"type", static_cast<int>(node.type)},
                {"encounter", node.encounter},
                {"next", node.next},
                {"visited", node.visited}
            };
        }

        MapNode DecodeNode(const Json& value) {
            MapNode node;

            node.id = ReadInt(value.at("id"));
            node.row = ReadInt(value.at("row"));

            const int type = ReadInt(value.at("type"));

            if (type < static_cast<int>(NodeType::kBattle) ||
                type > static_cast<int>(NodeType::kBoss)) {
                throw std::runtime_error(
                    "Invalid map node type"
                );
            }

            node.type = static_cast<NodeType>(type);

            node.encounter =
                value.at("encounter").get<std::string>();

            node.next = ReadIntArray(
                value.at("next"), kMaxMapNodes
            );

            node.visited =
                value.at("visited").get<bool>();

            return node;
        }

        // -----------------------------------------------------------------------------
        // Player serialization
        // -----------------------------------------------------------------------------

        Json EncodePlayer(const CoopPlayerRunState& player) {
            return Json{
                {"player_id", player.player_id},
                {"character", player.character},
                {"hp", player.hp},
                {"max_hp", player.max_hp},
                {"max_energy", player.max_energy},
                {"gold", player.gold},
                {"deck", player.deck},
                {"relics", player.relics},
                {"reward_choices", player.reward_choices},
                {"reward_completed", player.reward_completed}
            };
        }

        CoopPlayerRunState DecodePlayer(const Json& value) {
            CoopPlayerRunState player;

            player.player_id =
                ReadInt(value.at("player_id"));

            player.character =
                value.at("character").get<CharacterId>();

            player.hp =
                ReadInt(value.at("hp"));

            player.max_hp =
                ReadInt(value.at("max_hp"));

            player.max_energy =
                ReadInt(value.at("max_energy"));

            player.gold =
                ReadInt(value.at("gold"));

            player.deck = ReadStringArray<CardDefId>(
                value.at("deck"), kMaxDeckSize
            );

            player.relics = ReadStringArray<RelicDefId>(
                value.at("relics"), kMaxRelics
            );

            player.reward_choices =
                ReadStringArray<CardDefId>(
                    value.at("reward_choices"),
                    kMaxRewardChoices
                );

            player.reward_completed =
                value.at("reward_completed").get<bool>();

            return player;
        }

        // -----------------------------------------------------------------------------
        // Map serialization
        // -----------------------------------------------------------------------------

        Json EncodeMap(const CoopMapState& map) {
            Json nodes = Json::array();

            for (const auto& node : map.nodes) {
                nodes.push_back(EncodeNode(node));
            }

            return Json{
                {"map_id", map.map_id},
                {"start_node", map.start_node},
                {"current_node", map.current_node},
                {"rows", map.rows},
                {"floor", map.floor},
                {"nodes", nodes},
                {"visited", map.visited},
                {"reachable", map.reachable}
            };
        }

        CoopMapState DecodeMap(const Json& value) {
            CoopMapState map;

            map.map_id =
                value.at("map_id").get<std::string>();

            map.start_node =
                ReadInt(value.at("start_node"));

            map.current_node =
                ReadInt(value.at("current_node"));

            map.rows =
                ReadInt(value.at("rows"));

            map.floor =
                ReadInt(value.at("floor"));

            const auto& nodes = value.at("nodes");

            if (!nodes.is_array() ||
                nodes.size() > kMaxMapNodes) {
                throw std::runtime_error(
                    "Invalid map node array"
                );
            }

            for (const auto& node : nodes) {
                map.nodes.push_back(DecodeNode(node));
            }

            map.visited = ReadIntArray(
                value.at("visited"), kMaxMapNodes
            );

            map.reachable = ReadIntArray(
                value.at("reachable"), kMaxMapNodes
            );

            return map;
        }

        // -----------------------------------------------------------------------------
        // Event serialization
        // -----------------------------------------------------------------------------

        Json EncodeEvent(const CoopEventState& event) {
            return Json{
                {"id", event.id},
                {"title", event.title},
                {"body", event.body},
                {"options", event.options}
            };
        }

        CoopEventState DecodeEvent(const Json& value) {
            CoopEventState event;
            event.id = value.at("id").get<std::string>();
            event.title = value.at("title").get<std::string>();
            event.body = value.at("body").get<std::string>();
            event.options = ReadStringArray<std::string>(
                value.at("options"), kMaxEventOptions);
            return event;
        }

    }  // namespace

    // -----------------------------------------------------------------------------
    // Public codec
    // -----------------------------------------------------------------------------

    std::string CoopRunStateCodec::Encode(
        const CoopRunState& state
    ) {
        Json players = Json::array();

        for (const auto& player : state.players) {
            players.push_back(EncodePlayer(player));
        }

        Json value{
            {"active", state.active},
            {"phase", static_cast<int>(state.phase)},
            {"seed", state.seed},
            {"revision", state.revision},
            {"battle_epoch", state.battle_epoch},
            {"finished", state.finished},
            {"victory", state.victory},
            {"map", EncodeMap(state.map)},
            {"event", EncodeEvent(state.event)},
            {"players", players}
        };

        if (state.event_choice != -1) value["event_choice"] = state.event_choice;
        return value.dump();
    }

    bool CoopRunStateCodec::Decode(
        const std::string& text,
        CoopRunState* out,
        std::string* error
    ) {
        if (!out) {
            return Fail(error, "Null output state");
        }

        try {
            const Json value = Json::parse(text);

            if (!value.is_object()) {
                return Fail(error, "Expected JSON object");
            }

            CoopRunState state;

            state.active =
                value.at("active").get<bool>();

            const int phase =
                ReadInt(value.at("phase"));

            if (phase < static_cast<int>(
                CoopRunPhase::kIdle
                ) ||
                phase > static_cast<int>(
                    CoopRunPhase::kFinished
                    )) {
                return Fail(error, "Invalid run phase");
            }

            state.phase =
                static_cast<CoopRunPhase>(phase);

            state.seed =
                ReadUnsigned(value.at("seed"));

            state.revision =
                ReadUint32(value.at("revision"));

            state.battle_epoch =
                ReadUint32(value.at("battle_epoch"));

            if (value.contains("event_choice")) {
                state.event_choice = ReadInt(value.at("event_choice"));
                if (state.event_choice != 0 && state.event_choice != 1)
                    return Fail(error, "Invalid event choice");
            }
            state.finished =
                value.at("finished").get<bool>();

            state.victory =
                value.at("victory").get<bool>();

            state.map =
                DecodeMap(value.at("map"));

            if (value.contains("event")) {
                state.event = DecodeEvent(value.at("event"));
            }

            const auto& players =
                value.at("players");

            if (!players.is_array() ||
                players.size() != 2) {
                return Fail(
                    error, "Expected exactly two players"
                );
            }

            for (size_t i = 0; i < 2; ++i) {
                state.players[i] =
                    DecodePlayer(players.at(i));
            }

            if (!Validate(state, error)) {
                return false;
            }

            // Only replace the output after full validation.
            *out = std::move(state);

            if (error) {
                error->clear();
            }

            return true;

        }
        catch (const std::exception& exception) {
            return Fail(error, exception.what());
        }
    }

    // -----------------------------------------------------------------------------
    // Snapshot validation
    // -----------------------------------------------------------------------------

    bool CoopRunStateCodec::Validate(
        const CoopRunState& state,
        std::string* error
    ) {
        const int phase =
            static_cast<int>(state.phase);

        if (phase < static_cast<int>(
            CoopRunPhase::kIdle
            ) ||
            phase > static_cast<int>(
                CoopRunPhase::kFinished
                )) {
            return Fail(error, "Invalid run phase");
        }

        if (state.event_choice != -1 &&
            (state.event_choice < 0 ||
             state.event_choice >= static_cast<int>(state.event.options.size()))) {
            return Fail(error, "Invalid event choice");
        }

        // Inactive snapshots must represent a reset run.
        if (!state.active) {
            if (state.phase != CoopRunPhase::kIdle ||
                state.seed != 0 ||
                state.revision != 0 ||
                state.battle_epoch != 0 ||
                state.finished ||
                state.victory ||
                !state.map.nodes.empty() ||
                !state.map.visited.empty() ||
                !state.map.reachable.empty() ||
                !state.map.map_id.empty() ||
                state.map.start_node != -1 ||
                state.map.current_node != -1 ||
                state.map.rows != 0 ||
                state.map.floor != 0) {
                return Fail(
                    error, "Invalid inactive adventure"
                );
            }

            for (const auto& player : state.players) {
                if (player.player_id != -1 ||
                    !player.character.empty() ||
                    player.hp != 0 ||
                    player.max_hp != 0 ||
                    player.max_energy != 0 ||
                    player.gold != 0 ||
                    !player.deck.empty() ||
                    !player.relics.empty() ||
                    !player.reward_choices.empty() ||
                    player.reward_completed) {
                    return Fail(
                        error, "Invalid inactive player"
                    );
                }
            }

            if (error) {
                error->clear();
            }

            return true;
        }

        // Active adventure metadata.
        if (state.phase == CoopRunPhase::kIdle ||
            state.revision == 0 ||
            state.battle_epoch == 0 ||
            state.battle_epoch > state.revision) {
            return Fail(
                error, "Invalid active adventure metadata"
            );
        }

        if (state.finished !=
            (state.phase == CoopRunPhase::kFinished)) {
            return Fail(
                error, "Inconsistent finished state"
            );
        }

        if (state.victory && !state.finished) {
            return Fail(
                error, "Victory before adventure completion"
            );
        }

        // Player validation.
        for (size_t i = 0; i < 2; ++i) {
            const auto& player = state.players[i];

            if (player.player_id != static_cast<int>(i)) {
                return Fail(error, "Invalid player ID");
            }

            if (player.character.empty() ||
                player.character.size() > 128) {
                return Fail(error, "Invalid character ID");
            }

            if (player.max_hp <= 0 ||
                player.hp < 0 ||
                player.hp > player.max_hp ||
                player.max_energy <= 0 ||
                player.gold < 0) {
                return Fail(
                    error, "Invalid player attributes"
                );
            }

            if (!ValidIds(player.deck, kMaxDeckSize) ||
                !ValidIds(player.relics, kMaxRelics) ||
                !ValidIds(
                    player.reward_choices,
                    kMaxRewardChoices
                )) {
                return Fail(
                    error, "Invalid player inventory"
                );
            }

            if (state.phase != CoopRunPhase::kReward &&
                !player.reward_choices.empty()) {
                return Fail(
                    error, "Rewards outside reward phase"
                );
            }
        }

        if (state.players[0].character ==
            state.players[1].character) {
            return Fail(error, "Duplicate characters");
        }

        if (state.phase == CoopRunPhase::kReward &&
            state.players[0].reward_completed &&
            state.players[1].reward_completed) {
            return Fail(
                error, "Completed rewards must advance phase"
            );
        }

        // Shared map validation.
        const auto& map = state.map;

        if (map.map_id.empty() ||
            map.map_id.size() > 128 ||
            map.rows <= 0 ||
            map.rows > kMaxMapRows ||
            map.floor < 0 ||
            map.floor >= map.rows ||
            map.nodes.empty() ||
            map.nodes.size() > kMaxMapNodes) {
            return Fail(error, "Invalid map metadata");
        }

        std::unordered_map<int, const MapNode*> nodes;

        for (const auto& node : map.nodes) {
            const int type =
                static_cast<int>(node.type);

            if (node.id < 0 ||
                node.row < 0 ||
                node.row >= map.rows ||
                type < static_cast<int>(
                    NodeType::kBattle
                    ) ||
                type > static_cast<int>(
                    NodeType::kBoss
                    )) {
                return Fail(error, "Invalid map node");
            }

            if (!nodes.emplace(node.id, &node).second) {
                return Fail(error, "Duplicate map node ID");
            }

            if (node.encounter.size() > 128) {
                return Fail(
                    error, "Invalid node encounter or edges"
                );
            }
        }

        const auto start = nodes.find(map.start_node);
        const auto current = nodes.find(map.current_node);

        if (start == nodes.end() ||
            current == nodes.end()) {
            return Fail(
                error, "Missing start or current node"
            );
        }

        if (start->second->row != 0 ||
            current->second->row != map.floor) {
            return Fail(error, "Invalid map floor");
        }

        // Every edge must point to the next map row.
        for (const auto& node : map.nodes) {
            std::unordered_set<int> edges;

            for (int target : node.next) {
                const auto found = nodes.find(target);

                if (found == nodes.end() ||
                    found->second->row != node.row + 1 ||
                    !edges.insert(target).second) {
                    return Fail(error, "Invalid map edge");
                }
            }
        }

        // Validate the shared visited route.
        if (map.visited.size() > map.nodes.size()) {
            return Fail(error, "Invalid visited route size");
        }

        std::unordered_set<int> visited;

        int previous = map.start_node;

        for (int id : map.visited) {
            const auto found = nodes.find(id);

            if (found == nodes.end() ||
                !visited.insert(id).second) {
                return Fail(error, "Invalid visited node");
            }

            if (id == map.start_node &&
                visited.size() == 1) {
                continue;
            }

            const auto& next = nodes.at(previous)->next;

            if (std::find(next.begin(), next.end(), id)
                == next.end()) {
                return Fail(error, "Invalid visited route");
            }

            previous = id;
        }

        if (previous != map.current_node) {
            return Fail(
                error, "Visited route does not reach current node"
            );
        }

        for (const auto& node : map.nodes) {
            if (node.visited !=
                (visited.count(node.id) != 0)) {
                return Fail(
                    error, "Inconsistent visited node flag"
                );
            }
        }

        // Reachable nodes must match the current map edges.
        std::unordered_set<int> reachable;

        for (int id : map.reachable) {
            if (nodes.count(id) == 0 ||
                !reachable.insert(id).second) {
                return Fail(error, "Invalid reachable node");
            }
        }

        if (state.phase == CoopRunPhase::kMap) {
            const auto& expected =
                current->second->next;

            const std::unordered_set<int> expected_set(
                expected.begin(), expected.end()
            );

            if (reachable != expected_set) {
                return Fail(
                    error, "Incorrect reachable nodes"
                );
            }
        }
        else if (!reachable.empty()) {
            return Fail(
                error, "Movement outside map phase"
            );
        }

        // Validate phase against the current node type.
        const NodeType type = current->second->type;

        if (state.event_choice != -1 && type != NodeType::kEvent) {
            return Fail(error, "Event choice on non-event node");
        }

        switch (state.phase) {
        case CoopRunPhase::kBattle:
        case CoopRunPhase::kReward:
            if (!current->second->IsCombat()) {
                return Fail(
                    error, "Combat phase on non-combat node"
                );
            }
            break;

        case CoopRunPhase::kRest:
            if (type != NodeType::kRest) {
                return Fail(error, "Invalid rest phase");
            }
            break;

        case CoopRunPhase::kTreasure:
            if (type != NodeType::kTreasure) {
                return Fail(
                    error, "Invalid treasure phase"
                );
            }
            break;

        case CoopRunPhase::kEvent:
            if (type != NodeType::kEvent) {
                return Fail(error, "Invalid event phase");
            }
            break;

        case CoopRunPhase::kFinished:
            if (state.victory &&
                type != NodeType::kBoss) {
                return Fail(
                    error, "Victory outside boss node"
                );
            }
            break;

        default:
            break;
        }

        if (error) {
            error->clear();
        }

        return true;
    }

}  // namespace ccg