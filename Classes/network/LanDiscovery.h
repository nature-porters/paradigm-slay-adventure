
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct LanRoomInfo {
    std::string room_code;
    std::string host_name;
    std::string ip;
    uint16_t port = 0;
    int player_count = 1;
    int max_players = 2;
};

class LanDiscovery {
public:
    static constexpr uint16_t kDiscoveryPort = 39091;

    LanDiscovery();
    ~LanDiscovery();

    LanDiscovery(const LanDiscovery&) = delete;
    LanDiscovery& operator=(const LanDiscovery&) = delete;

    // Host: advertise a joinable LAN room.
    bool StartHosting(
        const LanRoomInfo& room,
        std::string* error = nullptr
    );

    // Update the advertised room information.
    void UpdateRoom(const LanRoomInfo& room);

    // Client: start discovering available LAN rooms.
    bool StartSearch(std::string* error = nullptr);

    // Send a new discovery request.
    void Refresh();

    // Return the currently discovered rooms.
    std::vector<LanRoomInfo> GetRooms() const;

    // Stop discovery and release network resources.
    void Stop();

    bool IsHosting() const;
    bool IsSearching() const;

    std::string LastError() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
