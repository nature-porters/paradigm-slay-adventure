// =============================================================================
// File: tests/coop_run_state_codec_test.cpp
// Owner: D
// Cooperative adventure snapshot codec tests.
// =============================================================================

#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>

#include <nlohmann_json/json.hpp>

#include "network/CoopRunStateCodec.h"
#include "adventure/CoopRunManager.h"
#include "cards/Character.h"

using namespace ccg;
using Json = nlohmann::json;

namespace {

    int passed = 0;
    int failed = 0;

    void Check(bool condition, const std::string& name) {
        if (condition) {
            ++passed;
            std::cout << "[PASS] " << name << '\n';
        }
        else {
            ++failed;
            std::cout << "[FAIL] " << name << '\n';
            std::exit(1);
        }
    }

    // Build a network snapshot from the actual adventure manager.
    CoopRunState MakeSnapshot(
        const CoopRunManager& run,
        uint32_t battle_epoch
    ) {
        CoopRunState state;

        if (!run.active()) {
            return state;
        }

        state.active = true;
        state.phase = run.phase();
        state.seed = run.seed();
        state.revision = run.revision();
        state.battle_epoch = battle_epoch;
        state.finished = run.finished();
        state.victory = run.victory();

        const auto* map = run.map();
        const auto* host = run.PlayerRun(0);

        state.map.map_id = host->map_id;
        state.map.start_node = map->start_node();
        state.map.current_node = run.current_node();
        state.map.rows = map->rows();
        state.map.floor = run.floor();
        state.map.nodes = map->nodes();
        state.map.visited = host->visited;
        state.map.reachable = run.ReachableNodes();

        for (int i = 0; i < 2; ++i) {
            const auto* source = run.PlayerRun(i);
            auto& target = state.players[i];

            target.player_id = i;
            target.character = source->character;
            target.hp = source->hp;
            target.max_hp = source->max_hp;
            target.max_energy = source->max_energy;
            target.gold = source->gold;
            target.deck = source->deck;
            target.relics = source->relics;

            target.reward_choices =
                run.RewardChoices(i);

            target.reward_completed =
                run.RewardCompleted(i);
        }

        return state;
    }

    void CheckRoundTrip(
        const CoopRunState& original,
        const std::string& name
    ) {
        std::string error;

        const bool valid =
            CoopRunStateCodec::Validate(
                original, &error
            );

        if (!valid) {
            std::cout << "Validation error: "
                << error << '\n';
        }

        Check(valid, name + ": validate");

        const auto encoded =
            CoopRunStateCodec::Encode(original);

        CoopRunState decoded;

        const bool success =
            CoopRunStateCodec::Decode(
                encoded, &decoded, &error
            );

        if (!success) {
            std::cout << "Decode error: "
                << error << '\n';
        }

        Check(success, name + ": decode");

        Check(
            CoopRunStateCodec::Encode(decoded) ==
            encoded,
            name + ": exact round trip"
        );

        Check(
            error.empty(),
            name + ": clear error"
        );
    }

    void CheckRejected(
        const std::string& text,
        const CoopRunState& original,
        const std::string& name
    ) {
        CoopRunState output = original;

        const auto before =
            CoopRunStateCodec::Encode(output);

        std::string error;

        Check(
            !CoopRunStateCodec::Decode(
                text, &output, &error
            ),
            name
        );

        Check(
            !error.empty(),
            name + ": report error"
        );

        Check(
            CoopRunStateCodec::Encode(output) ==
            before,
            name + ": preserve output"
        );
    }

    GameState MakeResult(
        const CoopRunManager& run,
        BattleResult result,
        int host_hp,
        int guest_hp
    ) {
        GameState state;

        state.phase = Phase::kBattleEnd;
        state.result = result;

        for (int i = 0; i < 2; ++i) {
            const auto* source = run.PlayerRun(i);

            PlayerSnapshot player;

            player.player_id = i;
            player.character = source->character;
            player.max_hp = source->max_hp;
            player.hp = i == 0 ? host_hp : guest_hp;
            player.alive = player.hp > 0;
            player.connected = true;

            state.players.push_back(player);
        }

        return state;
    }

}  // namespace

