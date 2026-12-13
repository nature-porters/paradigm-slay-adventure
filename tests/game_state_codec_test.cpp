
#include <iostream>
#include <string>
#include <limits>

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

// 构造一份用于测试的完整战斗快照。
GameState MakeTestState()
{
    GameState state;

    state.seq = 42;
    state.round = 3;
    state.phase = Phase::kPlayerTurn;
    state.active_player = 1;
    state.result = BattleResult::kNone;

    // 玩家 0：铁壁
    PlayerSnapshot p0;

    p0.player_id = 0;
    p0.character = "ironwall";
    p0.hp = 65;
    p0.max_hp = 80;
    p0.block = 12;
    p0.energy = 2;
    p0.max_energy = 3;

    p0.hand.push_back({1, "strike", 1});
    p0.hand.push_back({2, "defend", 1});

    p0.draw_count = 5;
    p0.discard_count = 3;
    p0.exhaust_count = 1;

    p0.relics.push_back({"thorn_ring", 2});
    p0.statuses.push_back({"strength", 3});

    p0.alive = true;
    p0.ready = true;
    p0.connected = true;

    // 玩家 1：毒刃
    PlayerSnapshot p1;

    p1.player_id = 1;
    p1.character = "poisonblade";
    p1.hp = 45;
    p1.max_hp = 70;
    p1.block = 5;
    p1.energy = 3;
    p1.max_energy = 3;

    p1.hand.push_back({3, "detonate", 2});
    p1.hand.push_back({4, "strike", 1});

    p1.draw_count = 4;
    p1.discard_count = 2;
    p1.exhaust_count = 0;

    p1.statuses.push_back({"weak", 2});

    p1.alive = true;
    p1.ready = true;
    p1.connected = true;

    state.players.push_back(p0);
    state.players.push_back(p1);

    // 敌人
    EnemySnapshot enemy;

    enemy.enemy_id = 0;
    enemy.def_id = "test_enemy";
    enemy.name = "酸液怪";
    enemy.hp = 30;
    enemy.max_hp = 50;
    enemy.block = 4;

    enemy.intent.kind = "attack";
    enemy.intent.damage = 6;
    enemy.intent.hits = 3;
    enemy.intent.block = 0;
    enemy.intent.status = "weak";
    enemy.intent.stacks = 2;
    enemy.intent.target_player = 1;
    enemy.intent.label = "酸液喷射";

    enemy.statuses.push_back({"poison", 5});

    state.enemies.push_back(enemy);

    return state;
}

// 检查非法数据是否被拒绝，且不会破坏原有快照。
void CheckRejected(const std::string &text,
                   const std::string &name)
{
    GameState original = MakeTestState();
    GameState output = original;

    std::string before =
        GameStateCodec::Encode(original);

    std::string error;

    bool ok = GameStateCodec::Decode(
        text, &output, &error);

    Check(!ok &&
              !error.empty() &&
              GameStateCodec::Encode(output) == before,
          name);
}

