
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
    using State = NetworkManager::RelayState;

    constexpr uint16_t kRelayPort = 39090;
    constexpr const char* kRelayIp = "127.0.0.1";

    int passed = 0;
    int failed = 0;

    void Check(bool condition, const std::string& name)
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

    bool WaitUntil(
        const std::function<bool()>& condition,
        NetworkManager& host,
        NetworkManager& client,
        int timeout_ms = 5000)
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

        void OnRoomInfo(const RoomInfo&) override {}

        void OnGameState(const GameState&) override {}

        void OnGameOver(BattleResult) override {}

        void OnRejected(
            RejectReason,
            const std::string&,
            uint32_t) override {
        }

        void OnError(const std::string& message) override
        {
            last_error = message;
        }
    };

    bool ValidCode(const std::string& code)
    {
        return code.size() == 6 &&
            code.find_first_not_of("0123456789") ==
            std::string::npos;
    }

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

    host.SetMessageHandler([&](const Message& msg)
        {
            host_received.push_back(msg);
        });

    client.SetMessageHandler([&](const Message& msg)
        {
            client_received.push_back(msg);
        });

    std::string error;

    // 1. Create a relay room.
    bool hosted = host.HostRelay(
        kRelayIp, kRelayPort, &error);

    Check(hosted, "Host starts relay connection");

    if (!hosted)
    {
        std::cerr << error << '\n';
        return 1;
    }

    bool room_created = WaitUntil([&]()
        {
            return host.relay_state() == State::kWaitingForGuest ||
                host.relay_state() == State::kFailed;
        }, host, client, 12000);

    Check(room_created &&
        host.relay_state() == State::kWaitingForGuest,
        "Host receives room creation response");

    if (!room_created ||
        host.relay_state() != State::kWaitingForGuest)
    {
        std::cerr << host_delegate.last_error << '\n';
        return 1;
    }

    const std::string code = host.relay_room_code();

    Check(ValidCode(code), "Room code has six digits");

    Check(!host.connected(),
        "Host waits before guest joins");

    Check(host.local_player() == 0,
        "Host player ID");

    std::cout << "Room code: " << code << '\n';

    // 2. Reject an invalid room code.
    bool invalid_join = client.JoinRelay(
        kRelayIp, kRelayPort, "abc123", &error);

    Check(!invalid_join && !error.empty(),
        "Invalid room code rejected");

    // 3. Join the valid relay room.
    bool joined = client.JoinRelay(
        kRelayIp, kRelayPort, code, &error);

    Check(joined, "Client starts relay connection");

    if (!joined)
    {
        std::cerr << error << '\n';
        return 1;
    }

    bool connected = WaitUntil([&]()
        {
            return host.connected() && client.connected();
        }, host, client, 12000);

    Check(connected, "Both relay peers connected");

    if (!connected)
    {
        std::cerr << host_delegate.last_error << '\n';
        std::cerr << client_delegate.last_error << '\n';
        return 1;
    }

    Check(host.relay_state() == State::kConnected &&
        client.relay_state() == State::kConnected,
        "Both relay states are connected");

    Check(client.local_player() == 1,
        "Client player ID");

    Check(client.relay_room_code() == code,
        "Both peers use the same room code");

    // 4. Client sends a game message to the host.
    Message ping;
    ping.type = MessageType::kPing;
    ping.seq = 1;
    ping.payload = R"({"time":123})";

    client.Send(ping);

    bool received_ping = WaitUntil([&]()
        {
            return !host_received.empty();
        }, host, client);

    Check(received_ping &&
        host_received.front().type == ping.type &&
        host_received.front().seq == ping.seq &&
        host_received.front().payload == ping.payload,
        "Client to host relay message");

    // 5. Host sends a game message to the client.
    Message pong;
    pong.type = MessageType::kPong;
    pong.seq = 2;
    pong.payload = R"({"time":456})";

    host.Send(pong);

    bool received_pong = WaitUntil([&]()
        {
            return !client_received.empty();
        }, host, client);

    Check(received_pong &&
        client_received.front().type == pong.type &&
        client_received.front().seq == pong.seq &&
        client_received.front().payload == pong.payload,
        "Host to client relay message");

    // 6. Verify multiple messages and their order.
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
        {
            return host_received.size() >= 20;
        }, host, client);

    Check(all_received && host_received.size() == 20,
        "Multiple relay messages received");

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

    Check(ordered, "Relay message order preserved");

    // 7. Verify a large game frame.
    client_received.clear();

    Message large;
    large.type = MessageType::kPing;
    large.seq = 100;
    large.payload =
        "{\"data\":\"" +
        std::string(100000, 'A') +
        "\"}";

    host.Send(large);

    bool large_received = WaitUntil([&]()
        {
            return !client_received.empty();
        }, host, client, 10000);

    Check(large_received &&
        client_received.front().seq == large.seq &&
        client_received.front().payload == large.payload,
        "Large relay message transmission");

    // 8. Verify disconnection detection.
    client.Close();

    Check(!client.connected() &&
        client.relay_state() == State::kIdle,
        "Client closes relay connection");

    bool disconnected = WaitUntil([&]()
        {
            return !host.connected() &&
                host.relay_state() == State::kFailed &&
                !host_delegate.last_error.empty();
        }, host, client);

    Check(disconnected, "Host detects relay disconnection");

    host.Close();

    Check(!host.connected() &&
        host.relay_state() == State::kIdle &&
        host.relay_room_code().empty(),
        "Host clears relay resources");

    // 9. Create another room after disconnection.
    host_delegate.last_error.clear();
    client_delegate.last_error.clear();

    bool restarted = host.HostRelay(
        kRelayIp, kRelayPort, &error);

    Check(restarted, "Host restarts relay connection");

    bool second_room = restarted && WaitUntil([&]()
        {
            return host.relay_state() == State::kWaitingForGuest;
        }, host, client, 12000);

    Check(second_room &&
        ValidCode(host.relay_room_code()),
        "Host creates another relay room");

    if (!second_room)
    {
        return 1;
    }

    const std::string second_code = host.relay_room_code();

    // 10. Cancel while waiting for a guest.
    const auto cancel_start =
        std::chrono::steady_clock::now();

    host.Close();

    const auto cancel_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - cancel_start
        ).count();

    Check(host.relay_state() == State::kIdle &&
        host.relay_room_code().empty() &&
        cancel_ms < 2000,
        "Host cancels waiting without blocking");

    // Allow the server to release the cancelled room.
    std::this_thread::sleep_for(
        std::chrono::milliseconds(500));

    // 11. Reject a room that has already been closed.
    client_delegate.last_error.clear();

    bool missing_started = client.JoinRelay(
        kRelayIp, kRelayPort, second_code, &error);

    Check(missing_started,
        "Client requests a closed room");

    bool missing_rejected = missing_started && WaitUntil([&]()
        {
            return client.relay_state() == State::kFailed &&
                !client_delegate.last_error.empty();
        }, host, client, 12000);

    Check(missing_rejected &&
        client_delegate.last_error == "room_not_found",
        "Closed room rejected by relay server");

    client.Close();

    // 12. Verify a complete reconnection.
    host_delegate.last_error.clear();
    client_delegate.last_error.clear();

    bool reconnect_host = host.HostRelay(
        kRelayIp, kRelayPort, &error);

    bool reconnect_room = reconnect_host && WaitUntil([&]()
        {
            return host.relay_state() == State::kWaitingForGuest;
        }, host, client, 12000);

    Check(reconnect_room,
        "Host creates room for reconnection");

    bool reconnect_client = reconnect_room &&
        client.JoinRelay(
            kRelayIp,
            kRelayPort,
            host.relay_room_code(),
            &error);

    bool reconnected = reconnect_client && WaitUntil([&]()
        {
            return host.connected() && client.connected();
        }, host, client, 12000);

    Check(reconnected, "Relay peers reconnect successfully");

    host.Close();
    client.Close();

    std::cout << "\n========================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "========================\n";

    return failed == 0 ? 0 : 1;
}
