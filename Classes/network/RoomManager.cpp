
#include "network/RoomManager.h"
#include "network/GameStateCodec.h"
#include "network/BattleEventCodec.h"
#include <utility>
#include "adventure/ContentDatabase.h"
#include "adventure/RelicManager.h"
#include "cards/Character.h"
#include "cards/CardManager.h"

#include <chrono>
#include <memory>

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
        lan_discovery_.Stop();

        network_.SetDelegate(nullptr);
        network_.SetMessageHandler({});
        network_.Close();
    }

    void RoomManager::ConfigureBattle(
        const CharacterDatabase* characters,
        CardManager* cards)
    {
        characters_ = characters;
        cards_ = cards;
    }

    void RoomManager::ResetRoom()
    {
        ClearBattleEventHandler();
        last_event_seq_ = 0;

        // 停止局域网发现并释放 UDP 资源。
        lan_discovery_.Stop();

        // 按照依赖顺序释放联机战斗资源
        battle_.reset();
        relics_.reset();
        content_.reset();

        // 重置房间信息
        room_ = RoomInfo{};
        room_.phase = RoomPhase::kClosed;

        // 重置战斗快照
        state_ = GameState{};

        // 重置网络身份及状态
        is_host_ = false;
        was_connected_ = false;

        relay_mode_ = false;
        relay_join_pending_ = false;
        relay_nickname_.clear();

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


    // ============================================================
    // 局域网自动发现
    // ============================================================

    bool RoomManager::CreateLanRoom(
        const std::string& nickname,
        std::string* error)
    {
        // 复用现有 TCP 房间创建逻辑。
        if (!CreateRoom(nickname, error))
        {
            return false;
        }

        LanRoomInfo info;

        info.room_code = room_.code;
        info.host_name = nickname;
        info.port = network_.local_port();
        info.player_count = 1;
        info.max_players = kMaxPlayers;

        std::string discovery_error;

        if (!lan_discovery_.StartHosting(
            info, &discovery_error))
        {
            CloseRoom();

            last_error_ =
                "启动局域网房间失败: " + discovery_error;

            if (error)
            {
                *error = last_error_;
            }

            return false;
        }

        last_error_.clear();

        if (error)
        {
            error->clear();
        }

        return true;
    }

    bool RoomManager::StartLanSearch(
        std::string* error)
    {
        // 搜索前必须退出当前房间。
        if (room_.phase != RoomPhase::kClosed)
        {
            if (error)
            {
                *error = "请先退出当前房间";
            }

            return false;
        }

        return lan_discovery_.StartSearch(error);
    }

    void RoomManager::RefreshLanSearch()
    {
        lan_discovery_.Refresh();
    }

    void RoomManager::StopLanSearch()
    {
        if (lan_discovery_.IsSearching())
        {
            lan_discovery_.Stop();
        }
    }

    std::vector<LanRoomInfo>
        RoomManager::GetLanRooms() const
    {
        return lan_discovery_.GetRooms();
    }

    bool RoomManager::JoinLanRoom(
        const LanRoomInfo& room,
        const std::string& nickname,
        std::string* error)
    {
        if (room.ip.empty() ||
            room.port == 0 ||
            room.player_count < 1 ||
            room.max_players != kMaxPlayers ||
            room.player_count >= room.max_players)
        {
            last_error_ = "该局域网房间不可加入";

            if (error)
            {
                *error = last_error_;
            }

            return false;
        }

        // 保存目标信息，避免停止搜索后引用失效。
        const std::string ip = room.ip;
        const uint16_t port = room.port;

        StopLanSearch();

        // 自动使用发现的 IP 和 TCP 端口。
        return JoinRoom(ip, port, nickname, error);
    }



    // ============================================================
    // 中继服务器房间
    // ============================================================

    bool RoomManager::CreateRelayRoom(
        const std::string& server_ip,
        uint16_t server_port,
        const std::string& nickname,
        std::string* error)
    {
        if (!ValidNickname(nickname) ||
            server_ip.empty() || server_port == 0)
        {
            last_error_ = "创建中继房间参数不合法";

            if (error)
            {
                *error = last_error_;
            }

            return false;
        }

        CloseRoom();

        std::string network_error;

        if (!network_.HostRelay(
            server_ip,
            server_port,
            &network_error))
        {
            last_error_ = network_error;

            if (error)
            {
                *error = last_error_;
            }

            return false;
        }

        relay_mode_ = true;
        is_host_ = true;
        local_player_ = 0;

        // 房间号由服务器分配，不再本地随机生成。
        room_.code.clear();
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

    bool RoomManager::JoinRelayRoom(
        const std::string& server_ip,
        uint16_t server_port,
        const std::string& room_code,
        const std::string& nickname,
        std::string* error)
    {
        if (!ValidNickname(nickname) ||
            server_ip.empty() ||
            server_port == 0 ||
            room_code.size() != 6 ||
            room_code.find_first_not_of("0123456789") !=
            std::string::npos)
        {
            last_error_ = "加入中继房间参数不合法";

            if (error)
            {
                *error = last_error_;
            }

            return false;
        }

        CloseRoom();

        std::string network_error;

        if (!network_.JoinRelay(
            server_ip,
            server_port,
            room_code,
            &network_error))
        {
            last_error_ = network_error;

            if (error)
            {
                *error = last_error_;
            }

            return false;
        }

        relay_mode_ = true;
        is_host_ = false;
        local_player_ = 1;

        room_.code = room_code;
        room_.phase = RoomPhase::kLobby;

        // 等待中继连接建立后再发送 JOIN_ROOM。
        relay_join_pending_ = true;
        relay_nickname_ = nickname;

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
        // 获取中继服务器分配的房间号。
        if (relay_mode_ && is_host_ &&
            room_.phase != RoomPhase::kClosed)
        {
            const std::string code =
                network_.relay_room_code();

            if (!code.empty())
            {
                room_.code = code;
            }
        }

        // 客机完成中继握手后，发送一次加入请求。
        if (relay_mode_ &&
            relay_join_pending_ &&
            network_.connected() &&
            room_.phase == RoomPhase::kLobby)
        {
            network_.Send(MakeMessage(
                MessageType::kJoinRoom,
                { {"nickname", relay_nickname_} }));

            relay_join_pending_ = false;
            relay_nickname_.clear();
        }

        // 在主线程处理收到的网络消息。
        network_.Poll();

        const bool connected = network_.connected();

        // 中继连接失败，包括尚未完成配对时的失败。
        if (relay_mode_ &&
            network_.relay_state() ==
            NetworkManager::RelayState::kFailed &&
            room_.phase != RoomPhase::kClosed)
        {
            OnError(last_error_.empty()
                ? "中继服务器连接失败"
                : last_error_);
        }

        // 已经建立的连接发生断开。
        if (was_connected_ && !connected &&
            room_.phase != RoomPhase::kClosed)
        {
            OnError("网络连接已断开");
        }

        // TCP 连接建立后，停止对外发现。
        // 满员、开始战斗或关闭房间时也停止监听。
        if (lan_discovery_.IsHosting() &&
            (connected ||
                room_.phase != RoomPhase::kLobby ||
                room_.players.size() >= kMaxPlayers))
        {
            lan_discovery_.Stop();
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

    bool RoomManager::BuildBattleConfig(
        BattleConfig* config,
        std::string* error)
    {
        auto fail = [&](const std::string& message) {
            if (error) {
                *error = message;
            }
            return false;
            };

        // 1. 检查数据库是否已经初始化
        if (!config || !characters_ || !cards_) {
            return fail("联机战斗数据库尚未初始化");
        }

        // 2. 检查开战条件
        if (!CanStartGame()) {
            return fail("双方尚未满足开战条件");
        }

        // 3. 加载敌人及遭遇数据库
        auto content = std::make_unique<ContentDatabase>();

        std::string load_error;

        if (!content->Load(
            "Resources/data/enemies.json",
            "Resources/data/encounters.json",
            &load_error))
        {
            return fail("加载敌人数据库失败: " + load_error);
        }

        // 4. 加载联机专用遗物数据库
        auto relics = std::make_unique<RelicManager>();

        if (!relics->LoadFromJson(
            "Resources/data/relics.json",
            &load_error))
        {
            return fail("加载遗物数据库失败: " + load_error);
        }

        // 5. 创建战斗配置
        BattleConfig result;

        // 随机种子由房主统一生成
        result.seed = static_cast<uint64_t>(
            std::chrono::steady_clock::now()
            .time_since_epoch().count()
            );

        // 6. 构建两名玩家的初始配置
        for (int player_id = 0;
            player_id < kMaxPlayers;
            ++player_id)
        {
            const RoomPlayer* room_player =
                FindPlayer(player_id);

            if (!room_player) {
                return fail("房间玩家不存在");
            }

            const CharacterDef* def =
                characters_->Get(room_player->character);

            if (!def) {
                return fail(
                    "未知角色: " + room_player->character
                );
            }

            PlayerSetup player;

            player.player_id = player_id;
            player.character = def->id;
            player.max_hp = def->max_hp;
            player.max_energy = def->max_energy;
            player.retain_block = def->retain_block;
            player.deck = def->starting_deck;
            player.relics = def->starting_relics;

            // 检查初始遗物是否合法
            for (const auto& relic_id : player.relics) {
                if (!relics->Get(relic_id)) {
                    return fail("未知遗物: " + relic_id);
                }
            }

            // 为当前玩家装备初始遗物
            relics->Attach(
                player.player_id,
                player.relics
            );

            result.players.push_back(std::move(player));
        }

        // 7. 获取第一场联机战斗的遭遇
        const EncounterDef* encounter =
            content->Encounter("encounter_slime");

        if (!encounter || encounter->enemies.empty()) {
            return fail("找不到联机战斗遭遇");
        }

        // 8. 构建敌人配置
        int enemy_id = 0;

        for (const auto& def_id : encounter->enemies) {

            const EnemyDef* def =
                content->Enemy(def_id);

            if (!def) {
                return fail("未知敌人: " + def_id);
            }

            EnemySetup enemy;

            enemy.enemy_id = enemy_id++;
            enemy.def_id = def_id;
            enemy.max_hp = 0;
            enemy.def = def;

            result.enemies.push_back(enemy);
        }

        // 9. 保存数据库，保证战斗期间指针有效
        content_ = std::move(content);
        relics_ = std::move(relics);

        // 10. 输出完整战斗配置
        *config = std::move(result);

        if (error) {
            error->clear();
        }

        return true;
    }
    
    void RoomManager::StartGame()
    {
        // 1. 只有房主可以开始游戏
        if (!is_host_)
        {
            last_error_ = "只有房主可以开始游戏";
            return;
        }

        // 2. 检查双方是否满足开战条件
        if (!CanStartGame())
        {
            last_error_ = "双方尚未满足开战条件";
            return;
        }

        // 3. 构建真实的双人战斗配置
        BattleConfig config;
        std::string error;

        if (!BuildBattleConfig(&config, &error))
        {
            last_error_ = error;
            return;
        }

        // 开始战斗后不再允许局域网发现。
        lan_discovery_.Stop();

        // 4. 创建房主权威战斗管理器
        battle_ = std::make_unique<BattleManager>();

        // 5. 重置战斗状态
        state_ = GameState{};
        last_seq_ = 0;
        last_event_seq_ = 0;
        last_error_.clear();

        // 6. 进入战斗阶段
        // StartBattle 期间可能同步触发观察者回调，
        // 因此需要提前设置房间阶段。
        room_.phase = RoomPhase::kInBattle;

        // 7. 调用 A 模块的真实战斗初始化接口
        battle_->StartBattle(
            config,
            cards_,
            relics_.get(),
            nullptr
        );

        // 战斗初始化完成后，再挂载网络观察者。
        battle_->SetObserver(this);

        // 8. 保存房主的最新战斗快照
        state_ = battle_->state();
        last_seq_ = state_.seq;

        // 9. 根据实际战斗状态确定房间阶段
        room_.phase = battle_->IsOver()
            ? RoomPhase::kResult
            : RoomPhase::kInBattle;

        // 10. 同步房间信息及战斗快照
        BroadcastRoomInfo();
        BroadcastState();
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

        // 确保广播的是服务器分配的真实房间号。
        if (relay_mode_)
        {
            const std::string code =
                network_.relay_room_code();

            if (code.empty())
            {
                return;
            }

            room_.code = code;
        }

        network_.Send(MakeMessage(
            MessageType::kRoomInfo,
            EncodeRoomInfo(room_)));
    }


    void RoomManager::BroadcastState()
    {
        if (!is_host_ || !network_.connected())
        {
            return;
        }

        Message msg;
        msg.type = MessageType::kGameState;
        msg.seq = state_.seq;
        msg.payload = GameStateCodec::Encode(state_);

        network_.Send(msg);
    }

    void RoomManager::BroadcastGameOver(
        BattleResult result)
    {
        if (!is_host_ || !network_.connected())
        {
            return;
        }

        network_.Send(MakeMessage(
            MessageType::kGameOver,
            { {"result", static_cast<int>(result)} },
            state_.seq));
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
            {
                const auto& seq = data.at("seq");

                if (!seq.is_number_integer() ||
                    seq < 0 ||
                    seq > 4294967295ULL)
                {
                    SendError("无效的状态版本号");
                    break;
                }

                if (!data.at("player_id").is_number_integer() ||
                    data.at("player_id") != 1)
                {
                    SendError("玩家身份不合法");
                    break;
                }

                if (!data.at("card_instance_id").is_number_integer() ||
                    !data.at("target_enemy_id").is_number_integer() ||
                    !data.at("target_player_id").is_number_integer())
                {
                    SendError("出牌参数格式错误");
                    break;
                }

                PlayCardRequest request;

                // 客机身份固定为 1。
                request.player_id = 1;

                request.card_instance_id =
                    data.at("card_instance_id").get<int>();

                request.target_enemy_id =
                    data.at("target_enemy_id").get<int>();

                request.target_player_id =
                    data.at("target_player_id").get<int>();

                request.expected_seq = seq.get<uint32_t>();

                if (request.expected_seq != msg.seq)
                {
                    SendError("消息版本号不一致");
                    break;
                }

                ApplyPlayCard(request);
                break;
            }

            case MessageType::kEndTurn:
            {
                const auto& seq = data.at("seq");

                if (!seq.is_number_integer() ||
                    seq < 0 ||
                    seq > 4294967295ULL)
                {
                    SendError("无效的状态版本号");
                    break;
                }

                if (!data.at("player_id").is_number_integer() ||
                    data.at("player_id") != 1)
                {
                    SendError("玩家身份不合法");
                    break;
                }

                if (seq.get<uint32_t>() != msg.seq)
                {
                    SendError("消息版本号不一致");
                    break;
                }

                ApplyEndTurn(1, seq.get<uint32_t>());
                break;
            }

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

            case MessageType::kBattleEvent:
            {
                if (room_.phase != RoomPhase::kInBattle)
                {
                    break;
                }

                BattleEvent event;
                std::string error;

                if (!BattleEventCodec::Decode(
                    msg.payload, &event, &error))
                {
                    last_error_ = error;
                    break;
                }

                if (event.seq != msg.seq)
                {
                    last_error_ = "战斗事件序号不一致";
                    break;
                }

                DispatchBattleEvent(event);
                break;
            }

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
        const std::string& message)
    {
        last_error_ = message;

        // 普通业务错误不会关闭房间。
        if (network_.connected())
        {
            return;
        }

        // 判断中继服务器是否已经连接失败。
        const bool relay_failed =
            relay_mode_ &&
            network_.relay_state() ==
            NetworkManager::RelayState::kFailed;

        // 正常等待客机时，不应误判为断线。
        // 但中继连接失败时，必须关闭房间。
        if (is_host_ &&
            !was_connected_ &&
            !FindPlayer(1) &&
            !relay_failed)
        {
            return;
        }

        // 房间断开连接，停止局域网发现。
        lan_discovery_.Stop();

        // 取消尚未发送的加入请求。
        relay_join_pending_ = false;
        relay_nickname_.clear();

        // 更新所有玩家的连接状态。
        for (auto& player : room_.players)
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
        if (!CanAct())
        {
            last_error_ = "当前不能出牌";
            return;
        }

        // 房主直接调用本地战斗管理器。
        if (is_host_)
        {
            PlayCardRequest request;

            request.player_id = local_player_;
            request.card_instance_id = card_instance_id;
            request.target_enemy_id = target_enemy_id;
            request.target_player_id = target_player_id;
            request.expected_seq = state_.seq;

            ApplyPlayCard(request);
            return;
        }

        // 客机通过网络向房主提交请求。
        network_.Send(MakeMessage(
            MessageType::kPlayCard,
            {
                {"player_id", local_player_},
                {"card_instance_id", card_instance_id},
                {"target_enemy_id", target_enemy_id},
                {"target_player_id", target_player_id},
                {"seq", state_.seq}
            },
            state_.seq));

        last_error_.clear();
    }

    void RoomManager::SubmitEndTurn()
    {
        if (!CanAct())
        {
            last_error_ = "当前不能结束回合";
            return;
        }

        // 房主直接处理结束回合。
        if (is_host_)
        {
            ApplyEndTurn(local_player_, state_.seq);
            return;
        }

        // 客机向房主发送结束回合请求。
        network_.Send(MakeMessage(
            MessageType::kEndTurn,
            {
                {"player_id", local_player_},
                {"seq", state_.seq}
            },
            state_.seq));

        last_error_.clear();
    }

    bool RoomManager::CanAct() const
    {
        if (!network_.connected() ||
            room_.phase != RoomPhase::kInBattle ||
            state_.phase != Phase::kPlayerTurn ||
            state_.result != BattleResult::kNone ||
            state_.active_player != local_player_)
        {
            return false;
        }

        if (is_host_ && !battle_)
        {
            return false;
        }

        for (const auto& player : state_.players)
        {
            if (player.player_id == local_player_)
            {
                return player.alive && player.connected;
            }
        }

        return false;
    }

    // ============================================================
// IBattleObserver
// ============================================================

    void RoomManager::SetBattleEventHandler(
        BattleEventHandler handler)
    {
        battle_event_handler_ = std::move(handler);
    }

    void RoomManager::ClearBattleEventHandler()
    {
        battle_event_handler_ = nullptr;
    }

    void RoomManager::DispatchBattleEvent(
        const BattleEvent& event)
    {
        // 防止同一个事件被重复播放。
        if (event.seq <= last_event_seq_)
        {
            return;
        }

        last_event_seq_ = event.seq;

        if (battle_event_handler_)
        {
            battle_event_handler_(event);
        }
    }

    void RoomManager::BroadcastBattleEvent(
        const BattleEvent& event)
    {
        if (!is_host_ || !network_.connected())
        {
            return;
        }

        Message msg;
        msg.type = MessageType::kBattleEvent;
        msg.seq = event.seq;
        msg.payload = BattleEventCodec::Encode(event);

        network_.Send(msg);
    }

    void RoomManager::OnEvent(
        const BattleEvent& event)
    {
        if (!is_host_ ||
            room_.phase != RoomPhase::kInBattle)
        {
            return;
        }

        // 向客机发送权威战斗事件。
        BroadcastBattleEvent(event);

        // 房主本地也接收相同的事件。
        DispatchBattleEvent(event);
    }

    void RoomManager::OnStateChanged(
        const GameState& state)
    {
        if (!is_host_ ||
            room_.phase != RoomPhase::kInBattle)
        {
            return;
        }

        state_ = state;
        last_seq_ = state.seq;

        const bool finished =
            state_.result != BattleResult::kNone;

        if (finished)
        {
            room_.phase = RoomPhase::kResult;
        }

        // 先同步完整战斗状态。
        BroadcastState();

        // 再通知客机战斗结束。
        if (finished)
        {
            BroadcastRoomInfo();
            BroadcastGameOver(state_.result);
        }
    }

    void RoomManager::OnBattleEnd(
        BattleResult result)
    {
        // 统一由 OnStateChanged 发送最终状态及结果，
        // 避免在最终快照生成前提前发送 GAME_OVER。
        (void)result;
    }

    void RoomManager::RejectAction(
        int player_id,
        RejectReason reason,
        const std::string& message)
    {
        // 房主自己的非法操作，直接在本地记录。
        if (player_id == local_player_)
        {
            OnRejected(reason, message, state_.seq);
            return;
        }

        // 客机的非法操作，通过网络返回拒绝原因。
        if (is_host_ && network_.connected())
        {
            network_.Send(MakeMessage(
                MessageType::kActionRejected,
                {
                    {"reason", static_cast<int>(reason)},
                    {"message", message},
                    {"seq", state_.seq}
                },
                state_.seq));
        }
    }

    void RoomManager::ApplyPlayCard(
        const PlayCardRequest& request)
    {
        if (!is_host_)
        {
            return;
        }

        if (!battle_ ||
            room_.phase != RoomPhase::kInBattle ||
            battle_->IsOver())
        {
            RejectAction(
                request.player_id,
                RejectReason::kBattleOver,
                "当前没有正在进行的战斗"
            );
            return;
        }

        // 检查客户端看到的状态版本。
        if (request.expected_seq != state_.seq)
        {
            RejectAction(
                request.player_id,
                RejectReason::kStaleSeq,
                "战斗状态已更新，请重新操作"
            );
            return;
        }

        // 调用 A 模块的统一出牌接口。
        const PlayCardResult result =
            battle_->PlayCard(request);

        if (!result.ok)
        {
            RejectAction(
                request.player_id,
                result.reason,
                result.message
            );
            return;
        }

        last_error_.clear();

        // 成功后的状态同步由 OnStateChanged() 负责。
    }

    void RoomManager::ApplyEndTurn(
        int player_id,
        uint32_t expected_seq)
    {
        if (!is_host_)
        {
            return;
        }

        if (!battle_ ||
            room_.phase != RoomPhase::kInBattle ||
            battle_->IsOver())
        {
            RejectAction(
                player_id,
                RejectReason::kBattleOver,
                "当前没有正在进行的战斗"
            );
            return;
        }

        // 防止重复或过期的结束回合请求。
        if (expected_seq != state_.seq)
        {
            RejectAction(
                player_id,
                RejectReason::kStaleSeq,
                "战斗状态已更新，请重新操作"
            );
            return;
        }

        if (!battle_->EndTurn(player_id))
        {
            RejectAction(
                player_id,
                RejectReason::kNotYourTurn,
                "当前不是你的回合"
            );
            return;
        }

        last_error_.clear();

        // 成功后的状态同步由 OnStateChanged() 负责。
    }

} // namespace ccg
