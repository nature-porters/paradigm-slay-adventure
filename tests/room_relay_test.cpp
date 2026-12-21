
#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <thread>

#include "network/RoomManager.h"
#include "network/GameStateCodec.h"
#include "cards/Character.h"
#include "cards/CardManager.h"
#include <filesystem>

using namespace ccg;

constexpr const char* kRelayIp = "127.0.0.1";
constexpr uint16_t kRelayPort = 39090;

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
    RoomManager& host,
    RoomManager& client,
    const std::function<bool()>& condition,
    int timeout_ms = 3000)
{

    auto deadline =
        std::chrono::steady_clock::now() +
        std::chrono::milliseconds(timeout_ms);

    while (std::chrono::steady_clock::now() < deadline)
    {
        host.Tick();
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

RoomPlayer GetPlayer(const RoomManager& manager, int id)
{
    for (const auto& player : manager.room().players)
    {
        if (player.id == id)
        {
            return player;
        }
    }

    return RoomPlayer{};
}

bool SameRoom(const RoomManager& host,
    const RoomManager& client)
{

    const auto& a = host.room();
    const auto& b = client.room();

    if (a.code != b.code ||
        a.phase != b.phase ||
        a.players.size() != b.players.size())
    {
        return false;
    }

    for (const auto& p : a.players)
    {
        auto q = GetPlayer(client, p.id);

        if (p.id != q.id ||
            p.nickname != q.nickname ||
            p.character != q.character ||
            p.ready != q.ready ||
            p.connected != q.connected)
        {
            return false;
        }
    }

    return true;
}

bool SameBattleState(
    const RoomManager& host,
    const RoomManager& client)
{
    return GameStateCodec::Encode(host.state()) ==
        GameStateCodec::Encode(client.state());
}

bool TryPlayOneCard(RoomManager& manager)
{
    // 复制快照，避免出牌后原有引用失效。
    const GameState snapshot = manager.state();

    for (const auto& player : snapshot.players)
    {
        if (player.player_id != manager.LocalPlayer())
        {
            continue;
        }

        for (const auto& card : player.hand)
        {
            if (card.cost > player.energy)
            {
                continue;
            }

            for (const auto& enemy : snapshot.enemies)
            {
                if (enemy.hp <= 0)
                {
                    continue;
                }

                manager.SubmitPlayCard(
                    card.instance_id,
                    enemy.enemy_id,
                    kNoPlayer
                );

                if (manager.state().seq != snapshot.seq)
                {
                    return true;
                }
            }
        }
    }

    return false;
}

bool TryClientPlayOneCard(
    RoomManager& host,
    RoomManager& client)
{
    const GameState snapshot = client.state();

    for (const auto& player : snapshot.players)
    {
        if (player.player_id != client.LocalPlayer())
        {
            continue;
        }

        for (const auto& card : player.hand)
        {
            if (card.cost > player.energy)
            {
                continue;
            }

            for (const auto& enemy : snapshot.enemies)
            {
                if (enemy.hp <= 0)
                {
                    continue;
                }

                client.SubmitPlayCard(
                    card.instance_id,
                    enemy.enemy_id,
                    kNoPlayer
                );

                bool received = WaitUntil(
                    host, client, [&]
                    {
                        return client.state().seq >
                            snapshot.seq ||
                            !client.LastError().empty();
                    },
                    1000
                );

                if (!received)
                {
                    return false;
                }

                if (client.state().seq > snapshot.seq)
                {
                    return SameBattleState(host, client);
                }
            }
        }
    }

    return false;
}

int main()
{
    // 定位项目根目录，确保能够加载 Resources。
    namespace fs = std::filesystem;

    fs::path root = fs::current_path();

    while (!fs::exists(root / "Resources/data/characters.json"))
    {
        if (root == root.parent_path())
        {
            std::cout << "[FAIL] Cannot locate Resources\n";
            return 1;
        }

        root = root.parent_path();
    }

    fs::current_path(root);

    std::string error;

    CharacterDatabase characters;
    CardManager cards;

    if (!characters.LoadFromJson(
        "Resources/data/characters.json", &error))
    {
        std::cout << "[FAIL] " << error << '\n';
        return 1;
    }

    if (!cards.LoadFromJson(
        "Resources/data/cards.json", &error))
    {
        std::cout << "[FAIL] " << error << '\n';
        return 1;
    }

    cards.SetCharacterDatabase(&characters);

    for (const auto& id : characters.ids())
    {
        if (!cards.ValidateCharacterCards(id, &error))
        {
            std::cout << "[FAIL] " << error << '\n';
            return 1;
        }
    }

    RoomManager host;
    RoomManager client;

    // 1. 创建房间
    bool created = host.CreateRelayRoom(
        kRelayIp,
        kRelayPort,
        "Host",
        &error
    );

    Check(created, "Create room");

    if (!created)
    {
        std::cout << error << '\n';
        return 1;
    }

    Check(host.IsRelayMode(),
        "Host uses relay mode");

    bool room_created = WaitUntil(
        host, client, [&]
        {
            return host.GetRelayState() ==
                NetworkManager::RelayState::kWaitingForGuest &&
                host.room().code.size() == 6 &&
                host.room().code.find_first_not_of("0123456789") ==
                std::string::npos;
        },
        12000
    );

    Check(room_created,
        "Server assigns six-digit room code");

    if (!room_created)
    {
        std::cout << host.LastError() << '\n';
        return 1;
    }

    Check(!host.IsConnected(),
        "Host waits for guest without false connection");

    Check(host.LastError().empty(),
        "Waiting for guest is not an error");

    Check(host.LocalPort() == 0,
        "Relay host requires no local listening port");

    Check(host.IsHost() && host.LocalPlayer() == 0,
        "Host identity");

    Check(host.room().phase == RoomPhase::kLobby,
        "Initial lobby phase");

    Check(host.room().players.size() == 1,
        "Initial room contains one player");

    Check(!host.CanStartGame(),
        "Cannot start with one player");

    std::cout << "Room code: "
        << host.room().code << '\n';

    std::cout << "Relay server: "
        << kRelayIp << ':'
        << kRelayPort << '\n';

    // 2. 客机加入
    bool joined = client.JoinRelayRoom(
        kRelayIp,
        kRelayPort,
        host.room().code,
        "Client",
        &error
    );

    Check(joined, "Client joins room");

    if (!joined)
    {
        std::cout << error << '\n';
        return 1;
    }

    bool paired = WaitUntil(
        host, client, [&]
        {
            return host.IsConnected() &&
                client.IsConnected() &&
                host.room().players.size() == 2 &&
                client.room().players.size() == 2;
        },
        12000
    );

    Check(paired,
        "Both players join through relay");

    if (!paired)
    {
        std::cout << "Host error: "
            << host.LastError() << '\n';

        std::cout << "Client error: "
            << client.LastError() << '\n';

        return 1;
    }

    Check(client.IsRelayMode(),
        "Client uses relay mode");

    Check(
        host.GetRelayState() ==
        NetworkManager::RelayState::kConnected &&
        client.GetRelayState() ==
        NetworkManager::RelayState::kConnected,
        "Both relay connections established"
    );

    Check(host.room().code == client.room().code,
        "Server room code synchronized");

    Check(!client.IsHost() && client.LocalPlayer() == 1,
        "Client identity");

    Check(SameRoom(host, client),
        "Initial room synchronization");

    Check(GetPlayer(host, 0).nickname == "Host" &&
        GetPlayer(host, 1).nickname == "Client",
        "Player nicknames");

    // 3. 未选择角色时不能准备
    host.SetReady(true);

    Check(!GetPlayer(host, 0).ready,
        "Host cannot ready without character");

    client.SetReady(true);

    Check(WaitUntil(host, client, [&]
        { return client.LastError() == "请先选择角色"; }) &&
        !GetPlayer(host, 1).ready,
        "Client cannot ready without character");

    // 4. 主机选择铁壁
    host.SetCharacter("ironwall");

    Check(WaitUntil(host, client, [&]
        { return GetPlayer(client, 0).character ==
        "ironwall"; }),
        "Host character synchronized");

    // 5. 客机尝试选择重复角色
    client.SetCharacter("ironwall");

    Check(WaitUntil(host, client, [&]
        { return client.LastError() ==
        "该角色已被队友选择"; }) &&
        GetPlayer(host, 1).character.empty(),
        "Duplicate character rejected");

    // 6. 客机选择毒刃
    client.SetCharacter("poisonblade");

    Check(WaitUntil(host, client, [&]
        { return GetPlayer(host, 1).character ==
        "poisonblade" &&
        GetPlayer(client, 1).character ==
        "poisonblade"; }),
        "Client character synchronized");

    Check(SameRoom(host, client),
        "Room synchronized after character selection");

    // 7. 非法角色检查
    host.SetCharacter("invalid_character");

    Check(GetPlayer(host, 0).character == "ironwall" &&
        host.LastError() == "无效的角色",
        "Invalid character rejected");

    // 8. 主机准备
    host.SetReady(true);

    Check(WaitUntil(host, client, [&]
        { return GetPlayer(client, 0).ready; }),
        "Host ready synchronized");

    Check(!host.CanStartGame(),
        "Cannot start when only one player is ready");

    // 9. 客机准备
    client.SetReady(true);

    Check(WaitUntil(host, client, [&]
        { return GetPlayer(host, 1).ready &&
        GetPlayer(client, 1).ready; }),
        "Client ready synchronized");

    Check(host.CanStartGame(),
        "Host can start when both players are ready");

    Check(!client.CanStartGame(),
        "Client cannot start game");

    // 10. 客机尝试开始游戏
    client.StartGame();

    Check(client.LastError() ==
        "只有房主可以开始游戏" &&
        client.room().phase == RoomPhase::kLobby,
        "Unauthorized start rejected");

    // 11. 客机取消准备
    client.SetReady(false);

    Check(WaitUntil(host, client, [&]
        { return !GetPlayer(host, 1).ready &&
        !GetPlayer(client, 1).ready; }),
        "Cancel ready synchronized");

    Check(!host.CanStartGame(),
        "Cannot start after cancel ready");

    // 12. 客机重新准备
    client.SetReady(true);

    Check(WaitUntil(host, client, [&]
        { return host.CanStartGame() &&
        SameRoom(host, client); }),
        "Ready again and room synchronized");

    // 13. 未配置数据库时不能开启战斗
    host.StartGame();

    Check(host.LastError() ==
        "联机战斗数据库尚未初始化" &&
        host.room().phase == RoomPhase::kLobby,
        "Cannot start battle without databases");

    // 13.1 注入真实游戏数据库
    host.ConfigureBattle(&characters, &cards);

    // 13.2 开启真实双人战斗
    host.StartGame();

    Check(
        host.room().phase == RoomPhase::kInBattle,
        "Host starts real co-op battle"
    );

    if (host.room().phase != RoomPhase::kInBattle)
    {
        std::cout << host.LastError() << '\n';
        return 1;
    }

    // 13.3 等待客机收到初始战斗快照
    Check(
        WaitUntil(host, client, [&]
            {
                return client.room().phase ==
                    RoomPhase::kInBattle &&
                    client.state().players.size() == 2 &&
                    !client.state().enemies.empty() &&
                    GameStateCodec::Encode(host.state()) ==
                    GameStateCodec::Encode(client.state());
            }),
        "Initial battle state synchronized"
    );

    // 13.4 检查真实战斗配置
    Check(
        host.state().players.size() == 2,
        "Battle contains two players"
    );

    Check(
        !host.state().enemies.empty(),
        "Battle contains enemies"
    );

    Check(
        host.state().result == BattleResult::kNone,
        "Battle starts without result"
    );

    Check(
        host.state().phase == Phase::kPlayerTurn,
        "Battle enters player turn"
    );

    // 13.5 检查双方初始行动权限
    Check(
        host.CanAct() && !client.CanAct(),
        "Only host can act on first turn"
    );

    // 13.6 检查房间阶段同步
    Check(
        SameRoom(host, client),
        "Battle room phase synchronized"
    );

    // 13.7 房主出牌
    uint32_t before_host_play = host.state().seq;

    Check(
        TryPlayOneCard(host),
        "Host plays a real card"
    );

    Check(
        WaitUntil(host, client, [&]
            {
                return host.state().seq > before_host_play &&
                    SameBattleState(host, client);
            }),
        "Host card result synchronized"
    );

    // 13.8 非当前玩家不能行动
    Check(
        host.CanAct() && !client.CanAct(),
        "Client cannot act during host turn"
    );

    uint32_t before_invalid = host.state().seq;

    client.SubmitEndTurn();

    Check(
        client.LastError() == "当前不能结束回合" &&
        host.state().seq == before_invalid,
        "Client cannot end host turn"
    );

    // 13.9 房主结束回合
    host.SubmitEndTurn();

    Check(
        WaitUntil(host, client, [&]
            {
                return !host.CanAct() &&
                    client.CanAct() &&
                    SameBattleState(host, client);
            }),
        "Turn switches from host to client"
    );

    // 13.9.1 客机真实出牌
    uint32_t before_client_play = client.state().seq;

    Check(
        TryClientPlayOneCard(host, client),
        "Client plays a real card"
    );

    Check(
        host.state().seq > before_client_play &&
        SameBattleState(host, client),
        "Client card result synchronized"
    );

    // 13.10 客机结束回合
    uint32_t before_client_end = host.state().seq;

    client.SubmitEndTurn();

    Check(
        WaitUntil(host, client, [&]
            {
                return host.state().seq > before_client_end &&
                    SameBattleState(host, client);
            }),
        "Client end turn synchronized"
    );

    Check(
        host.CanAct() && !client.CanAct(),
        "Next round returns to host"
    );

    // 13.11 持续战斗，直到产生胜负结果
    bool battle_sync_ok = true;

    for (int step = 0; step < 300; ++step)
    {
        if (host.state().result != BattleResult::kNone)
        {
            break;
        }

        const uint32_t before_seq = host.state().seq;

        if (host.CanAct())
        {
            if (!TryPlayOneCard(host))
            {
                host.SubmitEndTurn();
            }
        }
        else if (client.CanAct())
        {
            if (!TryClientPlayOneCard(host, client))
            {
                client.SubmitEndTurn();
            }
        }
        else
        {
            battle_sync_ok = false;
            break;
        }

        if (!WaitUntil(host, client, [&]
            {
                return host.state().seq > before_seq &&
                    SameBattleState(host, client);
            }))
        {
            battle_sync_ok = false;
            break;
        }
    }

    Check(
        battle_sync_ok,
        "Battle states remain synchronized"
    );

    // 13.12 验证战斗确实结束
    Check(
        host.state().result != BattleResult::kNone,
        "Co-op battle reaches a result"
    );

    // 13.13 验证最终结果同步
    Check(
        WaitUntil(host, client, [&]
            {
                return host.room().phase == RoomPhase::kResult &&
                    client.room().phase == RoomPhase::kResult &&
                    host.state().result != BattleResult::kNone &&
                    SameBattleState(host, client) &&
                    SameRoom(host, client);
            }),
        "Final battle result synchronized"
    );

    // 13.14 战斗结束后双方均不能继续操作
    Check(
        !host.CanAct() && !client.CanAct(),
        "No actions allowed after battle ends"
    );

    // 13.15 验证战斗结束后的操作不会改变状态
    const std::string final_state =
        GameStateCodec::Encode(host.state());

    host.SubmitEndTurn();
    client.SubmitEndTurn();

    host.Tick();
    client.Tick();

    Check(
        GameStateCodec::Encode(host.state()) == final_state &&
        SameBattleState(host, client),
        "Finished battle state remains unchanged"
    );

    std::cout << "Battle result: "
        << static_cast<int>(host.state().result)
        << '\n';

    // 14. 客机退出
    client.CloseRoom();

    Check(client.room().phase == RoomPhase::kClosed,
        "Client closes room");

    Check(WaitUntil(host, client, [&]
        { return host.room().phase == RoomPhase::kClosed; }),
        "Host detects client disconnection");

    Check(!GetPlayer(host, 0).ready &&
        !GetPlayer(host, 1).ready &&
        !GetPlayer(host, 1).connected,
        "Disconnected room state reset");

    // 15. 主机关闭房间
    host.CloseRoom();

    Check(host.room().players.empty() &&
        host.room().phase == RoomPhase::kClosed,
        "Host closes and clears room");


    // 16. 重新创建中继房间
    bool recreated = host.CreateRelayRoom(
        kRelayIp,
        kRelayPort,
        "Host",
        &error
    );

    Check(recreated,
        "Create relay room again after closing");

    bool recreated_ready = WaitUntil(
        host, client, [&]
        {
            return host.GetRelayState() ==
                NetworkManager::RelayState::kWaitingForGuest &&
                host.room().code.size() == 6;
        },
        12000
    );

    Check(recreated_ready,
        "New relay room receives server code");

    if (!recreated_ready)
    {
        std::cout << host.LastError() << '\n';
        return 1;
    }

    // 17. 等待客机时更换角色
    host.SetCharacter("ironwall");
    host.SetReady(true);
    host.SetCharacter("poisonblade");

    Check(
        GetPlayer(host, 0).character == "poisonblade" &&
        !GetPlayer(host, 0).ready,
        "Changing character cancels ready"
    );

    // 18. 主动取消等待
    const std::string closed_code = host.room().code;

    auto cancel_start = std::chrono::steady_clock::now();

    host.CloseRoom();

    auto cancel_elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - cancel_start
        ).count();

    Check(cancel_elapsed < 2000,
        "Cancel relay waiting without blocking");

    Check(
        host.room().phase == RoomPhase::kClosed &&
        host.room().players.empty() &&
        host.room().code.empty() &&
        !host.IsRelayMode() &&
        host.GetRelayState() ==
        NetworkManager::RelayState::kIdle,
        "Cancel clears relay room state"
    );

    // 等待服务器完成已取消房间的清理。
    std::this_thread::sleep_for(
        std::chrono::milliseconds(500));

    // 19. 尝试加入已经关闭的房间
    bool stale_join = client.JoinRelayRoom(
        kRelayIp,
        kRelayPort,
        closed_code,
        "Client",
        &error
    );

    Check(stale_join,
        "Start asynchronous join for closed room");

    Check(
        WaitUntil(host, client, [&]
            {
                return client.GetRelayState() ==
                    NetworkManager::RelayState::kFailed &&
                    client.room().phase == RoomPhase::kClosed;
            },
            12000
        ),
        "Closed room code rejected by server"
    );

    Check(
        !client.IsConnected() &&
        !client.LastError().empty(),
        "Failed join reports an error"
    );

    client.CloseRoom();

    // 20. 非法房间号及昵称检查
    Check(
        !client.JoinRelayRoom(
            kRelayIp, kRelayPort,
            "abc123", "Client", &error),
        "Invalid room code rejected"
    );

    Check(
        !client.JoinRelayRoom(
            kRelayIp, kRelayPort,
            "12345", "Client", &error),
        "Short room code rejected"
    );

    Check(
        !host.CreateRelayRoom(
            kRelayIp, kRelayPort, "", &error),
        "Empty nickname rejected"
    );

    Check(
        !host.CreateRelayRoom(
            kRelayIp, kRelayPort, "   ", &error),
        "Blank nickname rejected"
    );

    // 21. 再次建立连接
    bool second_created = host.CreateRelayRoom(
        kRelayIp,
        kRelayPort,
        "Host",
        &error
    );

    Check(second_created,
        "Host can create room after cancellation");

    bool second_ready = WaitUntil(
        host, client, [&]
        {
            return host.GetRelayState() ==
                NetworkManager::RelayState::kWaitingForGuest &&
                host.room().code.size() == 6;
        },
        12000
    );

    Check(second_ready,
        "Second relay room is ready");

    if (!second_ready)
    {
        std::cout << host.LastError() << '\n';
        return 1;
    }

    bool second_joined = client.JoinRelayRoom(
        kRelayIp,
        kRelayPort,
        host.room().code,
        "Client",
        &error
    );

    Check(second_joined,
        "Client can join again after failed join");

    bool second_paired = WaitUntil(
        host, client, [&]
        {
            return host.IsConnected() &&
                client.IsConnected() &&
                host.room().players.size() == 2 &&
                client.room().players.size() == 2 &&
                SameRoom(host, client);
        },
        12000
    );

    Check(second_paired,
        "Second relay room synchronized");

    if (!second_paired)
    {
        std::cout << host.LastError() << '\n';
        std::cout << client.LastError() << '\n';
        return 1;
    }

    // 22. 房主在大厅中断开
    host.CloseRoom();

    Check(
        WaitUntil(host, client, [&]
            {
                return client.room().phase ==
                    RoomPhase::kClosed;
            },
            12000
        ),
        "Client detects host disconnection in lobby"
    );

    Check(
        !client.IsConnected() &&
        !client.LastError().empty(),
        "Host disconnection reports an error"
    );

    Check(
        !GetPlayer(client, 0).connected &&
        !GetPlayer(client, 1).connected &&
        !GetPlayer(client, 0).ready &&
        !GetPlayer(client, 1).ready,
        "Disconnected lobby players reset"
    );

    client.CloseRoom();

    Check(
        client.room().players.empty() &&
        client.room().code.empty() &&
        !client.IsRelayMode() &&
        client.GetRelayState() ==
        NetworkManager::RelayState::kIdle,
        "Client clears relay state after closing"
    );

    std::cout << "\n========================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "========================\n";

    return failed == 0 ? 0 : 1;
}