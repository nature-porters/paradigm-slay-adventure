// =============================================================================
// File: Classes/adventure/CoopRunManager.cpp
// Owner: D
// Cooperative adventure progression for two players.
// =============================================================================

#include "adventure/CoopRunManager.h"

#include <algorithm>
#include <utility>

#include "cards/Character.h"

namespace ccg {

    CoopRunManager::CoopRunManager(
        const CharacterDatabase& characters
    )
        : characters_(characters)
    {
    }

    bool CoopRunManager::Fail(
        std::string* error,
        const std::string& message
    ) const
    {
        if (error != nullptr) {
            *error = message;
        }

        return false;
    }

    bool CoopRunManager::ValidPlayer(int player_id) const
    {
        return player_id >= 0 && player_id < 2;
    }

    // =============================================================================
    // Adventure lifecycle
    // =============================================================================

    void CoopRunManager::Reset()
    {
        for (auto& run : runs_) {
            run.reset();
        }

        for (auto& choices : reward_choices_) {
            choices.clear();
        }

        reward_completed_.fill(false);

        phase_ = CoopRunPhase::kIdle;
        seed_ = 0;
        revision_ = 0;
        victory_ = false;
    }

    bool CoopRunManager::StartNewRun(
        const CharacterId& host_character,
        const CharacterId& guest_character,
        uint64_t seed,
        std::string* error,
        bool random_map
    )
    {
        if (error != nullptr) {
            error->clear();
        }

        if (host_character == guest_character) {
            return Fail(error, "Players must select different characters.");
        }

        auto host = std::make_unique<RunManager>(characters_);
        auto guest = std::make_unique<RunManager>(characters_);

        if (!host->StartNewRun(host_character, seed, error, random_map)) {
            return false;
        }

        if (!guest->StartNewRun(guest_character, seed, error, random_map)) {
            return false;
        }

        const auto& host_map = host->map();
        const auto& guest_map = guest->map();

        if (host_map.start_node() != guest_map.start_node() ||
            host_map.rows() != guest_map.rows() ||
            host_map.nodes().size() != guest_map.nodes().size()) {
            return Fail(error, "Cooperative maps do not match.");
        }

        for (const auto& node : host_map.nodes()) {
            const auto* other = guest_map.Get(node.id);

            if (other == nullptr ||
                other->row != node.row ||
                other->type != node.type ||
                other->encounter != node.encounter ||
                other->next != node.next) {
                return Fail(error, "Cooperative map nodes do not match.");
            }
        }

        const auto* start = host_map.Get(host_map.start_node());

        if (start == nullptr || !start->IsCombat()) {
            return Fail(error, "Invalid starting battle node.");
        }

        Reset();

        runs_[0] = std::move(host);
        runs_[1] = std::move(guest);

        seed_ = seed;
        revision_ = 1;

        // Preserve the existing opening slime battle.
        phase_ = CoopRunPhase::kBattle;

        return true;
    }

    // =============================================================================
    // Read-only queries
    // =============================================================================

    bool CoopRunManager::active() const
    {
        return phase_ != CoopRunPhase::kIdle &&
            runs_[0] != nullptr &&
            runs_[1] != nullptr;
    }

    bool CoopRunManager::finished() const
    {
        return phase_ == CoopRunPhase::kFinished;
    }

    bool CoopRunManager::victory() const
    {
        return finished() && victory_;
    }

    const RunState* CoopRunManager::PlayerRun(
        int player_id
    ) const
    {
        if (!ValidPlayer(player_id) || !runs_[player_id]) {
            return nullptr;
        }

        return &runs_[player_id]->run();
    }

    const MapManager* CoopRunManager::map() const
    {
        if (!active()) {
            return nullptr;
        }

        return &runs_[0]->map();
    }

    int CoopRunManager::current_node() const
    {
        if (!active()) {
            return -1;
        }

        return runs_[0]->run().current_node;
    }

    int CoopRunManager::floor() const
    {
        if (!active()) {
            return 0;
        }

        return runs_[0]->run().floor;
    }

    const EventDef* CoopRunManager::CurrentEvent() const
    {
        if (!active()) {
            return nullptr;
        }
        return runs_[0]->CurrentEvent();
    }

    // =============================================================================
    // Shared map progression
    // =============================================================================

    std::vector<int> CoopRunManager::ReachableNodes() const
    {
        if (!active() || phase_ != CoopRunPhase::kMap) {
            return {};
        }

        return runs_[0]->ReachableNodes();
    }

    void CoopRunManager::CancelUnpublishedMove()
    {
        for (auto& run : runs_) {
            run->AbortNode();
        }
        phase_ = CoopRunPhase::kMap;
        --revision_;
    }

