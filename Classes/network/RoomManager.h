#pragma once

#include <cstdint>
#include <string>
#include <memory>
#include <functional>
#include "battle/BattleLog.h"

#include "battle/GameState.h"
#include "battle/BattleManager.h"
#include "common/Interfaces.h"
#include "network/Message.h"
#include "network/NetworkManager.h"
#include "network/LanDiscovery.h"
#include "network/CoopRunState.h"

namespace ccg
{
    // 前向声明，减少头文件之间的依赖。
    class CharacterDatabase;
    class CardManager;
    class RelicManager;
    class ContentDatabase;
    class CoopRunManager;

    class RoomManager : public INetworkDelegate,
        public IBattleDriver,
        public IBattleObserver
    {
    public:
        RoomManager();
        ~RoomManager() override;

        RoomManager(const RoomManager&) = delete;
        RoomManager& operator=(const RoomManager&) = delete;

        // ---- 联机战斗依赖配置 ----

        void ConfigureBattle(
            const CharacterDatabase* characters,
            CardManager* cards
        );

        // ---- 房间生命周期 ----

        bool CreateRoom(
            const std::string& nickname,
            std::string* error
        );

        bool JoinRoom(
            const std::string& ip,
            uint16_t port,
            const std::string& nickname,
            std::string* error
        );


        bool BeginDirectJoin(const std::string& ip, uint16_t port,
                             const std::string& nickname, std::string* error);
        bool IsConnecting() const { return !pending_nickname_.empty(); }

        // ---- 局域网自动发现接口 ----

        bool CreateLanRoom(
            const std::string& nickname,
            std::string* error
        );

        bool StartLanSearch(
            std::string* error = nullptr
        );

        void RefreshLanSearch();

        void StopLanSearch();

        std::vector<LanRoomInfo> GetLanRooms() const;

        bool JoinLanRoom(
            const LanRoomInfo& room,
            const std::string& nickname,
            std::string* error
        );

        bool IsLanHosting() const
        {
            return lan_discovery_.IsHosting();
        }

        bool IsLanSearching() const
        {
            return lan_discovery_.IsSearching();
        }

        std::string GetLanError() const
        {
            return lan_discovery_.LastError();
        }

        void CloseRoom();
        void Tick();

        void SetCharacter(const CharacterId& id);
        void SetReady(bool ready);
        void SetRandomMap(bool random_map);
        void StartGame();

        const RoomInfo& room() const
        {
            return room_;
        }

        // ---- 房间查询 ----

        bool IsHost() const
        {
            return is_host_;
        }

        bool IsConnected() const
        {
            return network_.connected();
        }

        int LocalPlayer() const
        {
            return local_player_;
        }

        uint16_t LocalPort() const
        {
            return network_.local_port();
        }

        const std::string& LastError() const
        {
            return last_error_;
        }

        bool CanStartGame() const;

        // ---- 双人冒险状态查询 ----

// 房主与客机均通过此接口读取冒险快照。
        const CoopRunState& coop_state() const
        {
            return coop_state_;
        }

        // 当前是否存在双人冒险。
        bool HasCoopRun() const
        {
            return coop_state_.active;
        }

        // ---- 联机战后奖励 ----

// 本地玩家当前是否可以选择奖励。
        bool CanChooseReward() const;

        // Only the host selects a shared map destination.
        bool CanSelectNode() const;
        bool SubmitSelectNode(int node_id);

        // Bind each confirmation to the displayed snapshot. Pass -1 for
        // rest/treasure, 0 to trade with the miner, or 1 to leave.
        bool CanResolveNode() const;
        bool SubmitResolveNode(uint32_t expected_revision, int choice = -1);

        // 提交一张奖励卡牌。
        // 房主直接处理，客机发送请求。
        bool SubmitChooseReward(
            const CardDefId& card
        );

        // 提交跳过奖励请求。
        bool SubmitSkipReward();

        // 本地玩家是否已经完成奖励。
        bool LocalRewardCompleted() const;

        // 是否正在等待对方完成奖励。
        bool WaitingForRewardPartner() const;

        // ---- 联机战斗事件回调 ----

        using BattleEventHandler =
            std::function<void(const BattleEvent&)>;

        void SetBattleEventHandler(BattleEventHandler handler);

        void ClearBattleEventHandler();

        // ---- IBattleDriver ----

        void SubmitPlayCard(
            int card_instance_id,
            int target_enemy_id,
            int target_player_id
        ) override;

        void SubmitEndTurn() override;

        const GameState& state() const override
        {
            return state_;
        }

        bool CanAct() const override;

        // ---- INetworkDelegate ----

        void OnRoomInfo(
            const RoomInfo& info
        ) override;

        void OnGameState(
            const GameState& state
        ) override;

        void OnGameOver(
            BattleResult result
        ) override;

        void OnRejected(
            RejectReason reason,
            const std::string& message,
            uint32_t seq
        ) override;

        void OnError(
            const std::string& message
        ) override;

        // ---- IBattleObserver ----

        void OnEvent(
            const BattleEvent& event
        ) override;

        void OnStateChanged(
            const GameState& state
        ) override;

        void OnBattleEnd(
            BattleResult result
        ) override;

    private:
        // ---- 网络消息处理 ----

        void HandleMessage(const Message& msg);

        void HandleClientMessage(
            const Message& msg
        );

        void HandleHostMessage(
            const Message& msg
        );

        void BroadcastRoomInfo();

        void SendError(
            const std::string& message
        );

        // ---- 房间状态管理 ----

        bool ApplyCharacter(
            int player_id,
            const CharacterId& id
        );

        bool ApplyReady(
            int player_id,
            bool ready
        );

        RoomPlayer* FindPlayer(int player_id);

        const RoomPlayer* FindPlayer(
            int player_id
        ) const;

        void ResetRoom();

        // ---- 房主权威战斗 ----

        bool BuildBattleConfig(
            BattleConfig* config,
            std::string* error
        );

        bool StartCoopBattle(uint32_t epoch);
        void BroadcastState();

        // ---- 双人冒险状态同步 ----

// 从房主的冒险管理器构建完整快照。
        bool BuildCoopRunState(
            uint32_t battle_epoch,
            CoopRunState* out,
            std::string* error
        ) const;

        // 广播当前冒险快照。
        void BroadcastCoopRunState();

        // 将已结束的战斗结算到双人冒险中。
// 仅由房主调用，每场战斗只结算一次。
        bool SettleCoopBattle(
            const GameState& state,
            std::string* error
        );

        // 房主统一处理双方奖励操作。
        bool ApplyCoopReward(
            int player_id,
            bool skip,
            const CardDefId& card,
            uint32_t battle_epoch,
            std::string* error
        );

        // 客机接收并校验冒险快照。
        void ReceiveCoopRunState(
            const Message& msg
        );

        // 广播房主产生的真实战斗事件。
        void BroadcastBattleEvent(const BattleEvent& event);

        // 将战斗事件交给本地战斗界面。
        void DispatchBattleEvent(const BattleEvent& event);

        void BroadcastGameOver(
            BattleResult result
        );

        void RejectAction(
            int player_id,
            RejectReason reason,
            const std::string& message
        );

        void ApplyPlayCard(
            const PlayCardRequest& request
        );

        void ApplyEndTurn(
            int player_id,
            uint32_t expected_seq
        );

        // ---- 网络与房间数据 ----

        void SendJoinRequest(const std::string& nickname);
        std::string pending_nickname_;
        NetworkManager network_;

        // 局域网房间发现与搜索。
        LanDiscovery lan_discovery_;

        RoomInfo room_;
        GameState state_;

        // 双人冒险状态缓存。
// 房主负责生成，客机通过网络接收。
        CoopRunState coop_state_;

        // 客机已经提交奖励请求，等待房主确认。
        bool reward_request_pending_ = false;

        bool is_host_ = false;
        bool was_connected_ = false;

        int local_player_ = 0;
        uint32_t last_seq_ = 0;

        // 战斗事件回调及独立的事件序号。
        BattleEventHandler battle_event_handler_;
        uint32_t last_event_seq_ = 0;

        std::string last_error_;

        // 房主选择的随机地图开关（联机开局用）。
        bool random_map_ = false;

        // ---- 外部数据库（非拥有） ----

        const CharacterDatabase* characters_ = nullptr;
        CardManager* cards_ = nullptr;

        // ---- 联机冒险与战斗资源（由房主拥有） ----

// 双人冒险管理器
        std::unique_ptr<CoopRunManager> coop_run_;

        // 敌人与遭遇数据库
        std::unique_ptr<ContentDatabase> content_;

        // 联机遗物管理器
        std::unique_ptr<RelicManager> relics_;

        // 房主权威战斗管理器
        std::unique_ptr<BattleManager> battle_;
    };

} // namespace ccg