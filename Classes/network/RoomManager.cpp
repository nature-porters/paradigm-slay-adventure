#include "adventure/CoopRunManager.h"
#include "network/RoomManager.h"
#include "network/GameStateCodec.h"
#include "network/BattleEventCodec.h"
#include "network/CoopRunStateCodec.h"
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
        bool MatchesBattle(const Json& data, uint32_t epoch)
        {
            return data.contains("battle_epoch") &&
                data.at("battle_epoch").is_number_unsigned() &&
                data.at("battle_epoch") == epoch;
        }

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
                {"random_map", room.random_map},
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

                result.random_map = data.value("random_map", false);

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

        // 初始化双人冒险管理器。
        if (characters_) {
            coop_run_ =
                std::make_unique<CoopRunManager>(*characters_);
        }
        else {
            coop_run_.reset();
        }
    }

    void RoomManager::ResetRoom()
    {
        pending_nickname_.clear();
        ClearBattleEventHandler();
        last_event_seq_ = 0;

        // 停止局域网发现并释放 UDP 资源。
        lan_discovery_.Stop();

        // 按照依赖顺序释放联机战斗资源。
// BattleManager 可能持有敌人定义及遗物服务的引用，
// 必须先于这些资源销毁。
        battle_.reset();
        relics_.reset();
        content_.reset();

        // 释放整局双人冒险数据。
        coop_run_.reset();

        // 清除冒险快照，避免旧房间的数据残留。
        coop_state_ = CoopRunState{};
        reward_request_pending_ = false;

        // 重置房间信息
        room_ = RoomInfo{};
        room_.phase = RoomPhase::kClosed;

        coop_state_ = CoopRunState{};
        reward_request_pending_ = false;

        // 重置战斗快照
        state_ = GameState{};

        // 重置网络身份及状态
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

        SendJoinRequest(nickname);
        if (error) error->clear();
        return true;
    }

    bool RoomManager::BeginDirectJoin(const std::string& ip, uint16_t port,
                                      const std::string& nickname, std::string* error)
    {
        if (!ValidNickname(nickname) || IsConnecting())
        {
            if (error) *error = "昵称无效或正在连接";
            return false;
        }
        CloseRoom();
        if (!network_.BeginJoin(ip, port, error)) return false;
        pending_nickname_ = nickname;
        return true;
    }

    void RoomManager::SendJoinRequest(const std::string& nickname)
    {
        is_host_ = false;
        local_player_ = 1;
        was_connected_ = true;

        room_.phase = RoomPhase::kLobby;

        network_.Send(MakeMessage(
            MessageType::kJoinRoom,
            {{"nickname", nickname}}));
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
        if (IsConnecting())
        {
            const auto state = network_.PollJoin(&last_error_);
            if (state == NetworkManager::JoinState::Pending) return;
            if (state == NetworkManager::JoinState::Ready)
                SendJoinRequest(pending_nickname_);
            pending_nickname_.clear();
            return;
        }
        // 在主线程处理收到的网络消息。
        network_.Poll();

        const bool connected = network_.connected();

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

    void RoomManager::SetRandomMap(bool random_map)
    {
        if (!is_host_) {
            last_error_ = "只有房主可以修改地图模式";
            return;
        }
        if (room_.phase != RoomPhase::kLobby) {
            last_error_ = "当前阶段不能修改地图模式";
            return;
        }
        room_.random_map = random_map;
        BroadcastRoomInfo();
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
        if (!is_host_) {
            last_error_ = "只有房主可以开始游戏";
            return;
        }

        // 2. 检查开战条件
        if (!CanStartGame()) {
            last_error_ = "双方尚未满足开战条件";
            return;
        }

        // 3. 检查冒险管理器
        if (!characters_ || !cards_) {
            last_error_ = "联机战斗数据库尚未初始化";
            return;
        }

        // Ensure the cooperative run manager exists.
        if (!coop_run_) {
            coop_run_ =
                std::make_unique<CoopRunManager>(*characters_);
        }

        const RoomPlayer* host = FindPlayer(0);
        const RoomPlayer* guest = FindPlayer(1);

        if (!host || !guest) {
            last_error_ = "房间玩家不存在";
            return;
        }

        // 4. 生成本局统一随机种子
        const uint64_t seed = static_cast<uint64_t>(
            std::chrono::steady_clock::now()
            .time_since_epoch().count()
            );

        // 5. 初始化真正的双人冒险
        std::string error;

        if (!coop_run_->StartNewRun(
            host->character,
            guest->character,
            seed,
            &error,
            room_.random_map
        )) {
            last_error_ = "初始化双人冒险失败: " + error;
            return;
        }

        if (!StartCoopBattle(1)) {
            coop_run_->Reset();
        }
    }

    bool RoomManager::CanSelectNode() const
    {
        return is_host_ && IsConnected() && cards_ && coop_run_ &&
            room_.phase == RoomPhase::kResult &&
            coop_state_.active && !coop_state_.finished &&
            coop_state_.phase == CoopRunPhase::kMap &&
            coop_run_->phase() == CoopRunPhase::kMap &&
            coop_run_->revision() == coop_state_.revision &&
            !coop_state_.map.reachable.empty();
    }

    bool RoomManager::SubmitSelectNode(int node_id)
    {
        if (!CanSelectNode()) {
            last_error_ = "只有房主可以在地图阶段选路";
            return false;
        }
        const auto& reachable = coop_state_.map.reachable;
        if (std::find(reachable.begin(), reachable.end(), node_id) == reachable.end()) {
            last_error_ = "无法到达该节点";
            return false;
        }
        const auto* map = coop_run_->map();
        const auto* node = map ? map->Get(node_id) : nullptr;
        if (!node) {
            last_error_ = "地图节点不存在";
            return false;
        }
        if (node->IsCombat() && coop_state_.battle_epoch == UINT32_MAX) {
            last_error_ = "战斗编号已达上限";
            return false;
        }
        if (!coop_run_->EnterNode(node_id, &last_error_)) {
            return false;
        }
        if (!node->IsCombat()) {
            CoopRunState pending;
            if (!BuildCoopRunState(coop_state_.battle_epoch, &pending, &last_error_)) {
                coop_run_->CancelUnpublishedMove();
                return false;
            }
            coop_state_ = std::move(pending);
            last_error_.clear();
            BroadcastCoopRunState();
            return true;
        }
        if (!StartCoopBattle(coop_state_.battle_epoch + 1)) {
            coop_run_->CancelUnpublishedMove();
            return false;
        }
        return true;
    }

    bool RoomManager::CanResolveNode() const
    {
        const auto phase = coop_state_.phase;
        return is_host_ && IsConnected() && coop_run_ &&
            room_.phase == RoomPhase::kResult &&
            coop_state_.active && !coop_state_.finished &&
            coop_run_->phase() == phase &&
            coop_run_->revision() == coop_state_.revision &&
            (phase == CoopRunPhase::kRest || phase == CoopRunPhase::kTreasure ||
             phase == CoopRunPhase::kEvent);
    }

    bool RoomManager::SubmitResolveNode(uint32_t expected_revision, int choice)
    {
        if (!CanResolveNode() || expected_revision != coop_state_.revision) {
            last_error_ = "仅房主可确认当前待结算节点";
            return false;
        }
        const auto phase = coop_state_.phase;
        if (phase == CoopRunPhase::kEvent) {
            const EventDef* ev = coop_run_->CurrentEvent();
            if (ev == nullptr || choice < 0 ||
                choice >= static_cast<int>(ev->options.size())) {
                last_error_ = "节点选项无效";
                return false;
            }
        } else if (choice != -1) {
            last_error_ = "节点选项无效";
            return false;
        }

        // Stage independent copies so a failed snapshot never grants half a
        // reward or leaves the host ahead of the last published revision.
        auto staged = std::make_unique<CoopRunManager>(coop_run_->characters_);
        staged->seed_ = coop_run_->seed_;
        staged->phase_ = phase;
        staged->revision_ = expected_revision;
        staged->reward_completed_ = coop_run_->reward_completed_;
        staged->reward_choices_ = coop_run_->reward_choices_;
        for (int id = 0; id < 2; ++id)
            staged->runs_[id] = std::make_unique<RunManager>(*coop_run_->runs_[id]);

        bool ok = false;
        switch (phase) {
        case CoopRunPhase::kRest:
            ok = staged->ResolveRest(&last_error_);
            break;
        case CoopRunPhase::kTreasure:
            ok = staged->ResolveTreasure(&last_error_);
            break;
        case CoopRunPhase::kEvent:
            ok = staged->ResolveEvent(choice, &last_error_);
            break;
        default:
            return false;
        }
        if (!ok) return false;

        CoopRunState result;
        coop_run_.swap(staged);
        if (!BuildCoopRunState(coop_state_.battle_epoch, &result, &last_error_)) {
            coop_run_.swap(staged);
            return false;
        }
        result.event_choice = choice;
        if (!CoopRunStateCodec::Validate(result, &last_error_)) {
            coop_run_.swap(staged);
            return false;
        }
        coop_state_ = std::move(result);
        last_error_.clear();
        BroadcastCoopRunState();
        return true;
    }

    bool RoomManager::StartCoopBattle(uint32_t epoch)
    {
        // Stage all fallible work before replacing the previous battle.
        BattleConfig config;
        CoopRunState snapshot;
        if (!coop_run_->MakeBattleConfig(&config, &last_error_) ||
            !BuildCoopRunState(epoch, &snapshot, &last_error_)) {
            return false;
        }
        if (config.players.size() != kMaxPlayers || config.enemies.empty()) {
            last_error_ = "双人战斗配置不完整";
            return false;
        }

        auto relics = std::make_unique<RelicManager>();
        if (!relics->LoadFromJson("Resources/data/relics.json", &last_error_)) {
            return false;
        }
        for (const auto& player : config.players) {
            relics->Attach(player.player_id, player.relics);
        }
        auto next = std::make_unique<BattleManager>();
        next->StartBattle(config, cards_, relics.get(), nullptr);
        if (next->state().players.size() != kMaxPlayers ||
            next->state().enemies.empty() || next->IsOver()) {
            last_error_ = "战斗初始状态异常";
            return false;
        }

        if (epoch == 1) lan_discovery_.Stop();
        // Destroy the old observer source before its relic service.
        battle_ = std::move(next);
        relics_ = std::move(relics);
        battle_->SetObserver(this);
        coop_state_ = std::move(snapshot);
        state_ = battle_->state();
        last_seq_ = state_.seq;
        last_event_seq_ = 0;
        reward_request_pending_ = false;
        last_error_.clear();
        room_.phase = RoomPhase::kInBattle;

        // TCP order: install the new epoch before the low sequence numbers.
        BroadcastRoomInfo();
        BroadcastCoopRunState();
        BroadcastState();
        return true;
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


    // ============================================================
// 双人冒险状态同步
// ============================================================

    bool RoomManager::BuildCoopRunState(
        uint32_t battle_epoch,
        CoopRunState* out,
        std::string* error
    ) const
    {
        if (error != nullptr)
        {
            error->clear();
        }

        auto fail = [&](const std::string& message)
            {
                if (error != nullptr)
                {
                    *error = message;
                }
                return false;
            };

        if (out == nullptr)
        {
            return fail("冒险快照输出参数为空");
        }

        if (!is_host_)
        {
            return fail("只有房主可以生成冒险快照");
        }

        if (!coop_run_ || !coop_run_->active())
        {
            return fail("双人冒险尚未初始化");
        }

        const auto& run = *coop_run_;

        const auto* map = run.map();
        const auto* host = run.PlayerRun(0);
        const auto* guest = run.PlayerRun(1);

        if (!map || !host || !guest)
        {
            return fail("双人冒险数据不完整");
        }

        // 两名玩家必须处于同一条冒险路线。
        if (host->map_id != guest->map_id ||
            host->current_node != guest->current_node ||
            host->floor != guest->floor ||
            host->visited != guest->visited)
        {
            return fail("双人冒险路线不一致");
        }

        CoopRunState snapshot;

        // 1. 整局冒险信息
        snapshot.active = true;
        snapshot.phase = run.phase();
        snapshot.seed = run.seed();
        snapshot.revision = run.revision();
        snapshot.battle_epoch = battle_epoch;
        snapshot.finished = run.finished();
        snapshot.victory = run.victory();

        // 2. 双方共享的地图信息
        snapshot.map.map_id = host->map_id;
        snapshot.map.start_node = map->start_node();
        snapshot.map.current_node = run.current_node();
        snapshot.map.rows = map->rows();
        snapshot.map.floor = run.floor();
        snapshot.map.nodes = map->nodes();
        snapshot.map.visited = host->visited;
        snapshot.map.reachable = run.ReachableNodes();

        // 4. 当前事件节点内容（房主从事件池随机抽出，随快照下发给客户端）。
        const EventDef* current_event = run.CurrentEvent();
        if (current_event != nullptr) {
            snapshot.event.id = current_event->id;
            snapshot.event.title = current_event->title;
            snapshot.event.body = current_event->body;
            for (const auto& opt : current_event->options) {
                snapshot.event.options.push_back(opt.text);
            }
        }

        // 3. 两名玩家各自的冒险数据
        for (int i = 0; i < 2; ++i)
        {
            const auto* source = run.PlayerRun(i);
            auto& target = snapshot.players[i];

            target.player_id = i;
            target.character = source->character;

            target.hp = source->hp;
            target.max_hp = source->max_hp;
            target.max_energy = source->max_energy;
            target.gold = source->gold;

            target.deck = source->deck;
            target.relics = source->relics;

            target.reward_choices =
                run.RewardChoices(i);

            target.reward_completed =
                run.RewardCompleted(i);
        }

        // 4. 使用已有的快照校验器检查数据
        if (!CoopRunStateCodec::Validate(
            snapshot,
            error
        ))
        {
            return false;
        }

        // 校验全部通过后再替换输出。
        *out = std::move(snapshot);

        return true;
    }


    void RoomManager::BroadcastCoopRunState()
    {
        if (!is_host_ || !coop_state_.active)
        {
            return;
        }

        Message msg;

        msg.type = MessageType::kCoopRunState;
        msg.seq = coop_state_.revision;

        msg.payload =
            CoopRunStateCodec::Encode(coop_state_);

        network_.Send(msg);
    }


    void RoomManager::ReceiveCoopRunState(
        const Message& msg
    )
    {
        // 房主只使用自己生成的冒险数据。
        if (is_host_)
        {
            return;
        }

        CoopRunState incoming;
        std::string error;

        if (!CoopRunStateCodec::Decode(
            msg.payload,
            &incoming,
            &error
        ))
        {
            last_error_ =
                "解析双人冒险状态失败: " + error;
            return;
        }

        if (!incoming.active)
        {
            last_error_ = "收到无效的双人冒险状态";
            return;
        }

        // 消息版本必须和快照内部版本一致。
        if (msg.seq != incoming.revision)
        {
            last_error_ = "双人冒险状态版本不一致";
            return;
        }

        if (coop_state_.active)
        {
            // 同一局冒险的随机种子不能改变。
            if (incoming.seed != coop_state_.seed)
            {
                last_error_ = "双人冒险随机种子不一致";
                return;
            }

            // 忽略重复或过期的快照。
            if (incoming.revision <=
                coop_state_.revision)
            {
                return;
            }

            if (incoming.battle_epoch <
                coop_state_.battle_epoch)
            {
                last_error_ = "双人冒险战斗编号异常";
                return;
            }
        }

        // 必须与当前房间的玩家身份一致。
        for (int i = 0; i < 2; ++i)
        {
            const auto* player = FindPlayer(i);

            if (!player ||
                incoming.players[i].player_id != i ||
                incoming.players[i].character !=
                player->character)
            {
                last_error_ = "双人冒险玩家身份不一致";
                return;
            }
        }

        if (incoming.battle_epoch != coop_state_.battle_epoch) {
            if (incoming.phase != CoopRunPhase::kBattle ||
                incoming.battle_epoch != coop_state_.battle_epoch + 1 ||
                (coop_state_.active && coop_state_.phase != CoopRunPhase::kMap)) {
                last_error_ = "意外的战斗切换";
                return;
            }
            state_ = GameState{};
            last_seq_ = 0;
            last_event_seq_ = 0;
        }

        // 收到自己的奖励确认后解除等待。
// 对方先完成奖励时保留自己的请求等待状态。
        if (incoming.phase != CoopRunPhase::kReward ||
            incoming.battle_epoch !=
            coop_state_.battle_epoch ||
            (local_player_ >= 0 &&
                local_player_ < 2 &&
                incoming.players[local_player_]
                .reward_completed))
        {
            reward_request_pending_ = false;
        }

        // 只有完整校验通过后才更新本地缓存。
        coop_state_ = std::move(incoming);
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
        auto payload = Json::parse(GameStateCodec::Encode(state_));
        payload["battle_epoch"] = coop_state_.battle_epoch;
        msg.payload = payload.dump();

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
            {{"result", static_cast<int>(result)},
             {"battle_epoch", coop_state_.battle_epoch}},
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

            if (msg.type == MessageType::kPlayCard ||
                msg.type == MessageType::kEndTurn) {
                if (!coop_state_.active || coop_state_.phase != CoopRunPhase::kBattle ||
                    !MatchesBattle(data, coop_state_.battle_epoch)) {
                    SendError("战斗请求已过期");
                    return;
                }
            }

            switch (msg.type)
            {

            case MessageType::kChooseReward:
            case MessageType::kSkipReward:
            {
                const bool skip =
                    msg.type == MessageType::kSkipReward;

                CardDefId card;

                if (!skip)
                {
                    if (!data.contains("card") ||
                        !data.at("card").is_string())
                    {
                        SendError("奖励卡牌参数错误");
                        return;
                    }

                    card = data.at("card")
                        .get<std::string>();

                    if (card.empty())
                    {
                        SendError("奖励卡牌不能为空");
                        return;
                    }
                }

                std::string error;

                // 当前双人房间中，远端客机固定为玩家 1。
                // 不允许客机指定其他玩家身份。
                if (!ApplyCoopReward(
                    1,
                    skip,
                    card,
                    msg.seq,
                    &error
                ))
                {
                    SendError(error);
                }

                return;
            }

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

            if (msg.type == MessageType::kGameState ||
                msg.type == MessageType::kBattleEvent ||
                msg.type == MessageType::kGameOver ||
                msg.type == MessageType::kActionRejected) {
                // Standalone battles do not carry a cooperative snapshot.
                if ((coop_state_.active || data.contains("battle_epoch")) &&
                    (!coop_state_.active || !MatchesBattle(data, coop_state_.battle_epoch))) {
                    last_error_ = "战斗消息编号不匹配";
                    return;
                }
            }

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
            {
                // 允许奖励请求失败后重新选择。
                reward_request_pending_ = false;

                OnError(
                    data.at("message").get<std::string>()
                );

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

            case MessageType::kCoopRunState:
            {
                ReceiveCoopRunState(msg);
                return;
            }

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

        // 正常等待客机时，不应误判为断线。
        if (is_host_ &&
            !was_connected_ &&
            !FindPlayer(1))
        {
            return;
        }

        // 房间断开连接，停止局域网发现。
        lan_discovery_.Stop();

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
        Json payload = {
                {"player_id", local_player_},
                {"card_instance_id", card_instance_id},
                {"target_enemy_id", target_enemy_id},
                {"target_player_id", target_player_id},
                {"seq", state_.seq}
            };
        if (coop_state_.active) payload["battle_epoch"] = coop_state_.battle_epoch;
        network_.Send(MakeMessage(MessageType::kPlayCard, payload, state_.seq));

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
        Json payload = {
                {"player_id", local_player_},
                {"seq", state_.seq}
            };
        if (coop_state_.active) payload["battle_epoch"] = coop_state_.battle_epoch;
        network_.Send(MakeMessage(MessageType::kEndTurn, payload, state_.seq));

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
        auto payload = Json::parse(BattleEventCodec::Encode(event));
        payload["battle_epoch"] = coop_state_.battle_epoch;
        msg.payload = payload.dump();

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

    // ============================================================
// 双人冒险战后结算
// ============================================================

    // ============================================================
// 双人联机奖励选择
// ============================================================

    bool RoomManager::CanChooseReward() const
    {
        if (!IsConnected() ||
            room_.phase != RoomPhase::kResult ||
            !coop_state_.active ||
            coop_state_.finished ||
            coop_state_.phase != CoopRunPhase::kReward)
        {
            return false;
        }

        if (local_player_ < 0 ||
            local_player_ >= 2)
        {
            return false;
        }

        if (reward_request_pending_)
        {
            return false;
        }

        const auto& player =
            coop_state_.players[local_player_];

        return !player.reward_completed;
    }


    bool RoomManager::LocalRewardCompleted() const
    {
        if (!coop_state_.active ||
            local_player_ < 0 ||
            local_player_ >= 2)
        {
            return false;
        }

        return coop_state_
            .players[local_player_]
            .reward_completed;
    }


    bool RoomManager::WaitingForRewardPartner() const
    {
        if (!IsConnected() ||
            !coop_state_.active ||
            coop_state_.phase != CoopRunPhase::kReward ||
            local_player_ < 0 ||
            local_player_ >= 2)
        {
            return false;
        }

        const int partner = 1 - local_player_;

        return LocalRewardCompleted() &&
            !coop_state_.players[partner]
            .reward_completed;
    }


    bool RoomManager::ApplyCoopReward(
        int player_id,
        bool skip,
        const CardDefId& card,
        uint32_t battle_epoch,
        std::string* error
    )
    {
        if (error != nullptr)
        {
            error->clear();
        }

        auto fail = [&](const std::string& message)
            {
                if (error != nullptr)
                {
                    *error = message;
                }

                return false;
            };

        // 只有房主可以修改真实冒险数据。
        if (!is_host_ || !IsConnected())
        {
            return fail("当前无法处理奖励请求");
        }

        if (!coop_run_ ||
            !coop_run_->active() ||
            !coop_state_.active)
        {
            return fail("双人冒险尚未初始化");
        }

        if (player_id < 0 || player_id >= 2 ||
            !FindPlayer(player_id))
        {
            return fail("奖励玩家不存在");
        }

        if (room_.phase != RoomPhase::kResult ||
            coop_run_->phase() != CoopRunPhase::kReward ||
            coop_state_.phase != CoopRunPhase::kReward)
        {
            return fail("当前不处于奖励阶段");
        }

        // 使用战斗编号区分不同场次的奖励。
        // 允许双方在同一场战斗后同时提交奖励。
        if (battle_epoch == 0 ||
            battle_epoch != coop_state_.battle_epoch)
        {
            return fail("奖励请求已经过期");
        }

        if (coop_run_->RewardCompleted(player_id))
        {
            return fail("该玩家已经完成奖励选择");
        }

        if (!skip)
        {
            const auto& choices =
                coop_run_->RewardChoices(player_id);

            if (card.empty() ||
                std::find(
                    choices.begin(),
                    choices.end(),
                    card
                ) == choices.end())
            {
                return fail("所选卡牌不属于当前候选奖励");
            }
        }

        std::string detail;

        bool ok = false;

        if (skip)
        {
            ok = coop_run_->SkipReward(
                player_id,
                &detail
            );
        }
        else
        {
            ok = coop_run_->ChooseReward(
                player_id,
                card,
                &detail
            );
        }

        if (!ok)
        {
            return fail(
                "奖励处理失败: " + detail
            );
        }

        // 重新生成完整冒险快照。
        CoopRunState snapshot;

        if (!BuildCoopRunState(
            battle_epoch,
            &snapshot,
            &detail
        ))
        {
            return fail(
                "生成奖励快照失败: " + detail
            );
        }

        coop_state_ = std::move(snapshot);

        // 同步双方牌组和奖励完成状态。
        BroadcastCoopRunState();

        return true;
    }


    bool RoomManager::SubmitChooseReward(
        const CardDefId& card
    )
    {
        if (!CanChooseReward())
        {
            last_error_ = "当前不能选择奖励";
            return false;
        }

        const auto& choices =
            coop_state_.players[local_player_]
            .reward_choices;

        if (card.empty() ||
            std::find(
                choices.begin(),
                choices.end(),
                card
            ) == choices.end())
        {
            last_error_ = "请选择有效的奖励卡牌";
            return false;
        }

        last_error_.clear();

        // 房主直接执行。
        if (is_host_)
        {
            return ApplyCoopReward(
                local_player_,
                false,
                card,
                coop_state_.battle_epoch,
                &last_error_
            );
        }

        // 客机发送请求，等待房主确认。
        reward_request_pending_ = true;

        network_.Send(MakeMessage(
            MessageType::kChooseReward,
            {
                {"card", card}
            },
            coop_state_.battle_epoch
        ));

        return true;
    }


    bool RoomManager::SubmitSkipReward()
    {
        if (!CanChooseReward())
        {
            last_error_ = "当前不能跳过奖励";
            return false;
        }

        last_error_.clear();

        // 房主直接执行。
        if (is_host_)
        {
            return ApplyCoopReward(
                local_player_,
                true,
                CardDefId{},
                coop_state_.battle_epoch,
                &last_error_
            );
        }

        // 客机发送跳过请求。
        reward_request_pending_ = true;

        network_.Send(MakeMessage(
            MessageType::kSkipReward,
            Json::object(),
            coop_state_.battle_epoch
        ));

        return true;
    }

    bool RoomManager::SettleCoopBattle(
        const GameState& state,
        std::string* error
    )
    {
        if (error != nullptr)
        {
            error->clear();
        }

        auto fail = [&](const std::string& message)
            {
                if (error != nullptr)
                {
                    *error = message;
                }

                return false;
            };

        // 只有房主可以执行真实结算。
        if (!is_host_)
        {
            return fail("只有房主可以结算双人战斗");
        }

        // 检查冒险管理器及当前快照。
        if (!coop_run_ ||
            !coop_run_->active() ||
            !coop_state_.active)
        {
            return fail("双人冒险尚未初始化");
        }

        // 防止重复结算。
        if (coop_run_->phase() !=
            CoopRunPhase::kBattle ||
            coop_state_.phase !=
            CoopRunPhase::kBattle)
        {
            return fail("当前冒险阶段不能结算战斗");
        }

        // 检查战斗结果。
        if (state.result != BattleResult::kVictory &&
            state.result != BattleResult::kDefeat)
        {
            return fail("战斗尚未结束");
        }

        // 保存本场战斗编号。
        const uint32_t battle_epoch =
            coop_state_.battle_epoch;

        if (battle_epoch == 0)
        {
            return fail("双人战斗编号无效");
        }

        // 结算双方血量、金币、复活及奖励。
        std::string detail;

        if (!coop_run_->ApplyBattleResult(
            state,
            &detail
        ))
        {
            return fail(
                "双人战斗结算失败: " + detail
            );
        }

        // 重新生成完整冒险快照。
        CoopRunState snapshot;

        if (!BuildCoopRunState(
            battle_epoch,
            &snapshot,
            &detail
        ))
        {
            return fail(
                "生成战后冒险快照失败: " + detail
            );
        }

        // 更新房主本地冒险数据。
        coop_state_ = std::move(snapshot);

        return true;
    }

    void RoomManager::OnStateChanged(
        const GameState& state)
    {
        // 仅允许房主处理进行中的战斗。
        if (!is_host_ ||
            room_.phase != RoomPhase::kInBattle)
        {
            return;
        }

        // 保存最新权威战斗状态。
        state_ = state;
        last_seq_ = state.seq;

        const bool finished =
            state_.result != BattleResult::kNone;

        // 普通出牌及结束回合。
        if (!finished)
        {
            BroadcastState();
            return;
        }

        // ========================================================
        // 当前战斗已经结束
        // ========================================================

        // 阻止继续出牌和重复结算。
        room_.phase = RoomPhase::kResult;

        // 将最终战斗结果写回双人冒险管理器。
        std::string error;

        const bool settled =
            SettleCoopBattle(state_, &error);

        if (!settled)
        {
            last_error_ = error;

            // 保留最终战斗状态并通知客机发生错误。
            BroadcastState();
            BroadcastRoomInfo();
            SendError(error);

            return;
        }

        // 1. 同步战后冒险快照。
        BroadcastCoopRunState();

        // 2. 同步最终战斗状态。
        BroadcastState();

        // 3. 同步房间阶段。
        BroadcastRoomInfo();

        // 4. 通知客机当前战斗结束。
        BroadcastGameOver(state_.result);

        // 此处不关闭网络连接。
        // 后续由冒险阶段决定进入奖励、地图或最终结算。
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
                    {"battle_epoch", coop_state_.battle_epoch},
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
