
#include "network/RoomManager.h"
#include "network/GameStateCodec.h"

#include <algorithm>
#include <random>
#include <utility>

#include "nlohmann_json/json.hpp"

namespace ccg
{

    using Json = nlohmann::json;

    namespace
    {

        // 构造网络消息。
        Message MakeMessage(MessageType type,
                            const Json &payload,
                            uint32_t seq = 0)
        {
            Message msg;
            msg.type = type;
            msg.seq = seq;
            msg.payload = payload.dump();
            return msg;
        }

        // 生成六位房间码。
        std::string GenerateRoomCode()
        {
            std::random_device rd;
            std::mt19937 rng(rd());
            std::uniform_int_distribution<int> dist(100000, 999999);
            return std::to_string(dist(rng));
        }

        // 检查角色是否合法。
        bool ValidCharacter(const CharacterId &id)
        {
            return id == "ironwall" || id == "poisonblade";
        }

        // 检查昵称是否合法。
        bool ValidNickname(const std::string &nickname)
        {
            return !nickname.empty() &&
                   nickname.size() <= 64 &&
                   nickname.find_first_not_of(" \t\r\n") !=
                       std::string::npos;
        }

        // 房间信息序列化。
        Json EncodeRoomInfo(const RoomInfo &room)
        {
            Json players = Json::array();

            for (const auto &player : room.players)
            {
                players.push_back({{"id", player.id},
                                   {"nickname", player.nickname},
                                   {"character", player.character},
                                   {"ready", player.ready},
                                   {"connected", player.connected}});
            }

            return {
                {"code", room.code},
                {"phase", static_cast<int>(room.phase)},
                {"players", players}};
        }

        // 房间信息反序列化。
        bool DecodeRoomInfo(const Json &data, RoomInfo *out)
        {
            try
            {
                RoomInfo result;

                result.code = data.at("code").get<std::string>();

                if (result.code.size() != 6 ||
                    result.code.find_first_not_of("0123456789") !=
                        std::string::npos)
                {
                    return false;
                }

                int phase = data.at("phase").get<int>();

                if (phase < static_cast<int>(RoomPhase::kLobby) ||
                    phase > static_cast<int>(RoomPhase::kClosed))
                {
                    return false;
                }

                result.phase = static_cast<RoomPhase>(phase);

                const auto &players = data.at("players");

                if (!players.is_array() ||
                    players.empty() ||
                    players.size() > kMaxPlayers)
                {
                    return false;
                }

                for (const auto &item : players)
                {
                    RoomPlayer player;

                    player.id = item.at("id").get<int>();
                    player.nickname =
                        item.at("nickname").get<std::string>();
                    player.character =
                        item.at("character").get<std::string>();
                    player.ready = item.at("ready").get<bool>();
                    player.connected =
                        item.at("connected").get<bool>();

                    if (player.id < 0 ||
                        player.id >= kMaxPlayers ||
                        !ValidNickname(player.nickname))
                    {
                        return false;
                    }

                    if (!player.character.empty() &&
                        !ValidCharacter(player.character))
                    {
                        return false;
                    }

                    if (player.ready &&
                        (player.character.empty() || !player.connected))
                    {
                        return false;
                    }

                    for (const auto &existing : result.players)
                    {
                        if (existing.id == player.id)
                        {
                            return false;
                        }

                        if (!player.character.empty() &&
                            existing.character == player.character)
                        {
                            return false;
                        }
                    }

                    result.players.push_back(std::move(player));
                }

                *out = std::move(result);
                return true;
            }
            catch (const Json::exception &)
            {
                return false;
            }
        }

    } // namespace

    // ============================================================
    // 构造与销毁
    // ============================================================

    RoomManager::RoomManager()
    {
        network_.SetDelegate(this);

        network_.SetMessageHandler(
            [this](const Message &msg)
            {
                HandleMessage(msg);
            });

        ResetRoom();
    }

    RoomManager::~RoomManager()
    {
        network_.SetDelegate(nullptr);
        network_.SetMessageHandler({});
        network_.Close();
    }

