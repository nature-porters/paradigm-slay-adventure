
#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <thread>

#include "network/NetworkManager.h"
#include "network/RoomManager.h"
#include "network/GameStateCodec.h"
#include "nlohmann_json/json.hpp"

using namespace ccg;
using Json = nlohmann::json;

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

bool WaitUntil(
    NetworkManager &host,
    RoomManager &client,
    const std::function<bool()> &condition,
    int timeout_ms = 3000)
{

    auto deadline =
        std::chrono::steady_clock::now() +
        std::chrono::milliseconds(timeout_ms);

    while (std::chrono::steady_clock::now() < deadline)
    {
        host.Poll();
        client.Tick();

        if (condition())
        {
            return true;
        }

        std::this_thread::sleep_for(
            std::chrono::milliseconds(5));
    }

    return false;
}

void SendMessage(
    NetworkManager &host,
    MessageType type,
    const Json &payload,
    uint32_t seq = 0)
{

    Message msg;
    msg.type = type;
    msg.seq = seq;
    msg.payload = payload.dump();

    host.Send(msg);
}

void SendState(
    NetworkManager &host,
    const GameState &state)
{

    Message msg;
    msg.type = MessageType::kGameState;
    msg.seq = state.seq;
    msg.payload = GameStateCodec::Encode(state);

    host.Send(msg);
}

// 利用 TCP 消息的顺序性，确认前面的消息已经处理。
bool FlushMessages(
    NetworkManager &host,
    RoomManager &client,
    uint32_t token,
    uint32_t &last_pong)
{

    SendMessage(
        host,
        MessageType::kPing,
        {{"time", token}},
        token);

    return WaitUntil(host, client, [&]
                     { return last_pong == token; });
}

GameState MakeState(uint32_t seq)
{
    GameState state;

    state.seq = seq;
    state.round = 1;
    state.phase = Phase::kPlayerTurn;
    state.active_player = 1;
    state.result = BattleResult::kNone;

    PlayerSnapshot p0;
    p0.player_id = 0;
    p0.character = "ironwall";
    p0.hp = 80;
    p0.max_hp = 80;
    p0.energy = 3;
    p0.max_energy = 3;
    p0.ready = true;
    p0.connected = true;

    PlayerSnapshot p1;
    p1.player_id = 1;
    p1.character = "poisonblade";
    p1.hp = 70;
    p1.max_hp = 70;
    p1.energy = 3;
    p1.max_energy = 3;
    p1.ready = true;
    p1.connected = true;

    p1.hand.push_back({101, "strike", 1});
    p1.hand.push_back({102, "defend", 1});

    EnemySnapshot enemy;
    enemy.enemy_id = 0;
    enemy.def_id = "test_enemy";
    enemy.name = "测试敌人";
    enemy.hp = 50;
    enemy.max_hp = 50;
    enemy.intent.kind = "attack";
    enemy.intent.damage = 8;
    enemy.intent.label = "攻击";

    state.players.push_back(p0);
    state.players.push_back(p1);
    state.enemies.push_back(enemy);

    return state;
}

