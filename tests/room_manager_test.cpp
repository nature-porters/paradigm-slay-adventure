
#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <thread>

#include "network/RoomManager.h"

using namespace ccg;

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
    RoomManager &host,
    RoomManager &client,
    const std::function<bool()> &condition,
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

RoomPlayer GetPlayer(const RoomManager &manager, int id)
{
    for (const auto &player : manager.room().players)
    {
        if (player.id == id)
        {
            return player;
        }
    }

    return RoomPlayer{};
}

bool SameRoom(const RoomManager &host,
              const RoomManager &client)
{

    const auto &a = host.room();
    const auto &b = client.room();

    if (a.code != b.code ||
        a.phase != b.phase ||
        a.players.size() != b.players.size())
    {
        return false;
    }

    for (const auto &p : a.players)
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

int main()
{
    RoomManager host;
    RoomManager client;

    std::string error;

    // 1. 创建房间
    bool created = host.CreateRoom("Host", &error);

    Check(created, "Create room");

    if (!created)
    {
        std::cout << error << '\n';
        return 1;
    }

    Check(host.room().code.size() == 6 &&
              host.room().code.find_first_not_of("0123456789") ==
                  std::string::npos,
          "Six-digit room code");

    Check(host.LocalPort() != 0,
          "Valid listening port");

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

    std::cout << "Listening port: "
              << host.LocalPort() << '\n';

    // 2. 客机加入
    bool joined = client.JoinRoom(
        "127.0.0.1",
        host.LocalPort(),
        "Client",
        &error);

    Check(joined, "Client joins room");

    if (!joined)
    {
        std::cout << error << '\n';
        return 1;
    }

    Check(WaitUntil(host, client, [&]
                    { return host.room().players.size() == 2 &&
                             client.room().players.size() == 2; }),
          "Both players appear in room");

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

    // 13. 战斗模块尚未接入
    host.StartGame();

    Check(host.LastError() ==
                  "联机战斗模块尚未接入" &&
              host.room().phase == RoomPhase::kLobby,
          "No fake battle before battle integration");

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

    // 16. 单人房间更换角色
    bool recreated = host.CreateRoom("Host", &error);

    Check(recreated, "Create room again after closing");

    host.SetCharacter("ironwall");
    host.SetReady(true);
    host.SetCharacter("poisonblade");

    Check(GetPlayer(host, 0).character == "poisonblade" &&
              !GetPlayer(host, 0).ready,
          "Changing character cancels ready");

    host.CloseRoom();

    // 17. 非法昵称检查
    Check(!host.CreateRoom("", &error),
          "Empty nickname rejected");

    Check(!host.CreateRoom("   ", &error),
          "Blank nickname rejected");

    std::cout << "\n========================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "========================\n";

    return failed == 0 ? 0 : 1;
}