    void RoomManager::ResetRoom()
    {
        room_ = RoomInfo{};
        room_.phase = RoomPhase::kClosed;

        state_ = GameState{};

        is_host_ = false;
        was_connected_ = false;
        local_player_ = 0;
        last_seq_ = 0;

        last_error_.clear();
    }

    // ============================================================
    // 创建、加入与关闭房间
    // ============================================================

    bool RoomManager::CreateRoom(
        const std::string &nickname,
        std::string *error)
    {

        if (!ValidNickname(nickname))
        {
            last_error_ = "昵称不合法";

            if (error)
            {
                *error = last_error_;
            }

            return false;
        }

        CloseRoom();

        std::string network_error;

        // 使用系统自动分配的监听端口。
        if (!network_.Host(0, &network_error))
        {
            last_error_ = network_error;

            if (error)
            {
                *error = network_error;
            }

            return false;
        }

        is_host_ = true;
        local_player_ = 0;

        room_.code = GenerateRoomCode();
        room_.phase = RoomPhase::kLobby;

        RoomPlayer host;
        host.id = 0;
        host.nickname = nickname;
        host.connected = true;

        room_.players.push_back(std::move(host));

        if (error)
        {
            error->clear();
        }

        return true;
    }

    bool RoomManager::JoinRoom(
        const std::string &ip,
        uint16_t port,
        const std::string &nickname,
        std::string *error)
    {

        if (!ValidNickname(nickname) ||
            ip.empty() || port == 0)
        {

            last_error_ = "加入房间参数不合法";

            if (error)
            {
                *error = last_error_;
            }

            return false;
        }

        CloseRoom();

        std::string network_error;

        if (!network_.Join(ip, port, &network_error))
        {
            last_error_ = network_error;

            if (error)
            {
                *error = network_error;
            }

            return false;
        }

        is_host_ = false;
        local_player_ = 1;
        was_connected_ = true;

        room_.phase = RoomPhase::kLobby;

        network_.Send(MakeMessage(
            MessageType::kJoinRoom,
            {{"nickname", nickname}}));

        if (error)
        {
            error->clear();
        }

        return true;
    }

    void RoomManager::CloseRoom()
    {
        network_.Close();
        ResetRoom();
    }

    // ============================================================
    // 主线程更新
    // ============================================================

    void RoomManager::Tick()
    {
        network_.Poll();

        const bool connected = network_.connected();

        if (was_connected_ && !connected &&
            room_.phase != RoomPhase::kClosed)
        {

            OnError("网络连接已断开");
        }

        was_connected_ = connected;
    }

    // ============================================================
    // 玩家查询
    // ============================================================

    RoomPlayer *RoomManager::FindPlayer(int player_id)
    {
        for (auto &player : room_.players)
        {
            if (player.id == player_id)
            {
                return &player;
            }
        }

        return nullptr;
    }

    const RoomPlayer *RoomManager::FindPlayer(
        int player_id) const
    {

        for (const auto &player : room_.players)
        {
            if (player.id == player_id)
            {
                return &player;
            }
        }

        return nullptr;
    }

    // ============================================================
    // 角色选择
    // ============================================================

    bool RoomManager::ApplyCharacter(
        int player_id,
        const CharacterId &id)
    {

        if (room_.phase != RoomPhase::kLobby)
        {
            last_error_ = "当前阶段不能选择角色";
            return false;
        }

        if (!ValidCharacter(id))
        {
            last_error_ = "无效的角色";
            return false;
        }

        RoomPlayer *player = FindPlayer(player_id);

        if (!player || !player->connected)
        {
            last_error_ = "玩家不存在或未连接";
            return false;
        }

        for (const auto &other : room_.players)
        {
            if (other.id != player_id &&
                other.connected &&
                other.character == id)
            {

                last_error_ = "该角色已被队友选择";
                return false;
            }
        }

        if (player->character != id)
        {
            player->character = id;

            // 更换角色后需要重新准备。
            player->ready = false;
        }

        last_error_.clear();
        return true;
    }