int main()
{
    NetworkManager host;
    RoomManager client;

    std::string error;
    bool join_received = false;
    uint32_t last_pong = 0;
    int play_received = 0;
    int end_turn_received = 0;

    Json play_payload;
    Json end_turn_payload;

    // 模拟主机收到加入房间请求后返回房间信息。
    host.SetMessageHandler([&](const Message &msg)
                           {
        if (msg.type == MessageType::kJoinRoom) {
            join_received = true;

            Json players = Json::array({
                {
                    {"id", 0},
                    {"nickname", "Host"},
                    {"character", "ironwall"},
                    {"ready", true},
                    {"connected", true}
                },
                {
                    {"id", 1},
                    {"nickname", "Client"},
                    {"character", "poisonblade"},
                    {"ready", true},
                    {"connected", true}
                }
            });

            SendMessage(
                host,
                MessageType::kRoomInfo,
                {
                    {"code", "123456"},
                    {"phase",
                     static_cast<int>(RoomPhase::kLobby)},
                    {"players", players}
                });
        }

        if (msg.type == MessageType::kPong) {
            last_pong = msg.seq;
        }
    
    if (msg.type == MessageType::kPlayCard) {
    ++play_received;
    play_payload = Json::parse(msg.payload);
}

if (msg.type == MessageType::kEndTurn) {
    ++end_turn_received;
    end_turn_payload = Json::parse(msg.payload);
} });

    // 1. 建立真实 TCP 连接。
    bool hosted = host.Host(0, &error);
    Check(hosted, "Mock host starts");

    if (!hosted)
    {
        std::cout << error << '\n';
        return 1;
    }

    bool joined = client.JoinRoom(
        "127.0.0.1",
        host.local_port(),
        "Client",
        &error);

    Check(joined, "RoomManager client connects");

    if (!joined)
    {
        std::cout << error << '\n';
        return 1;
    }

    bool room_ready = WaitUntil(host, client, [&]
                                { return join_received &&
                                         client.room().players.size() == 2; });

    Check(room_ready, "Room information received");

    if (!room_ready)
    {
        return 1;
    }

    Check(client.room().phase == RoomPhase::kLobby,
          "Client initially in lobby");

    // 2. 大厅阶段不能直接处理 GAME_OVER。
    SendMessage(
        host,
        MessageType::kGameOver,
        {{"result",
          static_cast<int>(BattleResult::kVictory)}});

    Check(FlushMessages(host, client, 1001, last_pong) &&
              client.room().phase == RoomPhase::kLobby,
          "Premature GAME_OVER ignored");

    // 3. 主机发送第一份战斗快照。
    GameState initial = MakeState(1);

    SendState(host, initial);

    Check(WaitUntil(host, client, [&]
                    { return client.state().seq == 1; }),
          "Initial GAME_STATE received");

    Check(client.room().phase == RoomPhase::kInBattle,
          "Client enters battle phase");

    Check(GameStateCodec::Encode(client.state()) ==
              GameStateCodec::Encode(initial),
          "Complete initial state synchronized");

    // 客机操作请求专项测试。

    Check(client.CanAct(),
          "Client can act during own turn");

    client.SubmitPlayCard(101, 0, kNoPlayer);

    Check(WaitUntil(host, client, [&]
                    { return play_received == 1; }),
          "Host receives PLAY_CARD request");

    Check(play_payload == Json({{"player_id", 1},
                                {"card_instance_id", 101},
                                {"target_enemy_id", 0},
                                {"target_player_id", kNoPlayer},
                                {"seq", 1}}),
          "PLAY_CARD payload is correct");

    Check(GameStateCodec::Encode(client.state()) ==
              GameStateCodec::Encode(initial),
          "Playing card does not modify local state");

    client.SubmitEndTurn();

    Check(WaitUntil(host, client, [&]
                    { return end_turn_received == 1; }),
          "Host receives END_TURN request");

    Check(end_turn_payload == Json({{"player_id", 1},
                                    {"seq", 1}}),
          "END_TURN payload is correct");

    Check(GameStateCodec::Encode(client.state()) ==
              GameStateCodec::Encode(initial),
          "Ending turn does not modify local state");

    // 模拟轮到主机行动。
    GameState host_turn = initial;
    host_turn.active_player = 0;

    SendState(host, host_turn);

    Check(WaitUntil(host, client, [&]
                    { return client.state().active_player == 0; }),
          "Host turn synchronized");

    Check(!client.CanAct(),
          "Client cannot act during host turn");

    client.SubmitPlayCard(101, 0, kNoPlayer);

    Check(client.LastError() == "当前不能出牌",
          "Out-of-turn card request blocked");

    client.SubmitEndTurn();

    Check(client.LastError() == "当前不能结束回合",
          "Out-of-turn end turn blocked");

    Check(FlushMessages(host, client, 2001, last_pong) &&
              play_received == 1 &&
              end_turn_received == 1,
          "Blocked actions are not transmitted");

    // 恢复初始状态，继续原有测试。
    SendState(host, initial);

    Check(WaitUntil(host, client, [&]
                    { return client.state().active_player == 1; }),
          "Client turn restored");

    Check(client.CanAct(),
          "Client can act again");

    // 4. 模拟主机完成一次出牌结算。
    GameState updated = initial;

    updated.seq = 2;
    updated.players[1].energy = 2;
    updated.players[1].hand.erase(
        updated.players[1].hand.begin());

    updated.enemies[0].hp = 44;

    SendState(host, updated);

    Check(WaitUntil(host, client, [&]
                    { return client.state().seq == 2; }),
          "Updated GAME_STATE received");

    Check(client.state().players.size() == 2 &&
              client.state().players[1].energy == 2,
          "Updated energy synchronized");

    Check(client.state().players.size() == 2 &&
              client.state().players[1].hand.size() == 1,
          "Updated hand synchronized");

    Check(client.state().enemies.size() == 1 &&
              client.state().enemies[0].hp == 44,
          "Updated enemy HP synchronized");

    // 5. 发送旧版本快照。
    SendState(host, initial);

    Check(FlushMessages(host, client, 1002, last_pong) &&
              client.state().seq == 2 &&
              GameStateCodec::Encode(client.state()) ==
                  GameStateCodec::Encode(updated),
          "Stale snapshot ignored");

    // 6. 发送缺少必要字段的战斗快照。
    SendMessage(
        host,
        MessageType::kGameState,
        {{"seq", 3}},
        3);

    Check(WaitUntil(host, client, [&]
                    { return client.LastError().find(
                                 "战斗快照解析失败") != std::string::npos; }),
          "Invalid snapshot rejected");

    Check(GameStateCodec::Encode(client.state()) ==
              GameStateCodec::Encode(updated),
          "Invalid snapshot preserves previous state");

    // 7. 发送操作拒绝消息。
    SendMessage(
        host,
        MessageType::kActionRejected,
        {{"reason", static_cast<int>(
                        RejectReason::kNotEnoughEnergy)},
         {"message", "能量不足"},
         {"seq", 2}},
        2);

    Check(WaitUntil(host, client, [&]
                    { return client.LastError() == "能量不足"; }),
          "ACTION_REJECTED received");

    Check(client.state().seq == 2,
          "Rejected action does not change sequence");

    // 8. 下一份合法快照覆盖旧状态。
    GameState next = updated;
    next.seq = 3;
    next.round = 2;
    next.players[1].energy = 3;

    SendState(host, next);

    Check(WaitUntil(host, client, [&]
                    { return client.state().seq == 3; }),
          "New valid snapshot accepted");

    Check(client.LastError().empty(),
          "Successful snapshot clears previous error");

    // 9. 非法战斗结果。
    SendMessage(
        host,
        MessageType::kGameOver,
        {{"result", 999}});

    Check(WaitUntil(host, client, [&]
                    { return client.LastError() == "无效的战斗结果"; }),
          "Invalid battle result rejected");

    Check(client.room().phase == RoomPhase::kInBattle,
          "Invalid result preserves battle phase");

    // 10. 发送最终战斗快照。
    GameState finished = next;

    finished.seq = 4;
    finished.phase = Phase::kBattleEnd;
    finished.result = BattleResult::kVictory;
    finished.active_player = kNoPlayer;
    finished.enemies[0].hp = 0;

    SendState(host, finished);

    Check(WaitUntil(host, client, [&]
                    { return client.state().seq == 4; }),
          "Final battle snapshot received");

    Check(client.room().phase == RoomPhase::kResult,
          "Client enters result phase");

    Check(client.state().result ==
              BattleResult::kVictory,
          "Victory result synchronized");

    // 11. 正常 GAME_OVER 消息。
    SendMessage(
        host,
        MessageType::kGameOver,
        {{"result",
          static_cast<int>(BattleResult::kVictory)}});

    Check(FlushMessages(host, client, 1003, last_pong) &&
              client.state().result == BattleResult::kVictory &&
              client.room().phase == RoomPhase::kResult,
          "GAME_OVER preserves final result");

    // 12. 结算后发送更高版本的非结束快照。
    GameState unexpected = next;
    unexpected.seq = 5;

    SendState(host, unexpected);

    Check(FlushMessages(host, client, 1004, last_pong) &&
              client.room().phase == RoomPhase::kResult &&
              client.state().seq == 4,
          "Finished battle cannot return to active phase");

    // 13. 主机断线。
    host.Close();

    Check(WaitUntil(host, client, [&]
                    { return client.room().phase == RoomPhase::kClosed; }),
          "Client detects host disconnection");

    Check(!client.IsConnected(),
          "Client connection flag cleared");

    client.CloseRoom();

    Check(client.room().players.empty(),
          "Client room cleared");

    std::cout << "\n========================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "========================\n";

    return failed == 0 ? 0 : 1;
}
