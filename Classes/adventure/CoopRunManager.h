// =============================================================================
// File: Classes/adventure/CoopRunManager.h
// Owner: D
// Cooperative adventure progression for two players.
// =============================================================================
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "adventure/RunManager.h"

namespace ccg {

    enum class CoopRunPhase {
        kIdle,
        kMap,
        kBattle,
        kReward,
        kRest,
        kTreasure,
        kEvent,
        kFinished
    };

    class CoopRunManager {
    public:
        explicit CoopRunManager(
            const CharacterDatabase& characters
        );

        CoopRunManager(const CoopRunManager&) = delete;
        CoopRunManager& operator=(const CoopRunManager&) = delete;

        // Start a new cooperative adventure.
        // random_map = true 时用 seed 生成随机地图（而非 chapter1.json）。
        bool StartNewRun(
            const CharacterId& host_character,
            const CharacterId& guest_character,
            uint64_t seed,
            std::string* error,
            bool random_map = false
        );

        // Clear all cooperative adventure data.
        void Reset();

        // ---- Adventure progression ----

        std::vector<int> ReachableNodes() const;

        bool EnterNode(
            int node_id,
            std::string* error
        );

        bool MakeBattleConfig(
            BattleConfig* config,
            std::string* error
        ) const;

        bool ApplyBattleResult(
            const GameState& state,
            std::string* error
        );

        // ---- Individual card rewards ----

        const std::vector<CardDefId>& RewardChoices(
            int player_id
        ) const;

        bool ChooseReward(
            int player_id,
            const CardDefId& card,
            std::string* error
        );

        bool SkipReward(
            int player_id,
            std::string* error
        );

        bool RewardCompleted(int player_id) const;

        // ---- Non-combat nodes ----

        bool ResolveRest(
            std::string* error
        );

        bool ResolveTreasure(
            std::string* error
        );

        // 结算当前事件节点的第 choice 个选项（对两名玩家同时生效）。
        // 事件由当前节点决定（种子 + 层数确定性随机），两名玩家共享同一事件。
        bool ResolveEvent(
            int choice,
            std::string* error
        );

        // ---- Read-only queries ----

        bool active() const;

        bool finished() const;

        bool victory() const;

        CoopRunPhase phase() const {
            return phase_;
        }

        uint64_t seed() const {
            return seed_;
        }

        uint32_t revision() const {
            return revision_;
        }

        const RunState* PlayerRun(
            int player_id
        ) const;

        const MapManager* map() const;

        int current_node() const;

        int floor() const;

        // 当前节点的事件定义（非事件节点返回 nullptr）。
        const EventDef* CurrentEvent() const;

    private:
        // Only the room may cancel a move before publishing its first snapshot.
        friend class RoomManager;
        void CancelUnpublishedMove();

        bool ValidPlayer(int player_id) const;

        bool Fail(
            std::string* error,
            const std::string& message
        ) const;

        void PrepareRewards();

        void FinishRewardIfReady();

        const CharacterDatabase& characters_;

        // Separate character progression with synchronized routes.
        std::array<std::unique_ptr<RunManager>, 2> runs_;

        std::array<std::vector<CardDefId>, 2> reward_choices_;

        std::array<bool, 2> reward_completed_{
            false, false
        };

        CoopRunPhase phase_ = CoopRunPhase::kIdle;

        uint64_t seed_ = 0;

        uint32_t revision_ = 0;

        bool victory_ = false;
    };

}  // namespace ccg