
#include "network/LanDiscovery.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <utility>

#include "nlohmann_json/json.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#endif

namespace {

    using Json = nlohmann::json;
    using Clock = std::chrono::steady_clock;

    constexpr const char* kGameId = "paradigm-slay-adventure";
    constexpr int kProtocolVersion = 1;

    constexpr auto kSearchInterval = std::chrono::seconds(1);
    constexpr auto kRoomTimeout = std::chrono::seconds(4);

#ifdef _WIN32

    using Socket = SOCKET;
    constexpr Socket kInvalidSocket = INVALID_SOCKET;
    using AddressLength = int;

    void CloseSocket(Socket socket) {
        if (socket != kInvalidSocket) {
            closesocket(socket);
        }
    }

    bool SetNonBlocking(Socket socket) {
        u_long mode = 1;
        return ioctlsocket(socket, FIONBIO, &mode) == 0;
    }

    bool WouldBlock() {
        return WSAGetLastError() == WSAEWOULDBLOCK;
    }

#else

    using Socket = int;
    constexpr Socket kInvalidSocket = -1;
    using AddressLength = socklen_t;

    void CloseSocket(Socket socket) {
        if (socket != kInvalidSocket) {
            close(socket);
        }
    }

    bool SetNonBlocking(Socket socket) {
        const int flags = fcntl(socket, F_GETFL, 0);
        return flags >= 0 &&
            fcntl(socket, F_SETFL, flags | O_NONBLOCK) == 0;
    }

    bool WouldBlock() {
        return errno == EAGAIN || errno == EWOULDBLOCK;
    }

#endif

    bool ValidRoom(const LanRoomInfo& room) {
        return !room.room_code.empty() &&
            room.room_code.size() <= 32 &&
            !room.host_name.empty() &&
            room.host_name.size() <= 64 &&
            room.port != 0 &&
            room.max_players == 2 &&
            room.player_count >= 1 &&
            room.player_count <= room.max_players;
    }

    Json MakeSearchMessage() {
        return {
            {"game", kGameId},
            {"version", kProtocolVersion},
            {"type", "discover"}
        };
    }

    Json MakeRoomMessage(const LanRoomInfo& room) {
        return {
            {"game", kGameId},
            {"version", kProtocolVersion},
            {"type", "room"},
            {"room_code", room.room_code},
            {"host_name", room.host_name},
            {"port", room.port},
            {"player_count", room.player_count},
            {"max_players", room.max_players}
        };
    }

    bool ValidMessage(const Json& message) {
        return message.is_object() &&
            message.value("game", std::string()) == kGameId &&
            message.value("version", 0) == kProtocolVersion;
    }

    bool SendPacket(
        Socket socket,
        const std::string& data,
        const sockaddr_in& address
    ) {
        const auto sent = sendto(
            socket,
            data.data(),
            static_cast<int>(data.size()),
            0,
            reinterpret_cast<const sockaddr*>(&address),
            sizeof(address)
        );

        return sent >= 0 &&
            static_cast<size_t>(sent) == data.size();
    }

} // namespace

struct LanDiscovery::Impl {
    struct RoomEntry {
        LanRoomInfo room;
        Clock::time_point last_seen;
    };

    Socket socket = kInvalidSocket;

    std::atomic<bool> running{ false };
    std::atomic<bool> hosting{ false };
    std::atomic<bool> searching{ false };
    std::atomic<bool> refresh_requested{ false };

    std::thread worker;

    mutable std::mutex mutex;

    LanRoomInfo advertised_room;
    std::vector<RoomEntry> rooms;
    std::string last_error;

    bool initialized = false;

    Impl() {
#ifdef _WIN32
        WSADATA data{};
        initialized =
            WSAStartup(MAKEWORD(2, 2), &data) == 0;
#else
        initialized = true;
#endif
    }

    ~Impl() {
        Stop();

#ifdef _WIN32
        if (initialized) {
            WSACleanup();
        }
#endif
    }

    void SetError(const std::string& error) {
        std::lock_guard<std::mutex> lock(mutex);
        last_error = error;
    }

    bool OpenSocket(bool host) {
        if (!initialized) {
            SetError("Socket initialization failed.");
            return false;
        }

        socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

        if (socket == kInvalidSocket) {
            SetError("Failed to create UDP socket.");
            return false;
        }

        int enabled = 1;

        if (!host) {
            if (setsockopt(
                socket,
                SOL_SOCKET,
                SO_BROADCAST,
                reinterpret_cast<const char*>(&enabled),
                sizeof(enabled)
            ) != 0) {
                SetError("Failed to enable UDP broadcast.");
                CloseSocket(socket);
                socket = kInvalidSocket;
                return false;
            }
        }

#ifdef _WIN32
        if (host) {
            if (setsockopt(
                socket,
                SOL_SOCKET,
                SO_EXCLUSIVEADDRUSE,
                reinterpret_cast<const char*>(&enabled),
                sizeof(enabled)
            ) != 0) {
                SetError("Failed to configure discovery socket.");
                CloseSocket(socket);
                socket = kInvalidSocket;
                return false;
            }
        }
#endif

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_ANY);