    void RoomManager::SetCharacter(
        const CharacterId &id)
    {

        if (room_.phase != RoomPhase::kLobby)
        {
            last_error_ = "当前阶段不能选择角色";
            return;
        }

        if (is_host_)
        {
            if (ApplyCharacter(local_player_, id))
            {
                BroadcastRoomInfo();
            }

            return;
        }

        if (!network_.connected() ||
            !FindPlayer(local_player_))
        {

            last_error_ = "尚未成功加入房间";
            return;
        }

        network_.Send(MakeMessage(
            MessageType::kSelectCharacter,
            {{"character", id}}));
    }

    // ============================================================
    // 准备状态
    // ============================================================

    bool RoomManager::ApplyReady(
        int player_id,
        bool ready)
    {

        if (room_.phase != RoomPhase::kLobby)
        {
            last_error_ = "当前阶段不能修改准备状态";
            return false;
        }

        RoomPlayer *player = FindPlayer(player_id);

        if (!player || !player->connected)
        {
            last_error_ = "玩家不存在或未连接";
            return false;
        }

        if (ready && player->character.empty())
        {
            last_error_ = "请先选择角色";
            return false;
        }

        player->ready = ready;

        last_error_.clear();
        return true;
    }

    void RoomManager::SetReady(bool ready)
    {
        if (room_.phase != RoomPhase::kLobby)
        {
            last_error_ = "当前阶段不能修改准备状态";
            return;
        }

        if (is_host_)
        {
            if (ApplyReady(local_player_, ready))
            {
                BroadcastRoomInfo();
            }

            return;
        }

        if (!network_.connected() ||
            !FindPlayer(local_player_))
        {

            last_error_ = "尚未成功加入房间";
            return;
        }

        network_.Send(MakeMessage(
            MessageType::kReady,
            {{"ready", ready}}));
    }

    // ============================================================
    // 开战条件
    // ============================================================

    bool RoomManager::CanStartGame() const
    {
        if (!is_host_ ||
            !network_.connected() ||
            room_.phase != RoomPhase::kLobby ||
            room_.players.size() != kMaxPlayers)
        {

            return false;
        }

        const RoomPlayer *host = FindPlayer(0);
        const RoomPlayer *client = FindPlayer(1);

        if (!host || !client)
        {
            return false;
        }

        return host->connected &&
               client->connected &&
               host->ready &&
               client->ready &&
               ValidCharacter(host->character) &&
               ValidCharacter(client->character) &&
               host->character != client->character;
    }

    void RoomManager::StartGame()
    {
        if (!is_host_)
        {
            last_error_ = "只有房主可以开始游戏";
            return;
        }

        if (!CanStartGame())
        {
            last_error_ = "双方尚未满足开战条件";
            return;
        }

        // 第二阶段接入 BattleManager 和 CardManager。
        // 当前不伪造战斗状态，也不提前进入战斗阶段。
        last_error_ = "联机战斗模块尚未接入";
    }

    // ============================================================
    // 网络消息分发
    // ============================================================

    void RoomManager::HandleMessage(const Message &msg)
    {
        if (room_.phase == RoomPhase::kClosed)
        {
            return;
        }

        if (is_host_)
        {
            HandleClientMessage(msg);
        }
        else
        {
            HandleHostMessage(msg);
        }
    }

    void RoomManager::BroadcastRoomInfo()
    {
        if (!is_host_ || !network_.connected())
        {
            return;
        }

        network_.Send(MakeMessage(
            MessageType::kRoomInfo,
            EncodeRoomInfo(room_)));
    }

    void RoomManager::SendError(
        const std::string &message)
    {

        network_.Send(MakeMessage(
            MessageType::kError,
            {{"message", message}}));
    }

    // ============================================================
    // 主机处理客机请求
    // ============================================================

