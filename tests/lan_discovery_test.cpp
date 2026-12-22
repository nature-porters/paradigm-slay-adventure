
#include "network/LanDiscovery.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <thread>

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
        }
    }

    bool WaitUntil(
        const std::function<bool()>& condition,
        int timeout_ms = 5000
    ) {
        const auto deadline =
            std::chrono::steady_clock::now() +
            std::chrono::milliseconds(timeout_ms);

        while (std::chrono::steady_clock::now() < deadline) {
            if (condition()) {
                return true;
            }

            std::this_thread::sleep_for(
                std::chrono::milliseconds(20)
            );
        }

        return condition();
    }

} // namespace

int main() {
    std::cout << "=== LAN Discovery Tests ===\n\n";

    LanDiscovery host;
    LanDiscovery client;

    std::string error;

    LanRoomInfo room;
    room.room_code = "123456";
    room.host_name = "TestHost";
    room.port = 53073;
    room.player_count = 1;
    room.max_players = 2;

    // 1. Initial state.
    Check(!host.IsHosting(), "Initial host state");
    Check(!client.IsSearching(), "Initial client state");
    Check(client.GetRooms().empty(), "Initial room list");

    // 2. Invalid room validation.
    LanRoomInfo invalid = room;
    invalid.port = 0;

    Check(
        !host.StartHosting(invalid, &error),
        "Reject invalid TCP port"
    );

    Check(!error.empty(), "Invalid room error message");

    // 3. Start hosting.
    const bool host_started = host.StartHosting(room, &error);

    Check(host_started, "Start LAN hosting");

    if (!host_started) {
        std::cerr << error << '\n';
        return 1;
    }

    Check(host.IsHosting(), "Host is listening");
    Check(error.empty(), "Host has no startup error");

    // 4. Start discovery.
    const bool client_started = client.StartSearch(&error);

    Check(client_started, "Start LAN search");

    if (!client_started) {
        std::cerr << error << '\n';
        return 1;
    }

    Check(client.IsSearching(), "Client is searching");

    // 5. Discover the advertised room.
    const bool discovered = WaitUntil([&]() {
        const auto rooms = client.GetRooms();

        return std::any_of(
            rooms.begin(),
            rooms.end(),
            [&](const LanRoomInfo& found) {
                return found.room_code == room.room_code &&
                    found.port == room.port;
            }
        );
        });

    Check(discovered, "Discover hosted room");

    auto rooms = client.GetRooms();

    const auto found = std::find_if(
        rooms.begin(),
        rooms.end(),
        [&](const LanRoomInfo& item) {
            return item.room_code == room.room_code &&
                item.port == room.port;
        }
    );

    const bool has_room = found != rooms.end();

    Check(
        has_room && found->room_code == "123456",
        "Correct room code"
    );

    Check(
        has_room && found->host_name == "TestHost",
        "Correct host name"
    );

    Check(
        has_room && found->port == 53073,
        "Correct TCP port"
    );

    Check(
        has_room && !found->ip.empty(),
        "Automatic host IP detection"
    );

    Check(
        has_room && found->player_count == 1,
        "Correct player count"
    );

    Check(
        has_room && found->max_players == 2,
        "Correct room capacity"
    );

    if (has_room) {
        std::cout << "Discovered endpoint: "
            << found->ip << ':'
            << found->port << '\n';
    }

    // 6. Refresh and deduplication.
    for (int i = 0; i < 3; ++i) {
        client.Refresh();

        std::this_thread::sleep_for(
            std::chrono::milliseconds(300)
        );
    }

    rooms = client.GetRooms();

    const auto matching_count = std::count_if(
        rooms.begin(),
        rooms.end(),
        [&](const LanRoomInfo& item) {
            return item.room_code == room.room_code &&
                item.port == room.port;
        }
    );

    Check(matching_count == 1, "Duplicate room prevention");

    // 7. Update advertised room information.
    room.host_name = "UpdatedHost";
    host.UpdateRoom(room);
    client.Refresh();

    Check(
        WaitUntil([&]() {
            for (const auto& item : client.GetRooms()) {
                if (item.room_code == room.room_code &&
                    item.port == room.port &&
                    item.host_name == "UpdatedHost") {
                    return true;
                }
            }
            return false;
            }),
        "Updated room information"
    );

    // 8. Full rooms should disappear.
    room.player_count = 2;
    host.UpdateRoom(room);

    Check(
        WaitUntil([&]() {
            for (const auto& item : client.GetRooms()) {
                if (item.room_code == room.room_code &&
                    item.port == room.port) {
                    return false;
                }
            }
            return true;
            }, 7000),
        "Full room expires from discovery list"
    );

    // 9. Room becomes available again.
    room.player_count = 1;
    host.UpdateRoom(room);
    client.Refresh();

    Check(
        WaitUntil([&]() {
            for (const auto& item : client.GetRooms()) {
                if (item.room_code == room.room_code &&
                    item.port == room.port) {
                    return true;
                }
            }
            return false;
            }),
        "Rediscover available room"
    );

    // 10. Host shutdown and expiration.
    host.Stop();

    Check(!host.IsHosting(), "Stop hosting");

    Check(
        WaitUntil([&]() {
            for (const auto& item : client.GetRooms()) {
                if (item.room_code == room.room_code &&
                    item.port == room.port) {
                    return false;
                }
            }
            return true;
            }, 7000),
        "Closed room expires from discovery list"
    );

    // 11. Stop client.
    client.Stop();

    Check(!client.IsSearching(), "Stop searching");
    Check(client.GetRooms().empty(), "Clear discovered rooms");

    // 12. Restart discovery.
    Check(
        host.StartHosting(room, &error),
        "Restart LAN hosting"
    );

    Check(
        client.StartSearch(&error),
        "Restart LAN searching"
    );

    Check(
        WaitUntil([&]() {
            for (const auto& item : client.GetRooms()) {
                if (item.room_code == room.room_code &&
                    item.port == room.port) {
                    return true;
                }
            }
            return false;
            }),
        "Discover room after restart"
    );

    client.Stop();
    host.Stop();

    std::cout << "\n=== Test Summary ===\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}