        address.sin_port = htons(
            host ? LanDiscovery::kDiscoveryPort : 0
        );

        if (bind(
            socket,
            reinterpret_cast<const sockaddr*>(&address),
            sizeof(address)
        ) != 0) {
            SetError("Failed to bind UDP discovery port.");
            CloseSocket(socket);
            socket = kInvalidSocket;
            return false;
        }

        if (!SetNonBlocking(socket)) {
            SetError("Failed to configure UDP socket.");
            CloseSocket(socket);
            socket = kInvalidSocket;
            return false;
        }

        return true;
    }

    void BroadcastSearch() {
        const std::string data = MakeSearchMessage().dump();

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(LanDiscovery::kDiscoveryPort);
        address.sin_addr.s_addr = htonl(INADDR_BROADCAST);

        SendPacket(socket, data, address);

        // Also support two game instances on the same PC.
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        SendPacket(socket, data, address);
    }

    void HandleSearch(
        const Json& message,
        const sockaddr_in& sender
    ) {
        if (message.value("type", std::string()) != "discover") {
            return;
        }

        LanRoomInfo room;

        {
            std::lock_guard<std::mutex> lock(mutex);
            room = advertised_room;
        }

        if (!ValidRoom(room) ||
            room.player_count >= room.max_players) {
            return;
        }

        SendPacket(
            socket,
            MakeRoomMessage(room).dump(),
            sender
        );
    }

    void HandleRoom(
        const Json& message,
        const sockaddr_in& sender
    ) {
        if (message.value("type", std::string()) != "room") {
            return;
        }

        LanRoomInfo room;

        room.room_code =
            message.at("room_code").get<std::string>();

        room.host_name =
            message.at("host_name").get<std::string>();

        if (!message.at("port").is_number_integer() ||
            !message.at("player_count").is_number_integer() ||
            !message.at("max_players").is_number_integer()) {
            return;
        }

        const auto port = message.at("port").get<int64_t>();

        if (port <= 0 || port > 65535) {
            return;
        }

        room.port = static_cast<uint16_t>(port);

        const auto count =
            message.at("player_count").get<int64_t>();

        const auto capacity =
            message.at("max_players").get<int64_t>();

        if (count != 1 || capacity != 2) {
            return;
        }

        room.player_count = static_cast<int>(count);
        room.max_players = static_cast<int>(capacity);

        // Trust the UDP sender address rather than a supplied IP.
        char ip[INET_ADDRSTRLEN]{};

        if (!inet_ntop(
            AF_INET,
            &sender.sin_addr,
            ip,
            sizeof(ip)
        )) {
            return;
        }

        room.ip = ip;

        if (!ValidRoom(room)) {
            return;
        }

        std::lock_guard<std::mutex> lock(mutex);

        const auto now = Clock::now();

        auto existing = std::find_if(
            rooms.begin(),
            rooms.end(),
            [&](const RoomEntry& entry) {
                return entry.room.room_code == room.room_code &&
                    entry.room.port == room.port &&
                    (
                        entry.room.ip == room.ip ||
                        entry.room.ip == "127.0.0.1" ||
                        room.ip == "127.0.0.1"
                        );
            }
        );

        if (existing != rooms.end()) {
            // Prefer the actual LAN address over loopback.
            if (room.ip != "127.0.0.1" ||
                existing->room.ip == "127.0.0.1") {
                existing->room = room;
            }

            existing->last_seen = now;
        }
        else if (rooms.size() < 128) {
            rooms.push_back({ room, now });
        }
    }

    void ReceivePackets() {
        char buffer[2048];

        // Limit work per iteration so Stop remains responsive.
        for (int i = 0; i < 64 && running.load(); ++i) {
            sockaddr_in sender{};
            AddressLength sender_length = sizeof(sender);

            const auto received = recvfrom(
                socket,
                buffer,
                sizeof(buffer),
                0,
                reinterpret_cast<sockaddr*>(&sender),
                &sender_length
            );

            if (received < 0) {
                if (!WouldBlock()) {
                    SetError("UDP receive failed.");
                }
                break;
            }

            if (received == 0 ||
                static_cast<size_t>(received) >= sizeof(buffer)) {
                continue;
            }

            try {
                const auto message = Json::parse(
                    buffer,
                    buffer + received
                );

                if (!ValidMessage(message)) {
                    continue;
                }

                if (hosting.load()) {
                    HandleSearch(message, sender);
                }
                else if (searching.load()) {
                    HandleRoom(message, sender);
                }
            }
            catch (const Json::exception&) {
                // Ignore malformed or unrelated UDP packets.
            }
        }
    }

    void RemoveExpiredRooms() {
        std::lock_guard<std::mutex> lock(mutex);

        const auto now = Clock::now();

        rooms.erase(
            std::remove_if(
                rooms.begin(),
                rooms.end(),
                [&](const RoomEntry& entry) {
                    return now - entry.last_seen > kRoomTimeout;
                }
            ),
            rooms.end()
        );
    }

    void Run() {
        auto next_search = Clock::now();

        while (running.load()) {
            const auto now = Clock::now();

            if (searching.load()) {
                const bool refresh = refresh_requested.exchange(false);

                if (refresh || now >= next_search) {
                    BroadcastSearch();
                    next_search = now + kSearchInterval;
                }
            }

            ReceivePackets();

            if (searching.load()) {
                RemoveExpiredRooms();
            }

            std::this_thread::sleep_for(
                std::chrono::milliseconds(20)
            );
        }
    }

    bool StartWorker() {
        running.store(true);

        try {
            worker = std::thread([this]() {
                try {
                    Run();
                }
                catch (...) {
                    SetError("LAN discovery worker failed.");
                    running.store(false);
                    hosting.store(false);
                    searching.store(false);
                }
                });

            return true;
        }
        catch (...) {
            running.store(false);
            hosting.store(false);
            searching.store(false);

            CloseSocket(socket);
            socket = kInvalidSocket;

            SetError("Failed to start LAN discovery worker.");
            return false;
        }
    }

    void Stop() {
        running.store(false);

        if (worker.joinable()) {
            worker.join();
        }

        CloseSocket(socket);
        socket = kInvalidSocket;

        hosting.store(false);
        searching.store(false);
        refresh_requested.store(false);

        std::lock_guard<std::mutex> lock(mutex);

        rooms.clear();
        advertised_room = LanRoomInfo{};
        last_error.clear();
    }
};