    void RoomManager::HandleClientMessage(
        const Message &msg)
    {

        try
        {
            const Json data = Json::parse(msg.payload);

            switch (msg.type)
            {

            case MessageType::kJoinRoom:
            {
                if (room_.phase != RoomPhase::kLobby)
                {
                    SendError("当前房间不能加入");
                    return;
                }

                if (FindPlayer(1) ||
                    room_.players.size() >= kMaxPlayers)
                {

                    SendError("房间已满");
                    return;
                }

                std::string nickname =
                    data.value("nickname", std::string("Player 2"));

                if (!ValidNickname(nickname))
                {
                    SendError("昵称不合法");
                    return;
                }

                RoomPlayer player;
                player.id = 1;
                player.nickname = nickname;
                player.connected = true;

                room_.players.push_back(std::move(player));

                BroadcastRoomInfo();
                break;
            }

            case MessageType::kSelectCharacter:
            {
                const std::string character =
                    data.at("character").get<std::string>();

                // 客机身份固定为 1，不相信客户端自报身份。
                if (ApplyCharacter(1, character))
                {
                    BroadcastRoomInfo();
                }
                else
                {
                    SendError(last_error_);
                }

                break;
            }

            case MessageType::kReady:
            {
                const bool ready =
                    data.at("ready").get<bool>();

                if (ApplyReady(1, ready))
                {
                    BroadcastRoomInfo();
                }
                else
                {
                    SendError(last_error_);
                }

                break;
            }

            case MessageType::kStartGame:
                SendError("只有房主可以开始游戏");
                break;

            case MessageType::kPlayCard:
            case MessageType::kEndTurn:
                SendError("联机战斗模块尚未接入");
                break;

            case MessageType::kPing:
                network_.Send(MakeMessage(
                    MessageType::kPong,
                    data,
                    msg.seq));
                break;

            case MessageType::kPong:
                break;

            default:
                SendError("客机发送了不允许的消息类型");
                break;
            }
        }
        catch (const Json::exception &)
        {
            SendError("消息参数格式错误");
        }
    }

    // ============================================================
    // 客机处理主机消息
    // ============================================================

    void RoomManager::HandleHostMessage(
        const Message &msg)
    {

        try
        {
            const Json data = Json::parse(msg.payload);

            switch (msg.type)
            {

            case MessageType::kRoomInfo:
            {
                RoomInfo info;

                if (!DecodeRoomInfo(data, &info))
                {
                    last_error_ = "房间信息格式错误";
                    return;
                }

                OnRoomInfo(info);
                break;
            }

            case MessageType::kError:
                OnError(data.at("message").get<std::string>());
                break;

            case MessageType::kPing:
                network_.Send(MakeMessage(
                    MessageType::kPong,
                    data,
                    msg.seq));
                break;

            case MessageType::kPong:
                break;

            case MessageType::kGameState:
            {
                GameState snapshot;
                std::string error;

                if (!GameStateCodec::Decode(
                        msg.payload, &snapshot, &error))
                {
                    last_error_ = error;
                    return;
                }

                // 拒绝比当前版本更旧的战斗快照。
                if (snapshot.seq < last_seq_)
                {
                    return;
                }

                OnGameState(snapshot);
                break;
            }

            case MessageType::kGameOver:
            {
                const auto &field = data.at("result");

                if (!field.is_number_integer() ||
                    (field != static_cast<int>(BattleResult::kVictory) &&
                     field != static_cast<int>(BattleResult::kDefeat)))
                {
                    last_error_ = "无效的战斗结果";
                    return;
                }

                OnGameOver(
                    static_cast<BattleResult>(field.get<int>()));
                break;
            }

            case MessageType::kActionRejected:
            {
                const auto &reason = data.at("reason");
                const auto &seq = data.at("seq");

                if (!reason.is_number_integer() ||
                    reason < static_cast<int>(RejectReason::kNone) ||
                    reason > static_cast<int>(RejectReason::kUnknownCard))
                {
                    last_error_ = "无效的操作拒绝原因";
                    return;
                }

                if (!seq.is_number_integer() ||
                    seq < 0 ||
                    seq > 4294967295ULL)
                {
                    last_error_ = "无效的状态版本号";
                    return;
                }

                OnRejected(
                    static_cast<RejectReason>(reason.get<int>()),
                    data.at("message").get<std::string>(),
                    seq.get<uint32_t>());

                break;
            }

            default:
                last_error_ = "收到不允许的主机消息类型";
                break;
            }
        }
        catch (const Json::exception &)
        {
            last_error_ = "主机消息参数格式错误";
        }
    }

