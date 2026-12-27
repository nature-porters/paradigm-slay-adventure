#include "network/CoopRunStateCodec.h"
#include <vector>
#include "scenes/CoopFlow.h"
#include <algorithm>
#include "network/BattleEventCodec.h"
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
#include <fstream>
#include <stdexcept>

using namespace ccg;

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

bool SameBattleEvents(
    const std::vector<BattleEvent>& host_events,
    const std::vector<BattleEvent>& client_events)
{
    if (host_events.size() != client_events.size())
    {
        return false;
    }

    for (size_t i = 0; i < host_events.size(); ++i)
    {
        if (BattleEventCodec::Encode(host_events[i]) !=
            BattleEventCodec::Encode(client_events[i]))
        {
            return false;
        }
    }

    return true;
}

bool StrictlyIncreasingEvents(
    const std::vector<BattleEvent>& events)
{
    if (events.empty())
    {
        return false;
    }

    uint32_t previous = 0;

    for (const auto& event : events)
    {
        if (event.seq <= previous)
        {
            return false;
        }

        previous = event.seq;
    }

    return true;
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

// The real chapter has no event. Use a private map for this test only.
namespace {
namespace fs = std::filesystem;

struct TestChapter {
    fs::path original = fs::current_path();
    fs::path temp = fs::temp_directory_path() /
        ("coop_nodes_" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    bool owned = false;

    void Install() {
        owned = fs::create_directory(temp);
        if (!owned) throw std::runtime_error("Temporary directory already exists");
        const auto data = temp / "Resources/data";
        fs::create_directories(data / "maps");
        for (const auto& item : fs::directory_iterator(original / "Resources/data")) {
            if (item.is_regular_file() && item.path().extension() == ".json")
                fs::copy_file(item.path(), data / item.path().filename());
        }
        std::ofstream map(data / "maps/chapter1.json");
        map << R"({"id":"chapter1","rows":7,"start_node":0,"nodes":[
          {"id":0,"row":0,"type":"battle","encounter":"encounter_slime","next":[1]},
          {"id":1,"row":1,"type":"event","next":[2]},
          {"id":2,"row":2,"type":"rest","next":[3]},
          {"id":3,"row":3,"type":"treasure","next":[4]},
          {"id":4,"row":4,"type":"event","next":[5]},
          {"id":5,"row":5,"type":"rest","next":[6]},
          {"id":6,"row":6,"type":"boss","encounter":"encounter_slime_boss","next":[]}
        ]})";
        map.close();
        if (!map) throw std::runtime_error("Cannot write temporary chapter");
        fs::current_path(temp);
    }

    ~TestChapter() {
        std::error_code ec;
        fs::current_path(original, ec);
        if (owned && !ec) fs::remove_all(temp, ec);
    }
};

