
#include "network/NetworkManager.h"
#include "network/Protocol.h"

#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>
#include <string>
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
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <unistd.h>
#endif

namespace ccg
{

    namespace
    {

#ifdef _WIN32

        using Socket = SOCKET;
        constexpr Socket kInvalidSocket = INVALID_SOCKET;

        void CloseSocket(Socket s)
        {
            if (s != kInvalidSocket)
            {
                closesocket(s);
            }
        }

        bool SetNonBlocking(Socket s)
        {
            u_long mode = 1;
            return ioctlsocket(s, FIONBIO, &mode) == 0;
        }

        bool WouldBlock()
        {
            return WSAGetLastError() == WSAEWOULDBLOCK;
        }

#else

        using Socket = int;
        constexpr Socket kInvalidSocket = -1;

        void CloseSocket(Socket s)
        {
            if (s != kInvalidSocket)
            {
                close(s);
            }
        }

        bool SetNonBlocking(Socket s)
        {
            int flags = fcntl(s, F_GETFL, 0);
            return flags >= 0 &&
                   fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
        }

        bool WouldBlock()
        {
            return errno == EAGAIN || errno == EWOULDBLOCK ||
                   errno == EINTR;
        }

#endif

        bool Fail(std::string *error, const std::string &message)
        {
            if (error != nullptr)
            {
                *error = message;
            }
            return false;
        }

        bool ConfigureSocket(Socket s)
        {
#ifdef __APPLE__
            int enabled = 1;
            if (setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE,
                           &enabled, sizeof(enabled)) != 0)
            {
                return false;
            }
#endif
            return SetNonBlocking(s);
        }

        // Validate a six-digit relay room code.
        bool ValidRelayCode(const std::string& code)
        {
            return code.size() == 6 &&
                code.find_first_not_of("0123456789") ==
                std::string::npos;
        }

        // Build a relay control message.
        std::string MakeRelayHandshake(
            bool host,
            const std::string& code)
        {
            nlohmann::json request;

            request["version"] = 1;
            request["action"] = host ? "create" : "join";

            if (!host)
            {
                request["code"] = code;
            }

            return request.dump() + "\n";
        }

        // Check whether a non-blocking connection is pending.
        bool ConnectPending()
        {
#ifdef _WIN32
            const int error = WSAGetLastError();

            return error == WSAEWOULDBLOCK ||
                error == WSAEINPROGRESS ||
                error == WSAEALREADY;
#else
            return errno == EINPROGRESS ||
                errno == EALREADY ||
                errno == EWOULDBLOCK;
#endif
        }

        // Connect to the relay server with timeout and cancellation.
        bool ConnectRelaySocket(
            Socket s,
            const std::string& ip,
            uint16_t port,
            const std::atomic<bool>& running)
        {
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);