    // ============================================================
    // INetworkDelegate
    // ============================================================

    void RoomManager::OnRoomInfo(
        const RoomInfo &info)
    {

        if (!is_host_)
        {
            room_ = info;
            last_error_.clear();
        }
    }

    void RoomManager::OnGameState(
        const GameState &state)
    {
        // 只有已经加入房间的客机才能接收战斗快照。
        if (is_host_ ||
            !network_.connected() ||
            !FindPlayer(local_player_) ||
            room_.phase == RoomPhase::kClosed ||
            state.seq < last_seq_)
        {
            return;
        }

        const bool finished =
            state.result != BattleResult::kNone ||
            state.phase == Phase::kBattleEnd;

        // 已经进入结算阶段，不能退回战斗阶段。
        if (room_.phase == RoomPhase::kResult &&
            !finished)
        {
            return;
        }

        state_ = state;
        last_seq_ = state.seq;

        if (finished)
        {
            room_.phase = RoomPhase::kResult;
        }
        else
        {
            room_.phase = RoomPhase::kInBattle;
        }

        last_error_.clear();
    }

    void RoomManager::OnGameOver(
        BattleResult result)
    {
        // 只有战斗阶段和结算阶段允许处理战斗结果。
        if (room_.phase != RoomPhase::kInBattle &&
            room_.phase != RoomPhase::kResult)
        {
            return;
        }

        if (result != BattleResult::kVictory &&
            result != BattleResult::kDefeat)
        {
            return;
        }

        state_.result = result;
        state_.phase = Phase::kBattleEnd;
        room_.phase = RoomPhase::kResult;
    }

    void RoomManager::OnRejected(
        RejectReason reason,
        const std::string &message,
        uint32_t seq)
    {

        (void)reason;
        (void)seq;

        last_error_ = message;
    }

    void RoomManager::OnError(
        const std::string &message)
    {

        last_error_ = message;

        // 普通业务错误不会关闭房间。
        if (network_.connected())
        {
            return;
        }

        // 主机尚在等待客机时，也不能误判为断线。
        if (is_host_ &&
            !was_connected_ &&
            !FindPlayer(1))
        {
            return;
        }

        for (auto &player : room_.players)
        {
            player.connected = false;
            player.ready = false;
        }

        room_.phase = RoomPhase::kClosed;
    }

    // ============================================================
    // IBattleDriver
    // 第一阶段保留接口，第二阶段接入真实战斗逻辑。
    // ============================================================

    void RoomManager::SubmitPlayCard(
        int card_instance_id,
        int target_enemy_id,
        int target_player_id)
    {
        if (is_host_)
        {
            last_error_ = "主机战斗模块尚未接入";
            return;
        }

        if (!CanAct())
        {
            last_error_ = "当前不能出牌";
            return;
        }

        network_.Send(MakeMessage(
            MessageType::kPlayCard,
            {{"player_id", local_player_},
             {"card_instance_id", card_instance_id},
             {"target_enemy_id", target_enemy_id},
             {"target_player_id", target_player_id},
             {"seq", state_.seq}},
            state_.seq));

        last_error_.clear();
    }

    void RoomManager::SubmitEndTurn()
    {
        if (is_host_)
        {
            last_error_ = "主机战斗模块尚未接入";
            return;
        }

        if (!CanAct())
        {
            last_error_ = "当前不能结束回合";
            return;
        }

        network_.Send(MakeMessage(
            MessageType::kEndTurn,
            {{"player_id", local_player_},
             {"seq", state_.seq}},
            state_.seq));

        last_error_.clear();
    }

    bool RoomManager::CanAct() const
    {
        if (is_host_ ||
            !network_.connected() ||
            room_.phase != RoomPhase::kInBattle ||
            state_.phase != Phase::kPlayerTurn ||
            state_.result != BattleResult::kNone ||
            state_.active_player != local_player_)
        {
            return false;
        }

        for (const auto &player : state_.players)
        {
            if (player.player_id == local_player_)
            {
                return player.alive && player.connected;
            }
        }

        return false;
    }

} // namespace ccg
