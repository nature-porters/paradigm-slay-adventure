
#pragma once

#include <cstdint>
#include <string>

#include "battle/GameState.h"
#include "common/Interfaces.h"
#include "network/Message.h"
#include "network/NetworkManager.h"

namespace ccg
{

  class RoomManager : public INetworkDelegate,
                      public IBattleDriver
  {
  public:
    RoomManager();
    ~RoomManager() override;

    RoomManager(const RoomManager &) = delete;
    RoomManager &operator=(const RoomManager &) = delete;

    // ---- 房间生命周期 ----

    bool CreateRoom(const std::string &nickname,
                    std::string *error);

    bool JoinRoom(const std::string &ip,
                  uint16_t port,
                  const std::string &nickname,
                  std::string *error);

    void CloseRoom();
    void Tick();

    void SetCharacter(const CharacterId &id);
    void SetReady(bool ready);
    void StartGame();

    const RoomInfo &room() const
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

    const std::string &LastError() const
    {
      return last_error_;
    }

    bool CanStartGame() const;

    // ---- IBattleDriver ----

    void SubmitPlayCard(int card_instance_id,
                        int target_enemy_id,
                        int target_player_id) override;

    void SubmitEndTurn() override;

    const GameState &state() const override
    {
      return state_;
    }

    bool CanAct() const override;

    // ---- INetworkDelegate ----

    void OnRoomInfo(const RoomInfo &info) override;

    void OnGameState(const GameState &state) override;

    void OnGameOver(BattleResult result) override;

    void OnRejected(RejectReason reason,
                    const std::string &message,
                    uint32_t seq) override;

    void OnError(const std::string &message) override;

  private:
    // 根据主机/客机身份分发消息。
    void HandleMessage(const Message &msg);

    // 主机处理客机请求。
    void HandleClientMessage(const Message &msg);

    // 客机处理主机消息。
    void HandleHostMessage(const Message &msg);

    // 广播完整房间信息。
    void BroadcastRoomInfo();

    // 向客机发送错误信息。
    void SendError(const std::string &message);

    // 主机侧统一校验角色选择。
    bool ApplyCharacter(int player_id,
                        const CharacterId &id);

    // 主机侧统一校验准备状态。
    bool ApplyReady(int player_id, bool ready);

    RoomPlayer *FindPlayer(int player_id);

    const RoomPlayer *FindPlayer(int player_id) const;

    void ResetRoom();

    NetworkManager network_;

    RoomInfo room_;
    GameState state_;

    bool is_host_ = false;
    bool was_connected_ = false;

    int local_player_ = 0;
    uint32_t last_seq_ = 0;

    std::string last_error_;
  };

} // namespace ccg
