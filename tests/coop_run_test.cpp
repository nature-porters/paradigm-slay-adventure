// =============================================================================
// File: tests/coop_run_test.cpp
// Owner: D
// Tests for cooperative adventure progression.
// =============================================================================

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>

#include "adventure/CoopRunManager.h"
#include "cards/Character.h"

using namespace ccg;

namespace {

    int passed = 0;
    int failed = 0;

    void Check(bool condition, const std::string& name)
    {
        if (condition) {
            ++passed;
            std::cout << "[PASS] " << name << '\n';
        }
        else {
            ++failed;
            std::cout << "[FAIL] " << name << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    GameState MakeResult(
        const CoopRunManager& run,
        BattleResult result,
        int host_hp,
        int guest_hp)
    {
        GameState state;

        state.result = result;
        state.phase = Phase::kBattleEnd;

        for (int id = 0; id < 2; ++id) {
            PlayerSnapshot player;

            player.player_id = id;
            player.character = run.PlayerRun(id)->character;
            player.max_hp = run.PlayerRun(id)->max_hp;
            player.hp = id == 0 ? host_hp : guest_hp;
            player.alive = player.hp > 0;
            player.connected = true;

            state.players.push_back(player);
        }

        return state;
    }

    void SkipBoth(CoopRunManager& run)
    {
        std::string error;

        Check(
            run.SkipReward(0, &error),
            "Host skips reward"
        );

        Check(
            run.phase() == CoopRunPhase::kReward,
            "Wait for guest reward"
        );

        Check(
            run.SkipReward(1, &error),
            "Guest skips reward"
        );

        Check(
            run.phase() == CoopRunPhase::kMap,
            "Both completed rewards, return to map"
        );
    }

    void WinBattle(CoopRunManager& run)
    {
        std::string error;

        auto state = MakeResult(
            run,
            BattleResult::kVictory,
            run.PlayerRun(0)->hp,
            run.PlayerRun(1)->hp
        );

        Check(
            run.ApplyBattleResult(state, &error),
            "Apply cooperative victory"
        );
    }

    void CheckRoute(const CoopRunManager& run)
    {
        const auto* host = run.PlayerRun(0);
        const auto* guest = run.PlayerRun(1);

        Check(
            host->current_node == guest->current_node,
            "Both players share current node"
        );

        Check(
            host->floor == guest->floor,
            "Both players share floor"
        );

        Check(
            host->visited == guest->visited,
            "Both players share visited route"
        );
    }

}  // namespace

int main()
{
    std::string error;

    CharacterDatabase characters;

    Check(
        characters.LoadFromJson(
            "Resources/data/characters.json",
            &error
        ),
        "Load character database"
    );

    CoopRunManager run(characters);

    // -------------------------------------------------------------------------
    // 1. Initialization
    // -------------------------------------------------------------------------

    Check(!run.active(), "Initially inactive");

    Check(
        run.phase() == CoopRunPhase::kIdle,
        "Initially idle"
    );

    Check(
        !run.StartNewRun(
            "ironwall", "ironwall", 12345, &error
        ),
        "Reject duplicate characters"
    );

    Check(
        !run.StartNewRun(
            "ironwall", "invalid_character", 12345, &error
        ),
        "Reject unknown character"
    );

    Check(
        run.StartNewRun(
            "ironwall", "poisonblade", 12345, &error
        ),
        "Start cooperative adventure"
    );

    Check(run.active(), "Adventure is active");

    Check(
        run.phase() == CoopRunPhase::kBattle,
        "Start with opening battle"
    );

    Check(run.seed() == 12345, "Preserve seed");

    Check(run.current_node() == 0, "Start at node zero");

    Check(run.floor() == 0, "Initial floor is zero");

    Check(run.revision() == 1, "Initial revision");

    Check(
        run.PlayerRun(0)->character == "ironwall",
        "Host character"
    );

    Check(
        run.PlayerRun(1)->character == "poisonblade",
        "Guest character"
    );

    Check(
        run.PlayerRun(-1) == nullptr &&
        run.PlayerRun(2) == nullptr,
        "Reject invalid player IDs"
    );

    Check(
        run.map() != nullptr &&
        run.map()->rows() == 7,
        "Load chapter map"
    );

    CheckRoute(run);

    // -------------------------------------------------------------------------
    // 2. Opening battle configuration
    // -------------------------------------------------------------------------

    BattleConfig config;

    Check(
        run.MakeBattleConfig(&config, &error),
        "Build opening battle config"
    );

    Check(
        config.players.size() == 2,
        "Two cooperative players"
    );

    Check(
        config.players[0].player_id == 0 &&
        config.players[1].player_id == 1,
        "Distinct player IDs"
    );

    Check(
        !config.enemies.empty(),
        "Opening battle has enemies"
    );

    Check(
        config.players[0].hp ==
        run.PlayerRun(0)->hp &&
        config.players[1].hp ==
        run.PlayerRun(1)->hp,
        "Initial HP configuration"
    );

    Check(
        !run.EnterNode(1, &error),
        "Cannot select node during battle"
    );

    Check(
        !run.MakeBattleConfig(nullptr, &error),
        "Reject null battle config output"
    );

    // -------------------------------------------------------------------------
    // 3. Battle result validation and HP persistence
    // -------------------------------------------------------------------------

    GameState unfinished;

    Check(
        !run.ApplyBattleResult(unfinished, &error),
        "Reject unfinished battle"
    );

    const auto revision_before = run.revision();

    auto invalid = MakeResult(
        run, BattleResult::kVictory, 0, 0
    );

    Check(
        !run.ApplyBattleResult(invalid, &error),
        "Reject victory with no survivors"
    );

    Check(
        run.revision() == revision_before,
        "Invalid result does not change revision"
    );

    const int host_gold = run.PlayerRun(0)->gold;
    const int guest_gold = run.PlayerRun(1)->gold;

    auto victory = MakeResult(
        run, BattleResult::kVictory, 25, 0
    );

    Check(
        run.ApplyBattleResult(victory, &error),
        "Accept opening victory"
    );

    Check(
        run.PlayerRun(0)->hp == 25,
        "Host HP persists"
    );

    Check(
        run.PlayerRun(1)->hp == 1,
        "Fallen teammate revives with one HP"
    );

    Check(
        run.PlayerRun(0)->gold > host_gold &&
        run.PlayerRun(1)->gold > guest_gold,
        "Both players receive gold"
    );

    Check(
        run.phase() == CoopRunPhase::kReward,
        "Victory enters reward phase"
    );

    Check(
        !run.ApplyBattleResult(victory, &error),
        "Reject duplicate battle settlement"
    );

    // -------------------------------------------------------------------------
    // 4. Independent rewards
    // -------------------------------------------------------------------------

    Check(
        !run.RewardChoices(0).empty(),
        "Host reward choices"
    );

    Check(
        !run.RewardChoices(1).empty(),
        "Guest reward choices"
    );

    const auto host_deck_size =
        run.PlayerRun(0)->deck.size();

    const auto guest_deck_size =
        run.PlayerRun(1)->deck.size();

    const auto reward = run.RewardChoices(0).front();

    Check(
        !run.ChooseReward(
            0, "invalid_card_id", &error
        ),
        "Reject unavailable reward"
    );

    Check(
        run.ChooseReward(0, reward, &error),
        "Host selects card reward"
    );

    Check(
        run.PlayerRun(0)->deck.size() ==
        host_deck_size + 1,
        "Reward added to host deck"
    );

    Check(
        run.PlayerRun(1)->deck.size() ==
        guest_deck_size,
        "Guest deck remains unchanged"
    );

    Check(
        run.RewardCompleted(0),
        "Host reward completed"
    );

    Check(
        !run.RewardCompleted(1),
        "Guest reward still pending"
    );

    Check(
        !run.ChooseReward(0, reward, &error),
        "Reject duplicate reward"
    );

    Check(
        !run.EnterNode(2, &error),
        "Cannot advance before both rewards"
    );

    Check(
        run.SkipReward(1, &error),
        "Guest skips reward"
    );

    Check(
        run.phase() == CoopRunPhase::kMap,
        "Both rewards completed"
    );

    // -------------------------------------------------------------------------
    // 5. Shared route and next battle
    // -------------------------------------------------------------------------

    const auto reachable = run.ReachableNodes();

    Check(
        std::find(
            reachable.begin(), reachable.end(), 2
        ) != reachable.end(),
        "Node two is reachable"
    );

    Check(
        !run.EnterNode(11, &error),
        "Reject unreachable boss node"
    );

    Check(
        run.current_node() == 0,
        "Invalid movement preserves current node"
    );

    Check(
        run.EnterNode(2, &error),
        "Enter second battle node"
    );

    Check(run.floor() == 1, "Advance floor");

    CheckRoute(run);

    Check(
        run.MakeBattleConfig(&config, &error),
        "Build second battle config"
    );

    Check(
        config.players[0].hp == 25 &&
        config.players[1].hp == 1,
        "Carry HP into next battle"
    );

    Check(
        std::find(
            config.players[0].deck.begin(),
            config.players[0].deck.end(),
            reward
        ) != config.players[0].deck.end(),
        "Carry card reward into next battle"
    );

    WinBattle(run);
    SkipBoth(run);

    // -------------------------------------------------------------------------
    // 6. Continue through node four
    // -------------------------------------------------------------------------

    Check(
        run.EnterNode(4, &error),
        "Enter node four"
    );

    CheckRoute(run);

    WinBattle(run);
    SkipBoth(run);

    // -------------------------------------------------------------------------
    // 7. Rest node
    // -------------------------------------------------------------------------

    Check(
        run.EnterNode(6, &error),
        "Enter rest node"
    );

    Check(
        run.phase() == CoopRunPhase::kRest,
        "Rest phase"
    );

    const int host_hp_before = run.PlayerRun(0)->hp;
    const int guest_hp_before = run.PlayerRun(1)->hp;

    Check(
        run.ResolveRest(&error),
        "Resolve cooperative rest"
    );

    Check(
        run.PlayerRun(0)->hp > host_hp_before,
        "Host receives healing"
    );

    Check(
        run.PlayerRun(1)->hp > guest_hp_before,
        "Guest receives healing"
    );

    Check(
        run.phase() == CoopRunPhase::kMap,
        "Rest returns to map"
    );

    Check(
        !run.ResolveRest(&error),
        "Reject duplicate rest settlement"
    );

    // -------------------------------------------------------------------------
    // 8. Treasure node
    // -------------------------------------------------------------------------

    // Verify the elite node on the updated map.
    Check(
        run.EnterNode(8, &error),
        "Enter elite node eight"
    );

    Check(
        run.phase() == CoopRunPhase::kBattle,
        "Elite battle phase"
    );

    CheckRoute(run);

    Check(
        run.MakeBattleConfig(&config, &error),
        "Build elite battle config"
    );

    WinBattle(run);
    SkipBoth(run);

    Check(
        run.EnterNode(9, &error),
        "Enter rest after elite battle"
    );

    Check(
        run.ResolveRest(&error),
        "Resolve rest after elite battle"
    );

    Check(
        run.EnterNode(11, &error),
        "Reach boss through elite route"
    );

    WinBattle(run);

    Check(
        run.finished() && run.victory(),
        "Complete elite route"
    );

    // Start another adventure to verify the treasure route.
    Check(
        run.StartNewRun(
            "ironwall", "poisonblade", 12345, &error
        ),
        "Start treasure route"
    );

    WinBattle(run);
    SkipBoth(run);

    Check(
        run.EnterNode(2, &error),
        "Enter treasure route node two"
    );

    WinBattle(run);
    SkipBoth(run);

    Check(
        run.EnterNode(4, &error),
        "Enter treasure route node four"
    );

    WinBattle(run);
    SkipBoth(run);

    Check(
        run.EnterNode(5, &error),
        "Enter elite node five"
    );

    Check(
        run.phase() == CoopRunPhase::kBattle,
        "Treasure route elite battle phase"
    );

    WinBattle(run);
    SkipBoth(run);

    Check(
        run.EnterNode(7, &error),
        "Enter treasure node"
    );

    CheckRoute(run);

    Check(
        run.phase() == CoopRunPhase::kTreasure,
        "Treasure phase"
    );

    const auto host_relics =
        run.PlayerRun(0)->relics.size();

    const auto guest_relics =
        run.PlayerRun(1)->relics.size();

    Check(
        run.ResolveTreasure(&error),
        "Resolve cooperative treasure"
    );

    Check(
        run.PlayerRun(0)->relics.size() ==
        host_relics + 1,
        "Host receives relic"
    );

    Check(
        run.PlayerRun(1)->relics.size() ==
        guest_relics + 1,
        "Guest receives relic"
    );

    Check(
        run.phase() == CoopRunPhase::kMap,
        "Treasure returns to map"
    );

    Check(
        !run.ResolveTreasure(&error),
        "Reject duplicate treasure settlement"
    );

    // -------------------------------------------------------------------------
    // 9. Final rest and boss battle
    // -------------------------------------------------------------------------

    Check(
        run.EnterNode(9, &error),
        "Enter final rest node"
    );

    Check(
        run.ResolveRest(&error),
        "Resolve final rest"
    );

    Check(
        run.EnterNode(11, &error),
        "Enter boss node"
    );

    Check(run.floor() == 6, "Reach final floor");

    CheckRoute(run);

    Check(
        run.MakeBattleConfig(&config, &error),
        "Build boss battle config"
    );

    Check(
        config.players[0].relics ==
        run.PlayerRun(0)->relics &&
        config.players[1].relics ==
        run.PlayerRun(1)->relics,
        "Carry relics into boss battle"
    );

    WinBattle(run);

    Check(run.finished(), "Adventure finished");

    Check(run.victory(), "Boss victory");

    Check(
        run.phase() == CoopRunPhase::kFinished,
        "Final result phase"
    );

    Check(
        run.ReachableNodes().empty(),
        "No movement after victory"
    );

    Check(
        !run.EnterNode(0, &error),
        "Reject movement after completion"
    );

    // -------------------------------------------------------------------------
    // 10. Defeat and reset
    // -------------------------------------------------------------------------

    Check(
        run.StartNewRun(
            "ironwall", "poisonblade", 67890, &error
        ),
        "Restart cooperative adventure"
    );

    Check(
        !run.finished() && !run.victory(),
        "Clear previous victory"
    );

    Check(
        run.current_node() == 0 &&
        run.floor() == 0,
        "Reset map progression"
    );

    auto defeat = MakeResult(
        run, BattleResult::kDefeat, 0, 0
    );

    Check(
        run.ApplyBattleResult(defeat, &error),
        "Accept cooperative defeat"
    );

    Check(
        run.finished() && !run.victory(),
        "Final defeat result"
    );

    run.Reset();

    Check(!run.active(), "Reset clears adventure");

    Check(
        run.PlayerRun(0) == nullptr &&
        run.PlayerRun(1) == nullptr,
        "Reset clears both player runs"
    );

    Check(
        run.map() == nullptr,
        "Reset clears map"
    );

    Check(
        run.revision() == 0,
        "Reset clears revision"
    );

    std::cout << "\n============================\n";
    std::cout << "Cooperative adventure tests\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "============================\n";

    return failed == 0 ? 0 : 1;
}