    bool CoopRunManager::EnterNode(
        int node_id,
        std::string* error
    )
    {
        if (error != nullptr) {
            error->clear();
        }

        if (!active() || phase_ != CoopRunPhase::kMap) {
            return Fail(error, "Cannot select a node now.");
        }

        const auto* node = runs_[0]->map().Get(node_id);

        if (node == nullptr) {
            return Fail(error, "Map node does not exist.");
        }

        if (runs_[0]->run().current_node !=
            runs_[1]->run().current_node) {
            return Fail(error, "Player routes are inconsistent.");
        }

        for (const auto& run : runs_) {
            if (!run->map().CanMove(
                run->run().current_node, node_id)) {
                return Fail(error, "Map node is not reachable.");
            }
        }

        CoopRunPhase next_phase;

        switch (node->type) {
        case NodeType::kBattle:
        case NodeType::kElite:
        case NodeType::kBoss:
            next_phase = CoopRunPhase::kBattle;
            break;

        case NodeType::kRest:
            next_phase = CoopRunPhase::kRest;
            break;

        case NodeType::kTreasure:
            next_phase = CoopRunPhase::kTreasure;
            break;

        case NodeType::kEvent:
            next_phase = CoopRunPhase::kEvent;
            break;

        default:
            return Fail(error, "Unsupported map node type.");
        }

        if (!runs_[0]->EnterNode(node_id, error)) {
            return false;
        }

        if (!runs_[1]->EnterNode(node_id, error)) {
            runs_[0]->AbortNode();
            return false;
        }

        phase_ = next_phase;
        ++revision_;

        return true;
    }

    // =============================================================================
    // Cooperative battle configuration
    // =============================================================================

    bool CoopRunManager::MakeBattleConfig(
        BattleConfig* config,
        std::string* error
    ) const
    {
        if (error != nullptr) {
            error->clear();
        }

        if (config == nullptr) {
            return Fail(error, "Battle config output is null.");
        }

        if (!active() || phase_ != CoopRunPhase::kBattle) {
            return Fail(error, "No cooperative battle is available.");
        }

        BattleConfig host_config = runs_[0]->MakeBattleConfig();
        BattleConfig guest_config = runs_[1]->MakeBattleConfig();

        if (host_config.players.size() != 1 ||
            guest_config.players.size() != 1) {
            return Fail(error, "Invalid player configuration.");
        }

        if (host_config.enemies.empty()) {
            return Fail(error, "No enemies found for this node.");
        }

        for (const auto& enemy : host_config.enemies) {
            if (enemy.def == nullptr) {
                return Fail(error, "Invalid enemy definition.");
            }
        }

        BattleConfig result;

        result.seed = seed_ + static_cast<uint64_t>(floor());

        // Each player keeps their own HP, deck and relics.
        PlayerSetup host = host_config.players.front();
        PlayerSetup guest = guest_config.players.front();

        host.player_id = 0;
        guest.player_id = 1;

        result.players.push_back(std::move(host));
        result.players.push_back(std::move(guest));

        // Both players fight the same enemies.
        result.enemies = std::move(host_config.enemies);

        *config = std::move(result);

        return true;
    }

    // =============================================================================
    // Battle result and HP persistence
    // =============================================================================

    bool CoopRunManager::ApplyBattleResult(
        const GameState& state,
        std::string* error
    )
    {
        if (error != nullptr) {
            error->clear();
        }

        if (!active() || phase_ != CoopRunPhase::kBattle) {
            return Fail(error, "No battle result is expected.");
        }

        if (state.result != BattleResult::kVictory &&
            state.result != BattleResult::kDefeat) {
            return Fail(error, "Battle has not finished.");
        }

        if (state.players.size() != 2) {
            return Fail(error, "Invalid cooperative player count.");
        }

        std::array<int, 2> remaining_hp{ 0, 0 };
        std::array<bool, 2> found{ false, false };

        for (const auto& player : state.players) {
            const int id = player.player_id;

            if (!ValidPlayer(id) || found[id]) {
                return Fail(error, "Invalid battle player ID.");
            }

            if (player.character != runs_[id]->run().character) {
                return Fail(error, "Battle character mismatch.");
            }

            remaining_hp[id] = std::clamp(
                player.hp,
                0,
                runs_[id]->run().max_hp
            );

            found[id] = true;
        }

        if (!found[0] || !found[1]) {
            return Fail(error, "Missing cooperative player.");
        }

        const bool won = state.result == BattleResult::kVictory;

        if (won && remaining_hp[0] == 0 &&
            remaining_hp[1] == 0) {
            return Fail(error, "Victory requires a surviving player.");
        }

        if (!won && (remaining_hp[0] > 0 ||
            remaining_hp[1] > 0)) {
            return Fail(error, "Defeat requires both players to fall.");
        }

        for (int id = 0; id < 2; ++id) {
            // A fallen teammate revives with 1 HP after victory.
            if (won && remaining_hp[id] == 0) {
                remaining_hp[id] = 1;
            }

            runs_[id]->ApplyBattleResult(
                state.result,
                remaining_hp[id]
            );
        }

        if (!won) {
            victory_ = false;
            phase_ = CoopRunPhase::kFinished;
        }
        else if (runs_[0]->finished() && runs_[1]->finished()) {
            victory_ = true;
            phase_ = CoopRunPhase::kFinished;
        }
        else {
            PrepareRewards();
        }

        ++revision_;

        return true;
    }

