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

namespace ccg
{
    // 前向声明，减少头文件之间的依赖。
    class CharacterDatabase;
    class CardManager;
    class RelicManager;
    class ContentDatabase;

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



        // ---- 中继服务器房间接口 ----

        bool CreateRelayRoom(
            const std::string& server_ip,
            uint16_t server_port,
            const std::string& nickname,
            std::string* error
        );

        bool JoinRelayRoom(
            const std::string& server_ip,
            uint16_t server_port,
            const std::string& room_code,
            const std::string& nickname,
            std::string* error
        );

        void CloseRoom();
        void Tick();

        void SetCharacter(const CharacterId& id);
        void SetReady(bool ready);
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

        // 当前房间是否使用中继服务器。
        bool IsRelayMode() const
        {
            return relay_mode_;
        }

        // 查询中继连接阶段，供大厅界面使用。
        NetworkManager::RelayState GetRelayState() const
        {
            return network_.relay_state();
        }

        bool CanStartGame() const;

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

        void BroadcastState();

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

        NetworkManager network_;

        // 局域网房间发现与搜索。
        LanDiscovery lan_discovery_;

        RoomInfo room_;
        GameState state_;

        bool is_host_ = false;
        bool was_connected_ = false;

        // ---- 中继房间状态 ----

        bool relay_mode_ = false;

        // 客机等待中继连接成功后发送加入请求。
        bool relay_join_pending_ = false;

        std::string relay_nickname_;

        int local_player_ = 0;
        uint32_t last_seq_ = 0;

        // 战斗事件回调及独立的事件序号。
        BattleEventHandler battle_event_handler_;
        uint32_t last_event_seq_ = 0;

        std::string last_error_;

        // ---- 外部数据库（非拥有） ----

        const CharacterDatabase* characters_ = nullptr;
        CardManager* cards_ = nullptr;

        // ---- 联机战斗资源（由房主拥有） ----

// 敌人与遭遇数据库
        std::unique_ptr<ContentDatabase> content_;

        // 联机遗物管理器
        std::unique_ptr<RelicManager> relics_;

        // 房主权威战斗管理器
        std::unique_ptr<BattleManager> battle_;
    };

} // namespace ccg