            if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1)
            {
                return false;
            }

            if (!ConfigureSocket(s))
            {
                return false;
            }

            if (connect(s, reinterpret_cast<sockaddr*>(&addr),
                sizeof(addr)) == 0)
            {
                return true;
            }

            if (!ConnectPending())
            {
                return false;
            }

            const auto deadline =
                std::chrono::steady_clock::now() +
                std::chrono::seconds(5);

            while (running &&
                std::chrono::steady_clock::now() < deadline)
            {
                fd_set writable;
                fd_set failed;

                FD_ZERO(&writable);
                FD_ZERO(&failed);

                FD_SET(s, &writable);
                FD_SET(s, &failed);

                timeval timeout{};
                timeout.tv_sec = 0;
                timeout.tv_usec = 50000;

#ifdef _WIN32
                int result = select(
                    0, nullptr, &writable, &failed, &timeout);
#else
                int result = select(
                    s + 1, nullptr, &writable, &failed, &timeout);
#endif

                if (result < 0)
                {
                    return false;
                }

                if (result == 0)
                {
                    continue;
                }

                int socket_error = 0;

#ifdef _WIN32
                int length = sizeof(socket_error);
#else
                socklen_t length = sizeof(socket_error);
#endif

                if (getsockopt(
                    s, SOL_SOCKET, SO_ERROR,
                    reinterpret_cast<char*>(&socket_error),
                    &length) != 0)
                {
                    return false;
                }

                return socket_error == 0 &&
                    FD_ISSET(s, &writable);
            }

            return false;
        }

    } // namespace

    // 隐藏具体的 Socket、线程及消息队列。
    class NetworkManager::Impl
    {
    public:
        Socket listener = kInvalidSocket;
        Socket peer = kInvalidSocket;

        std::atomic<bool> running{false};
        std::atomic<bool> connected{false};
        // Relay connection state and configuration.
        std::atomic<NetworkManager::RelayState> relay_state{
            NetworkManager::RelayState::kIdle
        };

        std::string relay_code;
        std::string relay_server_ip;
        uint16_t relay_server_port = 0;
        bool relay_host = false;

        uint16_t port = 0;

        std::thread worker;
        std::mutex mutex;

        std::deque<Message> inbox;
        std::deque<std::string> outbox;
        std::deque<std::string> errors;

        std::string recv_buffer;
        std::string pending_send;

        bool initialized = true;

        Impl()
        {
#ifdef _WIN32
            WSADATA data;
            initialized = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#endif
        }

        ~Impl()
        {
            Stop();

#ifdef _WIN32
            if (initialized)
            {
                WSACleanup();
            }
#endif
        }

        void ReportError(const std::string &message)
        {
            std::lock_guard<std::mutex> lock(mutex);
            errors.push_back(message);
        }

        void Disconnect(const std::string& message)
        {
            connected = false;

            if (relay_server_port != 0)
            {
                relay_state =
                    NetworkManager::RelayState::kFailed;
            }

            if (running.exchange(false))
            {
                ReportError(message);
            }
        }

        void Stop()
        {
            running = false;

            if (worker.joinable())
            {
                worker.join();
            }

            connected = false;

            CloseSocket(peer);
            CloseSocket(listener);

            peer = kInvalidSocket;
            listener = kInvalidSocket;
            port = 0;

            std::lock_guard<std::mutex> lock(mutex);

            inbox.clear();
            outbox.clear();
            errors.clear();
            recv_buffer.clear();
            pending_send.clear();

            // Reset relay connection state.
            relay_code.clear();
            relay_server_ip.clear();
            relay_server_port = 0;
            relay_host = false;

            relay_state =
                NetworkManager::RelayState::kIdle;
        }

        void StartWorker()
        {
            running = true;

            try
            {
                worker = std::thread([this]()
                    {
                        try
                        {
                            // Relay mode: complete the handshake first.
                            if (relay_server_port != 0)
                            {
                                if (!RunRelayHandshake())
                                {
                                    CloseSocket(peer);
                                    peer = kInvalidSocket;
                                    return;
                                }
                            }

                            // Direct TCP and relay share the same loop.
                            Run();
                        }
                        catch (...)
                        {
                            Disconnect("Network worker failed");
                        }

                        if (relay_server_port != 0)
                        {
                            CloseSocket(peer);
                            peer = kInvalidSocket;
                        }
                    });
            }
            catch (...)
            {
                running = false;
                connected = false;
                throw;
            }
        }

        bool SendRelayHandshake(const std::string& data)
        {
            size_t offset = 0;

            const auto deadline =
                std::chrono::steady_clock::now() +
                std::chrono::seconds(10);

            int flags = 0;

#if !defined(_WIN32) && defined(MSG_NOSIGNAL)
            flags = MSG_NOSIGNAL;
#endif

            while (running &&
                std::chrono::steady_clock::now() < deadline)
            {
                if (offset == data.size())
                {
                    return true;
                }

                auto n = send(
                    peer,
                    data.data() + offset,
                    static_cast<int>(data.size() - offset),
                    flags
                );

                if (n > 0)
                {
                    offset += static_cast<size_t>(n);

                    if (offset == data.size())
                    {
                        return true;
                    }
                }
                else if (n == 0 || !WouldBlock())
                {
                    return false;
                }

                std::this_thread::sleep_for(
                    std::chrono::milliseconds(2)
                );
            }

            return false;
        }

        bool ReadRelayReply(
            nlohmann::json& reply,
            int timeout_seconds)
        {
            const auto deadline =
                std::chrono::steady_clock::now() +
                std::chrono::seconds(timeout_seconds);

            char buffer[4096];

            while (running &&
                std::chrono::steady_clock::now() < deadline)
            {
                const auto pos = recv_buffer.find('\n');

                if (pos != std::string::npos)
                {
                    if (pos >= 4096)
                    {
                        return false;
                    }

                    std::string line =
                        recv_buffer.substr(0, pos);

                    recv_buffer.erase(0, pos + 1);

                    try
                    {
                        reply = nlohmann::json::parse(line);
                        return reply.is_object();
                    }
                    catch (const nlohmann::json::exception&)
                    {
                        return false;
                    }
                }

                if (recv_buffer.size() >= 4096)
                {
                    return false;
                }

                auto n = recv(
                    peer,
                    buffer,
                    sizeof(buffer),
                    0
                );

                if (n > 0)
                {
                    recv_buffer.append(
                        buffer,
                        static_cast<size_t>(n)
                    );
                }
                else if (n == 0 || !WouldBlock())
                {
                    return false;
                }

                std::this_thread::sleep_for(
                    std::chrono::milliseconds(2)
                );
            }

            return false;
        }

        bool RunRelayHandshake()
        {
            using State = NetworkManager::RelayState;

            peer = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

            if (peer == kInvalidSocket)
            {
                Disconnect("Failed to create relay socket");
                return false;
            }

            if (!ConnectRelaySocket(
                peer,
                relay_server_ip,
                relay_server_port,
                running))
            {
                Disconnect("Failed to connect to relay server");
                return false;
            }

            if (!SendRelayHandshake(
                MakeRelayHandshake(relay_host, relay_code)))
            {
                Disconnect("Failed to send relay handshake");
                return false;
            }

            nlohmann::json reply;

            if (!ReadRelayReply(reply, 10))
            {
                Disconnect("Relay handshake timed out");
                return false;
            }

            try
            {
                const std::string status =
                    reply.value("status", std::string{});

                if (status == "error")
                {
                    Disconnect(
                        reply.value("reason",
                            std::string("Relay rejected request")));
                    return false;
                }

                const std::string code =
                    reply.value("code", std::string{});

                if (!ValidRelayCode(code))
                {
                    Disconnect("Invalid relay room code");
                    return false;
                }

                if (relay_host)
                {
                    if (status != "created")
                    {
                        Disconnect("Unexpected create response");
                        return false;
                    }

                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        relay_code = code;
                    }

                    relay_state = State::kWaitingForGuest;

                    if (!ReadRelayReply(reply, 305))
                    {
                        Disconnect("Waiting for guest timed out");
                        return false;
                    }

                    if (reply.value("status", std::string{}) != "paired" ||
                        reply.value("code", std::string{}) != code)
                    {
                        Disconnect(
                            reply.value("reason",
                                std::string("Relay pairing failed")));
                        return false;
                    }
                }
                else
                {
                    if (status != "joined" || code != relay_code)
                    {
                        Disconnect("Unexpected join response");
                        return false;
                    }
                }
            }
            catch (const nlohmann::json::exception&)
            {
                Disconnect("Invalid relay response");
                return false;
            }

            if (!running)
            {
                return false;
            }

            connected = true;
            relay_state = State::kConnected;

            return true;
        }

        void Run()
        {
            while (running)
            {
                // 主机等待客机连接。
                if (peer == kInvalidSocket &&
                    listener != kInvalidSocket)
                {
                    Socket client = accept(listener, nullptr, nullptr);

                    if (client != kInvalidSocket)
                    {
                        if (!ConfigureSocket(client))
                        {
                            CloseSocket(client);
                            Disconnect("无法配置客户端 Socket");
                            break;
                        }

                        peer = client;
                        connected = true;

                        // 当前版本只支持一名客机。
                        CloseSocket(listener);
                        listener = kInvalidSocket;
                    }
                    else if (!WouldBlock())
                    {
                        Disconnect("接受连接失败");
                        break;
                    }
                }

                if (peer != kInvalidSocket)
                {
                    Receive();
                    if (running)
                    {
                        FlushSend();
                    }
                }

                std::this_thread::sleep_for(
                    std::chrono::milliseconds(2));
            }
        }

        // Decode all complete game frames in the receive buffer.
        void DecodeBufferedMessages()
        {
            while (running)
            {
                Message msg;
                std::string error;

                if (Protocol::TryDecode(
                    &recv_buffer, &msg, &error))
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    inbox.push_back(std::move(msg));
                }
                else
                {
                    if (!error.empty())
                    {
                        Disconnect("协议错误：" + error);
                    }

                    break;
                }
            }
        }

        void Receive()
        {
            // The relay handshake may leave game frames
            // in the receive buffer.
            DecodeBufferedMessages();

            if (!running)
            {
                return;
            }

            char buffer[8192];

            auto n = recv(peer, buffer, sizeof(buffer), 0);

            if (n == 0)
            {
                Disconnect("对方已断开连接");
                return;
            }

            if (n < 0)
            {
                if (!WouldBlock())
                {
                    Disconnect("接收数据失败");
                }

                return;
            }

            recv_buffer.append(
                buffer,
                static_cast<size_t>(n)
            );

            DecodeBufferedMessages();
        }

        void FlushSend()
        {
            if (pending_send.empty())
            {
                std::lock_guard<std::mutex> lock(mutex);

                if (outbox.empty())
                {
                    return;
                }

                pending_send = std::move(outbox.front());
                outbox.pop_front();
            }

            // 限制单次发送大小，并处理部分发送。
            const int count = static_cast<int>(
                pending_send.size() > 8192
                    ? 8192
                    : pending_send.size());

            int flags = 0;

#if !defined(_WIN32) && defined(MSG_NOSIGNAL)
            flags = MSG_NOSIGNAL;
#endif

            auto n = send(peer, pending_send.data(), count, flags);

            if (n > 0)
            {
                pending_send.erase(0, static_cast<size_t>(n));
            }
            else if (n == 0 || !WouldBlock())
            {
                Disconnect("发送数据失败");
            }
        }
    };

    NetworkManager::NetworkManager()
        : impl_(std::make_unique<Impl>()) {}

    NetworkManager::~NetworkManager()
    {
        Close();
    }

    bool NetworkManager::Host(uint16_t port,
                              std::string *error)
    {
        Close();

        if (error != nullptr)
        {
            error->clear();
        }

        if (!impl_->initialized)
        {
            return Fail(error, "网络初始化失败");
        }

        Socket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

        if (s == kInvalidSocket)
        {
            return Fail(error, "创建监听 Socket 失败");
        }

#ifndef _WIN32
        int reuse = 1;
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char *>(&reuse),
                   sizeof(reuse));