int main()
{
    GameState original = MakeTestState();

    std::string encoded =
        GameStateCodec::Encode(original);

    Check(!encoded.empty(),
          "Encode produces JSON");

    GameState decoded;
    std::string error;

    bool ok = GameStateCodec::Decode(
        encoded, &decoded, &error);

    Check(ok, "Decode valid GameState");

    if (!ok)
    {
        std::cout << error << '\n';
        return 1;
    }

    Check(error.empty(),
          "No error after successful decode");

    Check(decoded.seq == 42,
          "Sequence preserved");

    Check(decoded.round == 3,
          "Round preserved");

    Check(decoded.phase == Phase::kPlayerTurn,
          "Phase preserved");

    Check(decoded.active_player == 1,
          "Active player preserved");

    Check(decoded.result == BattleResult::kNone,
          "Battle result preserved");

    Check(decoded.players.size() == 2,
          "Both players preserved");

    Check(decoded.enemies.size() == 1,
          "Enemy preserved");

    if (decoded.players.size() != 2 ||
        decoded.enemies.size() != 1)
    {
        return 1;
    }

    const auto &p0 = decoded.players[0];
    const auto &p1 = decoded.players[1];
    const auto &enemy = decoded.enemies[0];

    Check(p0.character == "ironwall" &&
              p1.character == "poisonblade",
          "Character IDs preserved");

    Check(p0.hp == 65 && p0.max_hp == 80 &&
              p0.block == 12,
          "Player health and block preserved");

    Check(p1.energy == 3 && p1.max_energy == 3,
          "Player energy preserved");

    Check(p0.hand.size() == 2 &&
              p0.hand[0].instance_id == 1 &&
              p0.hand[0].def_id == "strike" &&
              p0.hand[0].cost == 1,
          "Hand cards preserved");

    Check(p0.draw_count == 5 &&
              p0.discard_count == 3 &&
              p0.exhaust_count == 1,
          "Deck counts preserved");

    Check(p0.relics.size() == 1 &&
              p0.relics[0].def_id == "thorn_ring" &&
              p0.relics[0].counter == 2,
          "Relic counter preserved");

    Check(p0.statuses.size() == 1 &&
              p0.statuses[0].id == "strength" &&
              p0.statuses[0].stacks == 3,
          "Player status preserved");

    Check(p0.alive && p0.ready && p0.connected,
          "Player flags preserved");

    Check(enemy.hp == 30 &&
              enemy.max_hp == 50 &&
              enemy.block == 4,
          "Enemy health and block preserved");

    Check(enemy.intent.kind == "attack" &&
              enemy.intent.damage == 6 &&
              enemy.intent.hits == 3 &&
              enemy.intent.target_player == 1,
          "Enemy attack intent preserved");

    Check(enemy.intent.status == "weak" &&
              enemy.intent.stacks == 2,
          "Enemy status intent preserved");

    Check(enemy.name == "酸液怪" &&
              enemy.intent.label == "酸液喷射",
          "UTF-8 Chinese text preserved");

    Check(enemy.statuses.size() == 1 &&
              enemy.statuses[0].id == "poison" &&
              enemy.statuses[0].stacks == 5,
          "Enemy poison status preserved");

    Check(GameStateCodec::Encode(decoded) == encoded,
          "Complete round-trip equality");

    // 默认空快照。
    GameState empty;
    GameState empty_decoded;

    Check(GameStateCodec::Decode(
              GameStateCodec::Encode(empty),
              &empty_decoded, &error) &&
              empty_decoded.players.empty() &&
              empty_decoded.enemies.empty(),
          "Empty snapshot round trip");

    // 战斗结束状态。
    GameState finished = original;
    finished.phase = Phase::kBattleEnd;
    finished.result = BattleResult::kVictory;
    finished.active_player = kNoPlayer;

    GameState finished_decoded;

    Check(GameStateCodec::Decode(
              GameStateCodec::Encode(finished),
              &finished_decoded, &error) &&
              finished_decoded.result ==
                  BattleResult::kVictory &&
              finished_decoded.phase ==
                  Phase::kBattleEnd,
          "Victory snapshot round trip");

    // 断线状态。
    GameState disconnected = original;
    disconnected.players[1].connected = false;

    GameState disconnected_decoded;

    Check(GameStateCodec::Decode(
              GameStateCodec::Encode(disconnected),
              &disconnected_decoded, &error) &&
              disconnected_decoded.players.size() == 2 &&
              !disconnected_decoded.players[1].connected,
          "Disconnected player flag preserved");

    // seq 最大合法值。
    GameState max_seq = original;
    max_seq.seq = std::numeric_limits<uint32_t>::max();

    GameState max_seq_decoded;

    Check(GameStateCodec::Decode(
              GameStateCodec::Encode(max_seq),
              &max_seq_decoded, &error) &&
              max_seq_decoded.seq == max_seq.seq,
          "Maximum uint32 sequence accepted");

    // 非法 JSON 测试。
    CheckRejected("{invalid json",
                  "Malformed JSON rejected");

    CheckRejected("[]",
                  "Non-object JSON rejected");

    CheckRejected("{}",
                  "Missing required fields rejected");

    Json valid = Json::parse(encoded);
    Json bad;

    bad = valid;
    bad["seq"] = -1;

    CheckRejected(bad.dump(),
                  "Negative sequence rejected");

    bad = valid;
    bad["seq"] = 4294967296ULL;

    CheckRejected(bad.dump(),
                  "Sequence overflow rejected");

    bad = valid;
    bad["seq"] = 1.5;

    CheckRejected(bad.dump(),
                  "Fractional sequence rejected");

    bad = valid;
    bad["phase"] = 999;

    CheckRejected(bad.dump(),
                  "Invalid phase rejected");

    bad = valid;
    bad["result"] = -1;

    CheckRejected(bad.dump(),
                  "Invalid battle result rejected");

    bad = valid;
    bad["players"][0]["hp"] = "65";

    CheckRejected(bad.dump(),
                  "Invalid HP type rejected");

    bad = valid;
    bad["players"][0]["hp"] = 65.5;

    CheckRejected(bad.dump(),
                  "Fractional HP rejected");

    bad = valid;
    bad["players"][0]["hp"] = 2147483648LL;

    CheckRejected(bad.dump(),
                  "Integer overflow rejected");

    bad = valid;
    bad["players"][0]["alive"] = "true";

    CheckRejected(bad.dump(),
                  "Invalid boolean rejected");

    bad = valid;
    bad["players"].push_back(valid["players"][0]);

    CheckRejected(bad.dump(),
                  "Too many players rejected");

    bad = valid;
    bad["players"][0]["hand"][0].erase("def_id");

    CheckRejected(bad.dump(),
                  "Missing nested card field rejected");

    bad = valid;
    bad["enemies"][0]["intent"].erase("damage");

    CheckRejected(bad.dump(),
                  "Missing enemy intent field rejected");

    bad = valid;
    bad["players"] = "invalid";

    CheckRejected(bad.dump(),
                  "Invalid players container rejected");

    error.clear();

    Check(!GameStateCodec::Decode(
              encoded, nullptr, &error) &&
              !error.empty(),
          "Null output pointer rejected");

    std::cout << "\n========================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "========================\n";

    return failed == 0 ? 0 : 1;
}
