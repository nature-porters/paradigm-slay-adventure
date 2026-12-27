
#include "network/NetworkManager.h"
#include "network/Protocol.h"

#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>
#include <string>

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
#include <poll.h>
#include <netinet/in.h>
#include <sys/socket.h>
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

    } // namespace

    // 隐藏具体的 Socket、线程及消息队列。
    class NetworkManager::Impl
    {
    public:
        Socket listener = kInvalidSocket;
        Socket peer = kInvalidSocket;
        // Only the calling thread owns this socket until StartClient.
        Socket dialing = kInvalidSocket;
        std::chrono::steady_clock::time_point deadline{};

        std::atomic<bool> running{false};
        std::atomic<bool> connected{false};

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

            CloseSocket(dialing);
            dialing = kInvalidSocket;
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
                            Run();
                        }
                        catch (...)
                        {
                            Disconnect("Network worker failed");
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
        return StartClient(error);
    }

    bool NetworkManager::BeginJoin(const std::string &ip, uint16_t port,
                                   std::string *error)
    {
        Close();
        if (error) error->clear();
        if (!impl_->initialized) return Fail(error, "网络初始化失败");
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        if (!port || inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1)
            return Fail(error, "请检查 IPv4 地址和端口");

        Socket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == kInvalidSocket) return Fail(error, "创建客户端 Socket 失败");
        if (!ConfigureSocket(s))
        {
            CloseSocket(s);
            return Fail(error, "配置客户端 Socket 失败");
        }
        if (connect(s, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0)
        {
#ifdef _WIN32
            const bool pending = WouldBlock();
#else
            const bool pending = errno == EINPROGRESS || errno == EINTR;
#endif
            if (!pending)
            {
                CloseSocket(s);
                return Fail(error, "无法连接，请检查房主 IP 和端口");
            }
        }
        impl_->dialing = s;
        impl_->deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        return true;
    }

    NetworkManager::JoinState NetworkManager::PollJoin(std::string *error)
    {
        const Socket s = impl_->dialing;
        auto reject = [&](const char *reason) {
            CloseSocket(s);
            impl_->dialing = kInvalidSocket;
            Fail(error, reason);
            return JoinState::Failed;
        };
        if (s == kInvalidSocket) return reject("连接已取消");
#ifdef _WIN32
        fd_set writes, exceptions;
        FD_ZERO(&writes);
        FD_ZERO(&exceptions);
        FD_SET(s, &writes);
        FD_SET(s, &exceptions);
        timeval zero{};
        const int ready = select(0, nullptr, &writes, &exceptions, &zero);
        int len = sizeof(int);
#else
        pollfd fd{s, POLLOUT, 0};
        int ready = poll(&fd, 1, 0);
        if (ready < 0 && errno == EINTR) ready = 0;
        socklen_t len = sizeof(int);
#endif
        if (ready < 0) return reject("检查连接失败，请重试");
        if (!ready)
        {
            if (std::chrono::steady_clock::now() >= impl_->deadline)
                return reject("连接超时，请检查房主 IP 和端口");
            return JoinState::Pending;
        }
        int status = 0;
        if (getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&status),
                       &len) != 0 || status != 0)
            return reject("连接失败，请检查房主 IP 和端口");
        impl_->dialing = kInvalidSocket;
        impl_->peer = s;
        return StartClient(error) ? JoinState::Ready : JoinState::Failed;
    }

    bool NetworkManager::StartClient(std::string *error)
    {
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
