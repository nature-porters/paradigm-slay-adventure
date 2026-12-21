
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "common/Interfaces.h"
#include "network/Message.h"

namespace ccg
{

  class NetworkManager
  {
  public:
    NetworkManager();
    ~NetworkManager();

    NetworkManager(const NetworkManager &) = delete;
    NetworkManager &operator=(const NetworkManager &) = delete;

    // 主机监听端口，0 表示由系统分配端口
    bool Host(uint16_t port, std::string *error);

    // 客机连接主机
    bool Join(const std::string &ip, uint16_t port,
              std::string *error);

    // Relay connection states.
    enum class RelayState
    {
        kIdle,
        kConnecting,
        kWaitingForGuest,
        kPairing,
        kConnected,
        kFailed
    };

    // Create a room through the relay server.
    bool HostRelay(
        const std::string& server_ip,
        uint16_t server_port,
        std::string* error
    );

    // Join a relay room using its six-digit code.
    bool JoinRelay(
        const std::string& server_ip,
        uint16_t server_port,
        const std::string& room_code,
        std::string* error
    );

    // Query relay connection state.
    RelayState relay_state() const;

    // Get the room code assigned by the relay server.
    std::string relay_room_code() const;

    // 关闭连接并释放网络资源
    void Close();

    // 主线程处理收到的消息
    void Poll();

    // 线程安全地发送消息
    void Send(const Message &msg);

    // 设置原有网络代理
    void SetDelegate(INetworkDelegate *delegate);

    // 新增：通用消息回调，供 RoomManager 处理请求
    using MessageHandler = std::function<void(const Message &)>;
    void SetMessageHandler(MessageHandler handler);

    bool connected() const;

    int local_player() const
    {
      return local_player_;
    }

    uint16_t local_port() const;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;

    INetworkDelegate *delegate_ = nullptr;
    MessageHandler message_handler_;

    int local_player_ = 0;
  };

} // namespace ccg