bool TestCoopNodes(CharacterDatabase& characters, CardManager& cards)
{
    TestChapter chapter;
    chapter.Install();
    RoomManager host, guest;
    std::string error;
    if (!host.CreateRoom("Host", &error) ||
        !guest.JoinRoom("127.0.0.1", host.LocalPort(), "Guest", &error) ||
        !WaitUntil(host, guest, [&] {
            return host.room().players.size() == 2 && guest.room().players.size() == 2;
        })) return false;
    host.SetCharacter("ironwall");
    guest.SetCharacter("poisonblade");
    if (!WaitUntil(host, guest, [&] {
        return GetPlayer(host, 1).character == "poisonblade" &&
               GetPlayer(guest, 0).character == "ironwall";
    })) return false;
    host.SetReady(true);
    guest.SetReady(true);
    if (!WaitUntil(host, guest, [&] { return host.CanStartGame(); })) return false;
    host.ConfigureBattle(&characters, &cards);
    host.StartGame();
    if (!WaitUntil(host, guest, [&] { return host.CanAct() && SameBattleState(host, guest); }))
        return false;

    for (int n = 0; n < 300 && host.state().result == BattleResult::kNone; ++n) {
        const auto seq = host.state().seq;
        if (host.CanAct()) {
            if (!TryPlayOneCard(host)) host.SubmitEndTurn();
        } else if (guest.CanAct()) {
            if (!TryClientPlayOneCard(host, guest)) guest.SubmitEndTurn();
        } else return false;
        if (!WaitUntil(host, guest, [&] {
            return host.state().seq > seq && SameBattleState(host, guest);
        })) return false;
    }
    auto synced = [&](CoopRunPhase phase) {
        return WaitUntil(host, guest, [&] {
            return host.coop_state().phase == phase &&
                CoopRunStateCodec::Encode(host.coop_state()) ==
                CoopRunStateCodec::Encode(guest.coop_state());
        });
    };
    if (!synced(CoopRunPhase::kReward) || !guest.SubmitSkipReward() ||
        !host.SubmitSkipReward() || !synced(CoopRunPhase::kMap)) return false;

    const auto epoch = host.coop_state().battle_epoch;
    for (int id = 1; id <= 5; ++id) {
        const auto before = host.coop_state();
        const bool event = id == 1 || id == 4;
        const int choice = event ? (id == 1 ? 0 : 1) : -1;
        const auto phase = event ? CoopRunPhase::kEvent :
            (id == 3 ? CoopRunPhase::kTreasure : CoopRunPhase::kRest);
        if (!host.SubmitSelectNode(id) || !synced(phase)) return false;
        Check(CoopDestination(guest.room().phase, guest.coop_state(), guest.state()) ==
              CoopScreen::Adventure, "UI shows pending noncombat node");
        const auto rev = host.coop_state().revision;
        Check(host.CanResolveNode() && !guest.CanResolveNode() &&
              !guest.SubmitResolveNode(rev, choice), "Only host can confirm a node");
        Check(!host.CanSelectNode() && !host.SubmitSelectNode(id + 1) &&
              guest.coop_state().map.reachable.empty(), "Pending node blocks movement");
        Check(!host.SubmitResolveNode(rev - 1, choice) &&
              !host.SubmitResolveNode(rev, event ? 2 : 0) &&
              host.coop_state().revision == rev, "Reject stale or invalid confirmation");
        if (!host.SubmitResolveNode(rev, choice) || !synced(CoopRunPhase::kMap))
            return false;
        const auto& after = guest.coop_state();
        Check(!host.SubmitResolveNode(rev, choice) && !host.CanResolveNode() &&
              after.revision == before.revision + 2 &&
              after.battle_epoch == epoch && after.map.floor == id &&
              after.map.reachable == std::vector<int>{id + 1} &&
              after.event_choice == choice, "Resolve once and synchronize route and choice");
        for (int i = 0; i < 2; ++i) {
            const auto& a = before.players[i];
            const auto& b = after.players[i];
            const bool granted = id == 1 || id == 3;
            int hp = a.hp;
            if (id == 1) hp = (std::max)(1, a.hp - 10);
            if (phase == CoopRunPhase::kRest)
                hp = (std::min)(a.max_hp, a.hp + (a.max_hp * 30 + 99) / 100);
            Check(hp == b.hp && b.deck == a.deck && a.gold == b.gold,
                  "Node HP and unchanged deck and gold, node " + std::to_string(id));
            Check(granted ? (b.relics.size() == a.relics.size() + 1 &&
                    std::equal(a.relics.begin(), a.relics.end(), b.relics.begin()) &&
                    std::find(a.relics.begin(), a.relics.end(), b.relics.back()) ==
                        a.relics.end()) : a.relics == b.relics,
                  "Node relic outcome, node " + std::to_string(id));
        }
    }
    const auto carried = host.coop_state().players;
    if (!host.SubmitSelectNode(6) || !synced(CoopRunPhase::kBattle) ||
        !WaitUntil(host, guest, [&] { return SameBattleState(host, guest); }))
        return false;
    Check(guest.coop_state().battle_epoch == epoch + 1 &&
          guest.state().players.size() == 2, "Only combat increments the epoch");
    for (const auto& player : guest.state().players) {
        std::vector<RelicDefId> equipped;
        for (const auto& relic : player.relics) equipped.push_back(relic.def_id);
        Check(equipped == carried.at(player.player_id).relics &&
              player.hp == carried.at(player.player_id).hp,
              "Carry recovered HP and granted relics into boss fight");
    }
    return true;
}
} // namespace