int main() {
    std::string error;

    // ---------------------------------------------------------
    // 1. Inactive snapshot
    // ---------------------------------------------------------

    CoopRunState idle;

    CheckRoundTrip(idle, "Inactive snapshot");

    Check(
        !CoopRunStateCodec::Decode(
            "{}", nullptr, &error
        ),
        "Reject null output"
    );

    // ---------------------------------------------------------
    // 2. Actual adventure snapshot
    // ---------------------------------------------------------

    CharacterDatabase characters;

    Check(
        characters.LoadFromJson(
            "Resources/data/characters.json",
            &error
        ),
        "Load character database"
    );

    CoopRunManager run(characters);

    Check(
        run.StartNewRun(
            "ironwall",
            "poisonblade",
            12345,
            &error
        ),
        "Start cooperative adventure"
    );

    auto opening = MakeSnapshot(run, 1);

    CheckRoundTrip(
        opening,
        "Opening battle snapshot"
    );

    Check(
        opening.players[0].player_id == 0 &&
        opening.players[1].player_id == 1,
        "Preserve player identities"
    );

    Check(
        opening.map.nodes.size() ==
        run.map()->nodes().size(),
        "Preserve complete map"
    );

    Check(
        opening.players[0].deck ==
        run.PlayerRun(0)->deck,
        "Preserve host deck"
    );

    Check(
        opening.players[1].relics ==
        run.PlayerRun(1)->relics,
        "Preserve guest relics"
    );

    // ---------------------------------------------------------
    // 3. Reward snapshots
    // ---------------------------------------------------------

    auto victory = MakeResult(
        run, BattleResult::kVictory, 25, 0
    );

    Check(
        run.ApplyBattleResult(victory, &error),
        "Settle opening battle"
    );

    auto reward = MakeSnapshot(run, 1);

    CheckRoundTrip(
        reward,
        "Reward snapshot"
    );

    Check(
        reward.players[1].hp == 1,
        "Preserve revived teammate HP"
    );

    Check(
        !reward.players[0].reward_choices.empty() &&
        !reward.players[1].reward_choices.empty(),
        "Preserve individual reward choices"
    );

    Check(
        run.SkipReward(0, &error),
        "Host completes reward"
    );

    auto waiting = MakeSnapshot(run, 1);

    CheckRoundTrip(
        waiting,
        "Waiting for guest reward"
    );

    Check(
        waiting.players[0].reward_completed &&
        !waiting.players[1].reward_completed,
        "Preserve independent reward completion"
    );

    Check(
        run.SkipReward(1, &error),
        "Guest completes reward"
    );

    // ---------------------------------------------------------
    // 4. Map snapshot
    // ---------------------------------------------------------

    auto map_state = MakeSnapshot(run, 1);

    CheckRoundTrip(
        map_state,
        "Map snapshot"
    );

    Check(
        map_state.phase == CoopRunPhase::kMap,
        "Preserve map phase"
    );

    Check(
        !map_state.map.reachable.empty(),
        "Preserve reachable nodes"
    );

    // ---------------------------------------------------------
    // 5. Invalid JSON and missing fields
    // ---------------------------------------------------------

    const auto valid_text =
        CoopRunStateCodec::Encode(map_state);

    const auto base = Json::parse(valid_text);

    CheckRejected(
        "not json",
        map_state,
        "Reject malformed JSON"
    );

    CheckRejected(
        "[]",
        map_state,
        "Reject non-object JSON"
    );

    CheckRejected(
        "{}",
        map_state,
        "Reject missing fields"
    );

    Json bad = base;

    bad["event_choice"] = 0;
    CheckRejected(bad.dump(), map_state, "Reject event choice on battle node");
    bad["event_choice"] = 2;
    CheckRejected(bad.dump(), map_state, "Reject invalid event choice");
    bad["event_choice"] = 0.5;
    CheckRejected(bad.dump(), map_state, "Reject fractional event choice");

    bad = base;
    bad.erase("revision");

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject missing revision"
    );

    // ---------------------------------------------------------
    // 6. Invalid adventure metadata
    // ---------------------------------------------------------

    bad = base;
    bad["phase"] = 999;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject invalid phase"
    );

    bad = base;
    bad["revision"] = -1;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject negative revision"
    );

    bad = base;
    bad["revision"] = 1.5;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject fractional revision"
    );

    bad = base;
    bad["revision"] = 4294967296ULL;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject revision overflow"
    );

    bad = base;
    bad["battle_epoch"] = 0;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject zero battle epoch"
    );

    bad = base;
    bad["battle_epoch"] =
        map_state.revision + 1;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject future battle epoch"
    );

    bad = base;
    bad["victory"] = true;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject premature victory"
    );

    bad = base;
    bad["finished"] = true;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject inconsistent finished state"
    );

    // ---------------------------------------------------------
    // 7. Invalid player data
    // ---------------------------------------------------------

    bad = base;
    bad["players"].erase(1);

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject missing player"
    );

    bad = base;
    bad["players"][1]["player_id"] = 0;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject duplicate player ID"
    );

    bad = base;
    bad["players"][1]["character"] =
        bad["players"][0]["character"];

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject duplicate characters"
    );

    bad = base;
    bad["players"][0]["hp"] = -1;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject negative HP"
    );

    bad = base;
    bad["players"][0]["hp"] =
        map_state.players[0].max_hp + 1;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject excessive HP"
    );

    bad = base;
    bad["players"][0]["gold"] = -1;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject negative gold"
    );

    bad = base;
    bad["players"][0]["max_energy"] = 0;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject zero maximum energy"
    );

    bad = base;
    bad["players"][0]["deck"] =
        Json::array({ 123 });

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject non-string card ID"
    );

    bad = base;
    bad["players"][0]["deck"] =
        Json::array({ "" });

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject empty card ID"
    );

    bad = base;
    bad["players"][0]["reward_choices"] =
        Json::array({ "invalid_reward" });

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject rewards outside reward phase"
    );

    // ---------------------------------------------------------
    // 8. Invalid map data
    // ---------------------------------------------------------

    bad = base;
    bad["map"]["current_node"] = -1;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject invalid current node"
    );

    bad = base;
    bad["map"]["floor"] = 999;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject invalid floor"
    );

    bad = base;
    bad["map"]["nodes"].push_back(
        base["map"]["nodes"][0]
    );

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject duplicate map node"
    );

    bad = base;
    bad["map"]["nodes"][0]["type"] = 999;

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject invalid node type"
    );

    bad = base;
    bad["map"]["nodes"][0]["next"] =
        Json::array({ 99999 });

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject nonexistent edge target"
    );

    bad = base;
    bad["map"]["nodes"][0]["next"] =
        Json::array({ map_state.map.start_node });

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject map back edge"
    );

    bad = base;
    bad["map"]["reachable"] = Json::array();

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject incorrect reachable nodes"
    );

    bad = base;
    bad["map"]["visited"] =
        Json::array({ 99999 });

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject invalid visited node"
    );

    bad = base;

    bad["map"]["nodes"][0]["visited"] =
        !base["map"]["nodes"][0]["visited"].get<bool>();

    CheckRejected(
        bad.dump(),
        map_state,
        "Reject inconsistent visited flag"
    );

    // ---------------------------------------------------------
    // 9. Second battle snapshot
    // ---------------------------------------------------------

    const int next_node =
        map_state.map.reachable.front();

    Check(
        run.EnterNode(next_node, &error),
        "Enter next battle"
    );

    auto second = MakeSnapshot(run, 2);

    CheckRoundTrip(
        second,
        "Second battle snapshot"
    );

    Check(
        second.battle_epoch == 2,
        "Preserve battle epoch"
    );

    Check(
        second.revision > opening.revision,
        "Preserve increasing revision"
    );

    Check(
        second.map.current_node == next_node,
        "Preserve new current node"
    );

    Check(
        second.players[0].hp == 25 &&
        second.players[1].hp == 1,
        "Preserve HP between battles"
    );

    // ---------------------------------------------------------
    // 10. Finished and reset snapshots
    // ---------------------------------------------------------

    auto defeat = MakeResult(
        run, BattleResult::kDefeat, 0, 0
    );

    Check(
        run.ApplyBattleResult(defeat, &error),
        "Settle cooperative defeat"
    );

    auto finished = MakeSnapshot(run, 2);

    CheckRoundTrip(
        finished,
        "Finished adventure snapshot"
    );

    Check(
        finished.finished && !finished.victory,
        "Preserve defeat result"
    );

    run.Reset();

    CheckRoundTrip(
        MakeSnapshot(run, 0),
        "Reset snapshot"
    );

    // ---------------------------------------------------------
    // 11. Full unsigned seed range
    // ---------------------------------------------------------

    auto large_seed = opening;

    large_seed.seed =
        std::numeric_limits<uint64_t>::max();

    CheckRoundTrip(
        large_seed,
        "Maximum uint64 seed"
    );

    std::cout << "\n============================\n";
    std::cout << "Cooperative run codec tests\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "============================\n";

    return failed == 0 ? 0 : 1;
}