#endif

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(port);

        if (bind(s, reinterpret_cast<sockaddr *>(&addr),
                 sizeof(addr)) != 0)
        {
            CloseSocket(s);
            return Fail(error, "绑定端口失败");
        }

        if (listen(s, 1) != 0)
        {
            CloseSocket(s);
            return Fail(error, "监听端口失败");
        }

        if (!SetNonBlocking(s))
        {
            CloseSocket(s);
            return Fail(error, "设置非阻塞模式失败");
        }

#ifdef _WIN32
        int addr_len = sizeof(addr);
#else
        socklen_t addr_len = sizeof(addr);
#endif

        if (getsockname(s, reinterpret_cast<sockaddr *>(&addr),
                        &addr_len) != 0)
        {
            CloseSocket(s);
            return Fail(error, "获取监听端口失败");
        }

        impl_->listener = s;
        impl_->port = ntohs(addr.sin_port);
        local_player_ = 0;

        try
        {
            impl_->StartWorker();
        }
        catch (...)
        {
            Close();
            return Fail(error, "创建网络线程失败");
        }

        return true;
    }

    bool NetworkManager::Join(const std::string &ip,
                              uint16_t port,
                              std::string *error)
    {
        Close();

        if (error != nullptr)
        {
            error->clear();
        }

        if (!impl_->initialized)
        {
            return Fail(error, "网络初始化失败");
        }

        Socket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

        if (s == kInvalidSocket)
        {
            return Fail(error, "创建客户端 Socket 失败");
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);

        if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1)
        {
            CloseSocket(s);
            return Fail(error, "IP 地址格式错误");
        }

        if (connect(s, reinterpret_cast<sockaddr *>(&addr),
                    sizeof(addr)) != 0)
        {
            CloseSocket(s);
            return Fail(error, "连接主机失败");
        }

        if (!ConfigureSocket(s))
        {
            CloseSocket(s);
            return Fail(error, "配置客户端 Socket 失败");
        }

        impl_->peer = s;
        impl_->connected = true;
        local_player_ = 1;

        try
        {
            impl_->StartWorker();
        }
        catch (...)
        {
            Close();
            return Fail(error, "创建网络线程失败");
        }

        return true;
    }

    bool NetworkManager::HostRelay(
        const std::string& server_ip,
        uint16_t server_port,
        std::string* error)
    {
        Close();

        if (error != nullptr)
        {
            error->clear();
        }

        if (!impl_->initialized)
        {
            return Fail(error, "网络初始化失败");
        }

        if (server_port == 0)
        {
            return Fail(error, "中继服务器端口无效");
        }

        sockaddr_in addr{};

        if (inet_pton(AF_INET, server_ip.c_str(),
            &addr.sin_addr) != 1)
        {
            return Fail(error, "中继服务器 IP 地址无效");
        }

        impl_->relay_server_ip = server_ip;
        impl_->relay_server_port = server_port;
        impl_->relay_host = true;

        local_player_ = 0;

        impl_->relay_state = RelayState::kConnecting;

        try
        {
            impl_->StartWorker();
        }
        catch (...)
        {
            Close();
            return Fail(error, "创建中继网络线程失败");
        }

        return true;
    }

    bool NetworkManager::JoinRelay(
        const std::string& server_ip,
        uint16_t server_port,
        const std::string& room_code,
        std::string* error)
    {
        Close();

        if (error != nullptr)
        {
            error->clear();
        }

        if (!impl_->initialized)
        {
            return Fail(error, "网络初始化失败");
        }

        if (!ValidRelayCode(room_code))
        {
            return Fail(error, "请输入六位数字房间号");
        }

        if (server_port == 0)
        {
            return Fail(error, "中继服务器端口无效");
        }

        sockaddr_in addr{};

        if (inet_pton(AF_INET, server_ip.c_str(),
            &addr.sin_addr) != 1)
        {
            return Fail(error, "中继服务器 IP 地址无效");
        }

        impl_->relay_server_ip = server_ip;
        impl_->relay_server_port = server_port;
        impl_->relay_host = false;

        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->relay_code = room_code;
        }

        local_player_ = 1;

        impl_->relay_state = RelayState::kConnecting;

        try
        {
            impl_->StartWorker();
        }
        catch (...)
        {
            Close();
            return Fail(error, "创建中继网络线程失败");
        }

        return true;
    }

    NetworkManager::RelayState
        NetworkManager::relay_state() const
    {
        return impl_->relay_state.load();
    }

    std::string NetworkManager::relay_room_code() const
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);

        return impl_->relay_code;
    }

    void NetworkManager::Close()
    {
        impl_->Stop();
    }

    void NetworkManager::Poll()
    {
        std::deque<Message> messages;
        std::deque<std::string> errors;

        {
            std::lock_guard<std::mutex> lock(impl_->mutex);

            messages.swap(impl_->inbox);
            errors.swap(impl_->errors);
        }

        // 回调在主线程执行，而不是网络线程。
        for (const auto &msg : messages)
        {
            if (message_handler_)
            {
                message_handler_(msg);
            }
        }

        for (const auto &error : errors)
        {
            if (delegate_ != nullptr)
            {
                delegate_->OnError(error);
            }
        }
    }

    void NetworkManager::Send(const Message &msg)
    {
        if (!connected())
        {
            return;
        }

        const std::string json = msg.ToJson();

        if (json.empty() || json.size() > Protocol::kMaxFrame)
        {
            impl_->ReportError("发送消息长度非法");
            return;
        }

        std::string frame = Protocol::Frame(json);

        if (frame.empty())
        {
            impl_->ReportError("消息分帧失败");
            return;
        }

        std::lock_guard<std::mutex> lock(impl_->mutex);

        if (impl_->connected)
        {
            impl_->outbox.push_back(std::move(frame));
        }
    }

    void NetworkManager::SetDelegate(
        INetworkDelegate *delegate)
    {
        delegate_ = delegate;
    }

    void NetworkManager::SetMessageHandler(
        MessageHandler handler)
    {
        message_handler_ = std::move(handler);
    }

    bool NetworkManager::connected() const
    {
        return impl_->connected.load();
    }

    uint16_t NetworkManager::local_port() const
    {
        return impl_->port;
    }

} // namespace ccg