static CoopScreen ScreenOf(const RoomManager& room)
{
    return CoopDestination(room.room().phase, room.coop_state(), room.state());
}

int main()
{
    {
        RoomManager host, guest;
        std::string error;
        Check(!guest.BeginDirectJoin("invalid", 1234, "Guest", &error) &&
              !guest.IsConnecting() && !error.empty(), "Reject invalid IPv4");
        if (!host.CreateRoom("Host", &error)) return 1;
        const auto port = host.LocalPort();
        Check(guest.BeginDirectJoin("127.0.0.1", port, "Guest", &error) &&
              guest.IsConnecting(), "Direct join awaits Tick");
        Check(!guest.BeginDirectJoin("127.0.0.1", port, "Guest", &error),
              "Ignore duplicate direct join");
        guest.CloseRoom();
        host.CloseRoom();
        guest.Tick();
        Check(!guest.IsConnecting() && !guest.IsConnected() &&
              guest.room().phase == RoomPhase::kClosed, "Cancel pending join");
        const bool started = guest.BeginDirectJoin("127.0.0.1", port, "Guest", &error);
        Check((!started && !error.empty()) ||
              (started && WaitUntil(host, guest, [&] {
                  return !guest.IsConnecting() && !guest.LastError().empty();
              })), "Closed port reports failure");
        Check(host.CreateRoom("Host", &error) &&
              guest.BeginDirectJoin("127.0.0.1", host.LocalPort(), "Guest", &error) &&
              WaitUntil(host, guest, [&] {
                  return !guest.IsConnecting() && guest.LastError().empty() &&
                         host.room().players.size() == 2 && SameRoom(host, guest);
              }), "Retry after failure and receive room state");
    }
    {
        CoopRunState run;
        run.active = true;
        run.battle_epoch = 2;
        run.phase = CoopRunPhase::kBattle;
        GameState battle;
        Check(CoopDestination(RoomPhase::kInBattle, run, battle) == CoopScreen::Wait,
              "UI waits for new battle data");
        run.phase = CoopRunPhase::kReward;
        Check(CoopDestination(RoomPhase::kResult, run, battle) == CoopScreen::Wait,
              "UI waits for final battle state");
        Check(CoopDestination(RoomPhase::kClosed, run, battle) == CoopScreen::Disconnected,
              "UI detects disconnect during rewards");
        run.finished = true;
        run.phase = CoopRunPhase::kFinished;
        battle.result = BattleResult::kDefeat;
        Check(CoopDestination(RoomPhase::kResult, run, battle) == CoopScreen::Result,
              "UI shows defeat");
        run.victory = true;
        battle.result = BattleResult::kVictory;
        Check(CoopDestination(RoomPhase::kClosed, run, battle) == CoopScreen::Result,
              "Final victory survives peer closing");
    }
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
    bool created = host.CreateLanRoom("Host", &error);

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

    // 2. Discover the room and join using the advertised endpoint.
    Check(host.IsLanHosting(), "Host advertises LAN room");
    Check(!host.IsConnected(), "Host waits for client");
    if (!client.StartLanSearch(&error))
    {
        std::cout << "[FAIL] " << error << '\n';
        return 1;
    }
    Check(client.IsLanSearching(), "Client starts LAN search");

    LanRoomInfo discovered;
    const bool found = WaitUntil(host, client, [&] {
        for (const auto& room : client.GetLanRooms())
        {
            if (room.room_code == host.room().code &&
                room.port == host.LocalPort())
            {
                discovered = room;
                return true;
            }
        }
        return false;
        }, 5000);
    Check(found, "Discover LAN room automatically");
    if (!found) return 1;
    Check(discovered.host_name == "Host", "Discovered host name");
    Check(!discovered.ip.empty(), "Discovered host IP");
    Check(discovered.player_count == 1 && discovered.max_players == 2,
        "Discovered room capacity");
    std::cout << "Discovered endpoint: " << discovered.ip
        << ':' << discovered.port << '\n';

    // Independent observer verifies that occupied rooms expire.
    LanDiscovery observer;
    if (!observer.StartSearch(&error))
    {
        std::cout << "[FAIL] " << error << '\n';
        return 1;
    }
    auto observer_sees_room = [&] {
        for (const auto& room : observer.GetRooms())
        {
            if (room.room_code == discovered.room_code &&
                room.port == discovered.port) return true;
        }
        return false;
        };
    Check(WaitUntil(host, client, observer_sees_room, 5000),
        "Independent observer discovers room");

    bool joined = client.JoinLanRoom(discovered, "Client", &error);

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

    Check(!client.IsLanSearching(), "Joining stops client discovery");
    Check(!host.IsLanHosting(), "Occupied room stops advertising");
    Check(WaitUntil(host, client, [&] { return !observer_sees_room(); }, 7000),
        "Occupied room expires from discovery list");
    observer.Stop();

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

    // 13.3.1 检查双人冒险状态同步

    Check(
        host.HasCoopRun(),
        "Host has cooperative adventure"
    );

    Check(
        WaitUntil(host, client, [&]
            {
                return client.HasCoopRun();
            }),
        "Client receives cooperative adventure"
    );

    Check(
        host.coop_state().phase ==
        CoopRunPhase::kBattle &&
        client.coop_state().phase ==
        CoopRunPhase::kBattle,
        "Cooperative adventure starts in battle phase"
    );

    Check(
        host.coop_state().battle_epoch == 1 &&
        client.coop_state().battle_epoch == 1,
        "Initial battle epoch synchronized"
    );

    Check(
        host.coop_state().revision > 0 &&
        host.coop_state().revision ==
        client.coop_state().revision,
        "Adventure revision synchronized"
    );

    Check(
        host.coop_state().seed ==
        client.coop_state().seed,
        "Adventure seed synchronized"
    );

    Check(
        !host.coop_state().map.nodes.empty() &&
        host.coop_state().map.nodes.size() ==
        client.coop_state().map.nodes.size(),
        "Complete adventure map synchronized"
    );

    Check(
        host.coop_state().map.current_node == 0 &&
        client.coop_state().map.current_node == 0,
        "Opening map node synchronized"
    );

    Check(
        host.coop_state().map.floor == 0 &&
        client.coop_state().map.floor == 0,
        "Initial adventure floor synchronized"
    );

    for (int i = 0; i < 2; ++i)
    {
        const auto& a = host.coop_state().players[i];
        const auto& b = client.coop_state().players[i];

        Check(
            a.player_id == i &&
            b.player_id == i,
            "Adventure player ID synchronized"
        );

        Check(
            !a.character.empty() &&
            a.character == b.character,
            "Adventure character synchronized"
        );

        Check(
            a.hp > 0 &&
            a.hp == b.hp &&
            a.max_hp == b.max_hp,
            "Adventure HP synchronized"
        );

        Check(
            a.max_energy == b.max_energy,
            "Adventure energy synchronized"
        );

        Check(
            a.gold == b.gold,
            "Adventure gold synchronized"
        );

        Check(
            !a.deck.empty() &&
            a.deck == b.deck,
            "Adventure deck synchronized"
        );

        Check(
            a.relics == b.relics,
            "Adventure relics synchronized"
        );
    }

    Check(
        CoopRunStateCodec::Encode(
            host.coop_state()
        ) ==
        CoopRunStateCodec::Encode(
            client.coop_state()
        ),
        "Complete cooperative snapshot synchronized"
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

    // Record authoritative battle events on both peers.
    std::vector<BattleEvent> host_events;
    std::vector<BattleEvent> client_events;

    host.SetBattleEventHandler(
        [&](const BattleEvent& event)
        {
            host_events.push_back(event);
        });

    client.SetBattleEventHandler(
        [&](const BattleEvent& event)
        {
            client_events.push_back(event);
        });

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

    Check(
        !host_events.empty(),
        "Host generates battle events"
    );

    Check(
        WaitUntil(host, client, [&]
            {
                return !client_events.empty() &&
                    SameBattleEvents(host_events, client_events);
            }),
        "Host card events synchronized"
    );

    // 13.8 非当前玩家不能行动
    Check(
        host.CanAct() && !client.CanAct(),
        "Client cannot act during host turn"
    );

    uint32_t before_invalid = host.state().seq;

    const size_t host_events_before_invalid =
        host_events.size();

    const size_t client_events_before_invalid =
        client_events.size();

    client.SubmitEndTurn();

    Check(
        client.LastError() == "当前不能结束回合" &&
        host.state().seq == before_invalid,
        "Client cannot end host turn"
    );

    host.Tick();
    client.Tick();

    Check(
        host_events.size() == host_events_before_invalid &&
        client_events.size() == client_events_before_invalid,
        "Invalid turn action generates no battle events"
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

    const size_t events_before_client_play =
        host_events.size();

    Check(
        TryClientPlayOneCard(host, client),
        "Client plays a real card"
    );

    Check(
        host.state().seq > before_client_play &&
        SameBattleState(host, client),
        "Client card result synchronized"
    );

    Check(
        host_events.size() > events_before_client_play,
        "Client action generates authoritative events"
    );

    Check(
        WaitUntil(host, client, [&]
            {
                return SameBattleEvents(
                    host_events, client_events);
            }),
        "Client card events synchronized"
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

    // ============================================================
// Cooperative adventure settlement synchronization
// ============================================================

    Check(
        host.HasCoopRun(),
        "Host preserves adventure after battle"
    );

    Check(
        client.HasCoopRun(),
        "Client preserves adventure after battle"
    );

    Check(
        host.IsConnected() &&
        client.IsConnected(),
        "Connection preserved after battle"
    );

    Check(
        WaitUntil(host, client, [&]
            {
                return host.coop_state().phase !=
                    CoopRunPhase::kBattle &&
                    client.coop_state().phase ==
                    host.coop_state().phase &&
                    client.coop_state().revision ==
                    host.coop_state().revision;
            }),
        "Post-battle adventure phase synchronized"
    );

    Check(
        host.coop_state().battle_epoch == 1 &&
        client.coop_state().battle_epoch == 1,
        "Settlement preserves battle epoch"
    );

    Check(
        host.coop_state().revision > 1,
        "Settlement advances adventure revision"
    );

    Check(
        CoopRunStateCodec::Encode(
            host.coop_state()
        ) ==
        CoopRunStateCodec::Encode(
            client.coop_state()
        ),
        "Complete post-battle snapshot synchronized"
    );

    if (host.state().result ==
        BattleResult::kVictory)
    {
        Check(
            host.coop_state().phase ==
            CoopRunPhase::kReward,
            "Opening victory enters reward phase"
        );
        Check(ScreenOf(host) == CoopScreen::Adventure &&
              ScreenOf(client) == CoopScreen::Adventure, "UI keeps room open for rewards");

        Check(
            !host.coop_state().finished,
            "Adventure continues after opening victory"
        );

        for (int i = 0; i < 2; ++i)
        {
            const auto& a =
                host.coop_state().players[i];

            const auto& b =
                client.coop_state().players[i];

            Check(
                a.hp > 0 &&
                a.hp == b.hp,
                "Post-battle HP synchronized"
            );

            Check(
                a.gold > 0 &&
                a.gold == b.gold,
                "Post-battle gold synchronized"
            );

            Check(
                !a.reward_choices.empty(),
                "Player receives reward choices"
            );

            Check(
                a.reward_choices ==
                b.reward_choices,
                "Individual reward choices synchronized"
            );

            Check(
                !a.reward_completed &&
                !b.reward_completed,
                "Reward initially pending"
            );
        }

        for (const auto& player :
            host.state().players)
        {
            if (player.player_id < 0 ||
                player.player_id >= 2)
            {
                Check(false, "Valid battle player ID");
                continue;
            }

            const int expected_hp =
                player.hp > 0 ? player.hp : 1;

            Check(
                host.coop_state()
                .players[player.player_id].hp ==
                expected_hp,
                "Remaining HP or revival applied"
            );
        }

        // ============================================================
// Cooperative reward submission tests
// ============================================================

        Check(
            host.CanChooseReward(),
            "Host can choose reward"
        );

        Check(
            client.CanChooseReward(),
            "Client can choose reward"
        );

        const auto host_deck_before =
            host.coop_state().players[0].deck;

        const auto guest_deck_before =
            host.coop_state().players[1].deck;

        const auto revision_before_reward =
            host.coop_state().revision;

        Check(
            !host.SubmitChooseReward(
                "invalid_coop_reward_card"
            ),
            "Reject invalid host reward"
        );

        Check(
            !client.SubmitChooseReward(
                "invalid_coop_reward_card"
            ),
            "Reject invalid client reward"
        );

        Check(
            host.coop_state().revision ==
            revision_before_reward,
            "Invalid reward preserves revision"
        );

        const auto host_choices =
            host.coop_state().players[0].reward_choices;

        if (host_choices.empty())
        {
            Check(false, "Host reward choices available");
            return 1;
        }

        const auto selected_card =
            host_choices.front();

        // 房主选择一张卡牌。
        Check(
            host.SubmitChooseReward(selected_card),
            "Host submits reward card"
        );

        Check(
            host.LocalRewardCompleted(),
            "Host reward completed locally"
        );

        Check(
            host.WaitingForRewardPartner(),
            "Host waits for client reward"
        );

        Check(
            !host.CanChooseReward(),
            "Host cannot choose twice"
        );

        Check(
            !host.SubmitSkipReward(),
            "Reject duplicate host reward"
        );

        Check(
            host.coop_state().phase ==
            CoopRunPhase::kReward,
            "Remain in reward phase after host choice"
        );

        Check(
            host.coop_state().players[0].deck.size() ==
            host_deck_before.size() + 1,
            "Host deck gains one card"
        );

        Check(
            !host.coop_state().players[0].deck.empty() &&
            host.coop_state().players[0].deck.back() ==
            selected_card,
            "Selected reward added to host deck"
        );

        Check(
            host.coop_state().players[1].deck ==
            guest_deck_before,
            "Host choice preserves client deck"
        );

        // 等待客机收到房主的奖励结果。
        Check(
            WaitUntil(host, client, [&]
                {
                    return client.coop_state()
                        .players[0].reward_completed;
                }),
            "Host reward synchronized to client"
        );

        Check(
            client.CanChooseReward(),
            "Client can still choose reward"
        );

        Check(
            !client.LocalRewardCompleted(),
            "Client reward remains pending"
        );

        Check(
            client.coop_state().players[0].deck ==
            host.coop_state().players[0].deck,
            "Host updated deck synchronized"
        );

        // 客机跳过奖励。
        Check(
            client.SubmitSkipReward(),
            "Client submits skip reward"
        );

        Check(
            !client.CanChooseReward(),
            "Client waits for host confirmation"
        );

        Check(
            !client.SubmitSkipReward(),
            "Reject duplicate client submission"
        );

        // 双方奖励完成后进入地图阶段。
        Check(
            WaitUntil(host, client, [&]
                {
                    return host.coop_state().phase ==
                        CoopRunPhase::kMap &&
                        client.coop_state().phase ==
                        CoopRunPhase::kMap;
                }),
            "Both players enter cooperative map phase"
        );

        Check(
            !host.CanChooseReward() &&
            !client.CanChooseReward(),
            "Reward selection disabled on map"
        );

        Check(
            !host.WaitingForRewardPartner() &&
            !client.WaitingForRewardPartner(),
            "Reward waiting cleared"
        );

        Check(
            host.coop_state().players[1].deck ==
            guest_deck_before,
            "Skipped reward preserves client deck"
        );

        Check(
            host.coop_state().revision ==
            revision_before_reward + 2,
            "Two reward actions advance revision twice"
        );

        Check(
            host.coop_state().battle_epoch == 1 &&
            client.coop_state().battle_epoch == 1,
            "Reward selection preserves battle epoch"
        );

        Check(
            !host.coop_state().map.reachable.empty(),
            "Map contains reachable next nodes"
        );

        Check(
            host.coop_state().map.reachable ==
            client.coop_state().map.reachable,
            "Reachable map nodes synchronized"
        );

        Check(
            CoopRunStateCodec::Encode(
                host.coop_state()
            ) ==
            CoopRunStateCodec::Encode(
                client.coop_state()
            ),
            "Complete map snapshot synchronized"
        );

        Check(
            host.IsConnected() &&
            client.IsConnected(),
            "Connection preserved after rewards"
        );
    }
    else if (host.state().result ==
        BattleResult::kDefeat)
    {
        Check(
            host.coop_state().phase ==
            CoopRunPhase::kFinished,
            "Defeat finishes cooperative adventure"
        );

        Check(
            host.coop_state().finished &&
            !host.coop_state().victory,
            "Cooperative defeat result preserved"
        );
    }

    Check(
        WaitUntil(host, client, [&]
            {
                return SameBattleEvents(
                    host_events, client_events);
            }),
        "Complete battle event streams synchronized"
    );

    Check(
        StrictlyIncreasingEvents(host_events),
        "Host event sequences strictly increasing"
    );

    Check(
        StrictlyIncreasingEvents(client_events),
        "Client event sequences strictly increasing"
    );

    bool has_damage_event = false;
    bool has_battle_end_event = false;

    for (const auto& event : host_events)
    {
        if (event.kind == EventKind::kDamageDealt)
        {
            has_damage_event = true;
        }

        if (event.kind == EventKind::kBattleEnded)
        {
            has_battle_end_event = true;
        }
    }

    Check(
        has_damage_event,
        "Battle stream contains damage events"
    );

    Check(
        has_battle_end_event,
        "Battle stream contains final battle event"
    );

    const size_t final_event_count = host_events.size();

    std::cout << "Synchronized battle events: "
        << final_event_count << '\n';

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

    Check(
        host_events.size() == final_event_count &&
        client_events.size() == final_event_count,
        "Finished battle generates no additional events"
    );

    // Exercise a second real battle over the same connection.
    if (host.state().result == BattleResult::kVictory)
    {
        const auto previous = host.coop_state();
        const int next_id = 2;  // chapter1: two slimes
        Check(ScreenOf(host) == CoopScreen::Adventure &&
              ScreenOf(client) == CoopScreen::Adventure, "UI shows shared map");
        Check(host.CanSelectNode() && !client.CanSelectNode(), "Host controls map");
        Check(!client.SubmitSelectNode(next_id), "Client cannot move the party");
        Check(!host.SubmitSelectNode(previous.map.current_node) &&
              !host.SubmitSelectNode(11) && !host.SubmitSelectNode(-1),
              "Reject current, unreachable and invalid nodes");
        Check(CoopRunStateCodec::Encode(previous) ==
              CoopRunStateCodec::Encode(host.coop_state()), "Rejected moves preserve snapshot");

        host_events.clear();
        client_events.clear();
        const bool started = host.SubmitSelectNode(next_id);
        Check(started, "Host starts second encounter");
        if (!started) {
            std::cerr << host.LastError() << '\n';
            return 1;
        }
        const bool synced = WaitUntil(host, client, [&] {
            return client.coop_state().battle_epoch == previous.battle_epoch + 1 &&
                client.room().phase == RoomPhase::kInBattle &&
                client.state().players.size() == 2 &&
                SameBattleState(host, client) &&
                CoopRunStateCodec::Encode(host.coop_state()) ==
                CoopRunStateCodec::Encode(client.coop_state());
        });
        Check(synced, "New epoch and initial battle snapshot synchronized");
        if (!synced) {
            std::cerr << client.LastError() << '\n';
            return 1;
        }
        Check(ScreenOf(host) == CoopScreen::Battle &&
              ScreenOf(client) == CoopScreen::Battle, "UI resumes battle on both peers");
        Check(host.coop_state().map.current_node == next_id &&
              host.coop_state().map.floor == previous.map.floor + 1 &&
              host.coop_state().revision == previous.revision + 1 &&
              host.coop_state().phase == CoopRunPhase::kBattle &&
              host.state().result == BattleResult::kNone &&
              !host.state().enemies.empty(), "Second battle advances map exactly once");
        Check(!host.SubmitSelectNode(next_id) && !host.SubmitSkipReward(),
              "Cannot move or claim previous rewards during battle");

        for (const auto& player : host.state().players) {
            const auto& old = previous.players.at(player.player_id);
            Check(player.hp == old.hp && player.character == old.character,
                  "Carry character and HP into second battle");
            std::vector<RelicDefId> relics;
            for (const auto& relic : player.relics) relics.push_back(relic.def_id);
            Check(relics == old.relics, "Carry equipped relics into second battle");
            // RunManager can append filler cards for a large encounter.
            std::vector<CardDefId> actual;
            for (const auto* pile : {&player.hand, &player.draw_pile, &player.discard_pile})
                for (const auto& card : *pile) actual.push_back(card.def_id);
            auto expected = old.deck;
            std::sort(expected.begin(), expected.end());
            std::sort(actual.begin(), actual.end());
            Check(std::includes(actual.begin(), actual.end(), expected.begin(), expected.end()),
                  "Real battle piles contain the entire rewarded deck");
        }
        Check(host.CanAct() && !client.CanAct(), "New battle starts on host turn");
        host.SubmitEndTurn();
        Check(WaitUntil(host, client, [&] {
            return client.CanAct() && SameBattleState(host, client);
        }), "New battle accepts host turn");
        client.SubmitEndTurn();
        Check(WaitUntil(host, client, [&] {
            return host.CanAct() && SameBattleState(host, client) &&
                !host_events.empty() && SameBattleEvents(host_events, client_events);
        }), "Client turn and new event sequence synchronized");

        for (int step = 0; step < 300 && host.state().result == BattleResult::kNone; ++step) {
            const auto seq = host.state().seq;
            if (host.CanAct()) {
                if (!TryPlayOneCard(host)) host.SubmitEndTurn();
            } else if (client.CanAct()) {
                if (!TryClientPlayOneCard(host, client)) client.SubmitEndTurn();
            } else break;
            if (!WaitUntil(host, client, [&] {
                return host.state().seq > seq && SameBattleState(host, client);
            })) break;
        }
        Check(WaitUntil(host, client, [&] {
            return host.state().result != BattleResult::kNone &&
                SameBattleState(host, client) && SameBattleEvents(host_events, client_events) &&
                StrictlyIncreasingEvents(client_events) &&
                host.coop_state().phase != CoopRunPhase::kBattle &&
                CoopRunStateCodec::Encode(host.coop_state()) ==
                CoopRunStateCodec::Encode(client.coop_state());
        }), "Second battle settles and synchronizes on the original connection");

        if (host.coop_state().phase == CoopRunPhase::kReward) {
            const auto guest = client.coop_state().players[1];
            Check(!guest.reward_choices.empty(), "Second reward available");
            if (guest.reward_choices.empty()) return 1;
            // Submit both before either peer polls the network.
            Check(client.SubmitChooseReward(guest.reward_choices.front()) &&
                  host.SubmitSkipReward(), "Concurrent guest pick and host skip");
            auto expected = guest.deck;
            expected.push_back(guest.reward_choices.front());
            Check(WaitUntil(host, client, [&] {
                return host.CanSelectNode() && client.coop_state().phase == CoopRunPhase::kMap &&
                    client.coop_state().players[1].deck == expected &&
                    CoopRunStateCodec::Encode(host.coop_state()) ==
                    CoopRunStateCodec::Encode(client.coop_state());
            }), "Second reward synchronized exactly once");
        }
    }

    // Release callbacks before leaving the battle.
    host.ClearBattleEventHandler();
    client.ClearBattleEventHandler();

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

    // 16. 单人房间更换角色
    bool recreated = host.CreateLanRoom("Host", &error);

    Check(recreated, "Create room again after closing");
    Check(host.IsLanHosting(), "Recreated room advertises again");
    if (!recreated) return 1;

    host.SetCharacter("ironwall");
    host.SetReady(true);
    host.SetCharacter("poisonblade");

    Check(GetPlayer(host, 0).character == "poisonblade" &&
        !GetPlayer(host, 0).ready,
        "Changing character cancels ready");

    host.CloseRoom();

    Check(!host.IsLanHosting(), "Closing releases UDP hosting");
    Check(client.StartLanSearch(&error), "Restart client search");
    client.CloseRoom();
    Check(!client.IsLanSearching(), "Closing releases UDP search");

    // 17. 非法昵称检查
    Check(!host.CreateLanRoom("", &error),
        "Empty nickname rejected");

    Check(!host.CreateLanRoom("   ", &error),
        "Blank nickname rejected");

    try {
        Check(TestCoopNodes(characters, cards), "Cooperative non-combat route over TCP");
    } catch (const std::exception& ex) {
        Check(false, std::string("Non-combat test failed: ") + ex.what());
    }

    std::cout << "\n========================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "========================\n";

    return failed == 0 ? 0 : 1;
}