LanDiscovery::LanDiscovery()
    : impl_(std::make_unique<Impl>()) {
}

LanDiscovery::~LanDiscovery() = default;

bool LanDiscovery::StartHosting(
    const LanRoomInfo& room,
    std::string* error
) {
    Stop();

    if (error) {
        error->clear();
    }

    if (!ValidRoom(room)) {
        impl_->SetError("Invalid LAN room information.");

        if (error) {
            *error = LastError();
        }

        return false;
    }

    if (!impl_->OpenSocket(true)) {
        if (error) {
            *error = LastError();
        }

        return false;
    }

    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->advertised_room = room;
    }

    impl_->hosting.store(true);

    if (!impl_->StartWorker()) {
        if (error) {
            *error = LastError();
        }

        return false;
    }

    return true;
}

void LanDiscovery::UpdateRoom(const LanRoomInfo& room) {
    if (!IsHosting() || !ValidRoom(room)) {
        return;
    }

    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->advertised_room = room;
}

bool LanDiscovery::StartSearch(std::string* error) {
    Stop();

    if (error) {
        error->clear();
    }

    if (!impl_->OpenSocket(false)) {
        if (error) {
            *error = LastError();
        }

        return false;
    }

    impl_->searching.store(true);
    impl_->refresh_requested.store(true);

    if (!impl_->StartWorker()) {
        if (error) {
            *error = LastError();
        }

        return false;
    }

    return true;
}

void LanDiscovery::Refresh() {
    if (IsSearching()) {
        impl_->refresh_requested.store(true);
    }
}

std::vector<LanRoomInfo> LanDiscovery::GetRooms() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);

    std::vector<LanRoomInfo> result;
    result.reserve(impl_->rooms.size());

    for (const auto& entry : impl_->rooms) {
        result.push_back(entry.room);
    }

    std::sort(
        result.begin(),
        result.end(),
        [](const LanRoomInfo& a, const LanRoomInfo& b) {
            if (a.host_name != b.host_name) {
                return a.host_name < b.host_name;
            }

            if (a.room_code != b.room_code) {
                return a.room_code < b.room_code;
            }

            if (a.ip != b.ip) {
                return a.ip < b.ip;
            }

            return a.port < b.port;
        }
    );

    return result;
}

void LanDiscovery::Stop() {
    impl_->Stop();
}

bool LanDiscovery::IsHosting() const {
    return impl_->hosting.load();
}

bool LanDiscovery::IsSearching() const {
    return impl_->searching.load();
}

std::string LanDiscovery::LastError() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->last_error;
}
