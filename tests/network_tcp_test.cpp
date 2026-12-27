
#include "network/NetworkManager.h"

#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace ccg;

namespace
{

    int passed = 0;
    int failed = 0;

    void Check(bool condition, const std::string &name)
    {
        if (condition)
        {
            ++passed;
            std::cout << "[PASS] " << name << '\n';
        }
        else
        {
            ++failed;
            std::cout << "[FAIL] " << name << '\n';
        }
    }

    bool WaitUntil(const std::function<bool()> &condition,
                   NetworkManager &host,
                   NetworkManager &client,
                   int timeout_ms = 3000)
    {
        const auto deadline =
            std::chrono::steady_clock::now() +
            std::chrono::milliseconds(timeout_ms);

        while (std::chrono::steady_clock::now() < deadline)
        {
            host.Poll();
            client.Poll();

            if (condition())
            {
                return true;
            }

            std::this_thread::sleep_for(
                std::chrono::milliseconds(5));
        }

        return false;
    }

    class TestDelegate : public INetworkDelegate
    {
    public:
        std::string last_error;

        void OnRoomInfo(const RoomInfo &) override {}

        void OnGameState(const GameState &) override {}

        void OnGameOver(BattleResult) override {}

        void OnRejected(RejectReason,
                        const std::string &,
                        uint32_t) override {}

        void OnError(const std::string &message) override
        {
            last_error = message;
        }
    };

} // namespace

int main()
{
    TestDelegate host_delegate;
    TestDelegate client_delegate;

    NetworkManager host;
    NetworkManager client;

    std::vector<Message> host_received;
    std::vector<Message> client_received;

    host.SetDelegate(&host_delegate);
    client.SetDelegate(&client_delegate);

    host.SetMessageHandler([&](const Message &msg)
                           { host_received.push_back(msg); });

    client.SetMessageHandler([&](const Message &msg)
                             { client_received.push_back(msg); });

    std::string error;

    // 1. 创建主机，由系统分配端口。
    bool hosted = host.Host(0, &error);
    Check(hosted, "Host starts listening");

    if (!hosted)
    {
        std::cerr << error << '\n';
        return 1;
    }

    uint16_t port = host.local_port();

    Check(port != 0, "Assigned port is valid");
    Check(host.local_player() == 0, "Host player ID");

    std::cout << "Listening port: " << port << '\n';

    // 2. 客机连接主机。
    bool joined = client.Join("127.0.0.1", port, &error);
    Check(joined, "Client joins host");

    if (!joined)
    {
        std::cerr << error << '\n';
        return 1;
    }

    Check(client.local_player() == 1, "Client player ID");

    bool connected = WaitUntil([&]()
                               { return host.connected() && client.connected(); }, host, client);

    Check(connected, "Both sides connected");

    if (!connected)
    {
        return 1;
    }

    // 3. 客机向主机发送 PING。
    Message ping;
    ping.type = MessageType::kPing;
    ping.seq = 1;
    ping.payload = R"({"time":123})";

    client.Send(ping);

    bool received_ping = WaitUntil([&]()
                                   { return !host_received.empty(); }, host, client);

    Check(received_ping &&
              host_received.front().type == MessageType::kPing &&
              host_received.front().seq == 1,
          "Client to host message");

    // 4. 主机向客机发送 PONG。
    Message pong;
    pong.type = MessageType::kPong;
    pong.seq = 2;
    pong.payload = R"({"time":456})";

    host.Send(pong);

    bool received_pong = WaitUntil([&]()
                                   { return !client_received.empty(); }, host, client);

    Check(received_pong &&
              client_received.front().type == MessageType::kPong &&
              client_received.front().seq == 2,
          "Host to client message");

    // 5. 连续发送 20 条消息。
    host_received.clear();

    for (uint32_t i = 0; i < 20; ++i)
    {
        Message msg;
        msg.type = MessageType::kPing;
        msg.seq = i;
        msg.payload = "{}";
        client.Send(msg);
    }

    bool all_received = WaitUntil([&]()
                                  { return host_received.size() >= 20; }, host, client);

    Check(all_received && host_received.size() == 20,
          "Multiple messages received");

    bool ordered = host_received.size() == 20;

    if (ordered)
    {
        for (uint32_t i = 0; i < 20; ++i)
        {
            if (host_received[i].seq != i)
            {
                ordered = false;
                break;
            }
        }
    }

    Check(ordered, "Message order preserved");

    // 6. 发送大消息，验证跨多次收发的分帧。
    client_received.clear();

    Message large;
    large.type = MessageType::kPing;
    large.seq = 100;
    large.payload =
        "{\"data\":\"" + std::string(100000, 'A') + "\"}";

    host.Send(large);

    bool large_received = WaitUntil([&]()
                                    { return !client_received.empty(); }, host, client, 5000);

    Check(large_received &&
              client_received.front().payload == large.payload &&
              client_received.front().seq == 100,
          "Large message transmission");

    // 7. 客机主动断开，主机检测断线。
    client.Close();

    Check(!client.connected(), "Client closes connection");

    bool disconnected = WaitUntil([&]()
                                  { return !host.connected() &&
                                           !host_delegate.last_error.empty(); }, host, client);

    Check(disconnected, "Host detects disconnection");

    // 8. 主机释放资源。
    host.Close();

    Check(!host.connected(), "Host closes connection");

    std::cout << "\n========================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "========================\n";

    return failed == 0 ? 0 : 1;
}