    // =============================================================================
    // Individual rewards
    // =============================================================================

    void CoopRunManager::PrepareRewards()
    {
        reward_completed_.fill(false);

        for (int id = 0; id < 2; ++id) {
            reward_choices_[id] =
                runs_[id]->RollCardChoices(3);
        }

        phase_ = CoopRunPhase::kReward;
    }

    const std::vector<CardDefId>&
        CoopRunManager::RewardChoices(int player_id) const
    {
        static const std::vector<CardDefId> empty;

        if (!ValidPlayer(player_id) ||
            phase_ != CoopRunPhase::kReward) {
            return empty;
        }

        return reward_choices_[player_id];
    }

    bool CoopRunManager::RewardCompleted(int player_id) const
    {
        return ValidPlayer(player_id) &&
            reward_completed_[player_id];
    }

    void CoopRunManager::FinishRewardIfReady()
    {
        if (!reward_completed_[0] ||
            !reward_completed_[1]) {
            return;
        }

        for (auto& choices : reward_choices_) {
            choices.clear();
        }

        phase_ = CoopRunPhase::kMap;
    }

    bool CoopRunManager::ChooseReward(
        int player_id,
        const CardDefId& card,
        std::string* error
    )
    {
        if (error != nullptr) {
            error->clear();
        }

        if (!active() || phase_ != CoopRunPhase::kReward) {
            return Fail(error, "No reward is available.");
        }

        if (!ValidPlayer(player_id)) {
            return Fail(error, "Invalid player ID.");
        }

        if (reward_completed_[player_id]) {
            return Fail(error, "Reward has already been selected.");
        }

        const auto& choices = reward_choices_[player_id];

        if (std::find(
            choices.begin(),
            choices.end(),
            card) == choices.end()) {
            return Fail(error, "Card is not an available reward.");
        }

        runs_[player_id]->ApplyCardReward(card);

        reward_completed_[player_id] = true;

        FinishRewardIfReady();

        ++revision_;

        return true;
    }

    bool CoopRunManager::SkipReward(
        int player_id,
        std::string* error
    )
    {
        if (error != nullptr) {
            error->clear();
        }

        if (!active() || phase_ != CoopRunPhase::kReward) {
            return Fail(error, "No reward is available.");
        }

        if (!ValidPlayer(player_id)) {
            return Fail(error, "Invalid player ID.");
        }

        if (reward_completed_[player_id]) {
            return Fail(error, "Reward has already been completed.");
        }

        reward_completed_[player_id] = true;

        FinishRewardIfReady();

        ++revision_;

        return true;
    }

    // =============================================================================
    // Non-combat nodes
    // =============================================================================

    bool CoopRunManager::ResolveRest(
        std::string* error
    )
    {
        if (error != nullptr) {
            error->clear();
        }

        if (!active() || phase_ != CoopRunPhase::kRest) {
            return Fail(error, "Current node is not a rest node.");
        }

        for (auto& run : runs_) {
            run->ResolveRest(0);
        }

        phase_ = CoopRunPhase::kMap;
        ++revision_;

        return true;
    }

    bool CoopRunManager::ResolveTreasure(
        std::string* error
    )
    {
        if (error != nullptr) {
            error->clear();
        }

        if (!active() || phase_ != CoopRunPhase::kTreasure) {
            return Fail(error, "Current node is not a treasure node.");
        }

        for (auto& run : runs_) {
            run->ResolveTreasure();
        }

        phase_ = CoopRunPhase::kMap;
        ++revision_;

        return true;
    }

    bool CoopRunManager::ResolveEvent(
        int choice,
        std::string* error
    )
    {
        if (error != nullptr) {
            error->clear();
        }

        if (!active() || phase_ != CoopRunPhase::kEvent) {
            return Fail(error, "Current node is not an event node.");
        }

        const EventDef* event = CurrentEvent();
        if (event == nullptr) {
            return Fail(error, "当前节点没有事件。");
        }

        if (choice < 0 ||
            choice >= static_cast<int>(event->options.size())) {
            return Fail(error, "Invalid event choice.");
        }

        for (auto& run : runs_) {
            run->ApplyCurrentEvent(choice);
        }

        phase_ = CoopRunPhase::kMap;
        ++revision_;

        return true;
    }

}  // namespace ccg