// =============================================================================
// 文件：tests/battle_flow_test.cpp
// 用途：A 的端到端测试 —— 用测试替身（tests/stubs_cards.cpp）跑完整一局。
//
// 覆盖：
//   开局抽牌/能量/意图 -> 出牌伤害 -> 能量不足拒绝 -> 结束回合
//   -> 敌人行动 -> 护盾吸收 -> 中毒跳伤与衰减 -> 引爆 -> 胜负 -> 确定性
//
// 运行：powershell -ExecutionPolicy Bypass -File tools\run_battle_flow_test.ps1
// =============================================================================
#include <cstdio>
#include <string>
#include <vector>

#include "adventure/RelicManager.h"
#include "battle/BattleManager.h"
#include "cards/CardManager.h"

namespace {

int g_failed = 0;

void Check(bool condition, const char* name) {
  if (condition) {
    std::printf("[OK] %s\n", name);
  } else {
    std::printf("[X ] %s\n", name);
    ++g_failed;
  }
}

// 记录事件与最终结果，验证观察者回调是否按约定触发。
class RecordingObserver : public ccg::IBattleObserver {
 public:
  void OnEvent(const ccg::BattleEvent& event) override {
    events.push_back(event);
  }
  void OnStateChanged(const ccg::GameState& state) override { last = state; }
  void OnBattleEnd(ccg::BattleResult result) override {
    ended = true;
    final_result = result;
  }

  std::vector<ccg::BattleEvent> events;
  ccg::GameState last;
  bool ended = false;
  ccg::BattleResult final_result = ccg::BattleResult::kNone;
};

ccg::EnemyDef MakeSlime(int hp) {
  ccg::EnemyDef def;
  def.id = "slime";
  def.name = "史莱姆";
  def.max_hp = hp;

  ccg::IntentRule rule;
  rule.condition.kind = ccg::IntentCondition::Kind::kAlways;
  rule.intent.kind = "attack";
  rule.intent.damage = 7;
  rule.intent.hits = 1;
  rule.intent.label = "撞击";
  def.rules.push_back(rule);
  return def;
}

ccg::BattleConfig MakeConfig(int player_hp, int enemy_hp,
                             const std::vector<ccg::CardDefId>& deck,
                             const ccg::EnemyDef* def, uint64_t seed) {
  ccg::BattleConfig config;
  config.seed = seed;

  ccg::PlayerSetup player;
  player.player_id = 0;
  player.character = "ironwall";
  player.max_hp = player_hp;
  player.max_energy = 3;
  player.retain_block = false;
  player.deck = deck;
  config.players.push_back(player);

  ccg::EnemySetup enemy;
  enemy.enemy_id = 0;
  enemy.def_id = def->id;
  enemy.max_hp = enemy_hp;
  enemy.def = def;
  config.enemies.push_back(enemy);
  return config;
}

bool HandHas(const ccg::GameState& state, const ccg::CardDefId& id) {
  for (const auto& card : state.players[0].hand) {
    if (card.def_id == id) {
      return true;
    }
  }
  return false;
}

int FirstCardOf(const ccg::GameState& state, const ccg::CardDefId& id) {
  for (const auto& card : state.players[0].hand) {
    if (card.def_id == id) {
      return card.instance_id;
    }
  }
  return ccg::kNoCard;
}

ccg::PlayCardResult Play(ccg::BattleManager* battle, int card_id,
                         int target_enemy) {
  ccg::PlayCardRequest request;
  request.player_id = 0;
  request.card_instance_id = card_id;
  request.target_enemy_id = target_enemy;
  request.target_player_id = ccg::kNoPlayer;
  request.expected_seq = battle->state().seq;
  return battle->PlayCard(request);
}

}  // namespace

int main() {
  using namespace ccg;

  CardManager cards;
  std::string load_error;
  if (!cards.LoadFromJson("Resources/data/cards.json", &load_error)) {
      std::printf("[X ] 加载 cards.json 失败：%s\n", load_error.c_str());
      return 1;
  }

  // ---------------------------------------------------------------------------
  // 1. 开局 + 出牌 + 能量不足 + 结束回合 + 胜利
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer;
    BattleManager battle;
    battle.StartBattle(
        MakeConfig(80, 30, std::vector<CardDefId>(10, "strike"), &slime, 42),
        &cards, nullptr, &observer);

    Check(battle.state().phase == Phase::kPlayerTurn, "开局进入玩家回合");
    Check(battle.state().active_player == 0, "开局行动者是玩家 0");
    Check(battle.state().players[0].hand.size() == 5, "开局抽 5 张");
    Check(battle.state().players[0].energy == 3, "开局 3 点能量");
    Check(battle.state().enemies[0].intent.damage == 7, "开局生成敌人意图");

    // 打 3 张打击：每张 6 伤，共 18。
    for (int i = 0; i < 3; ++i) {
      const int card_id = battle.state().players[0].hand[0].instance_id;
      const PlayCardResult result = Play(&battle, card_id, 0);
      Check(result.ok, "出牌成功");
    }
    Check(battle.state().enemies[0].hp == 12, "3 张打击造成 18 点伤害");
    Check(battle.state().players[0].energy == 0, "能量扣到 0");

    // 第 4 张：能量不足，必须被拒绝且状态不变。
    const uint32_t seq_before = battle.state().seq;
    const int card_id = battle.state().players[0].hand[0].instance_id;
    const PlayCardResult rejected = Play(&battle, card_id, 0);
    Check(!rejected.ok && rejected.reason == RejectReason::kNotEnoughEnergy,
          "能量不足被拒绝");
    Check(battle.state().seq == seq_before, "拒绝后版本号不变");
    Check(battle.state().players[0].energy == 0, "拒绝后能量不变");
    Check(battle.state().players[0].hand.size() == 2, "拒绝后手牌不变");

    // 结束回合：敌人攻击 7 点。
    Check(battle.EndTurn(0), "结束回合成功");
    Check(battle.state().round == 2, "进入第 2 轮");
    Check(battle.state().players[0].hp == 73, "敌人造成 7 点伤害");
    Check(battle.state().players[0].hand.size() == 5, "新回合抽 5 张");
    Check(battle.state().players[0].energy == 3, "新回合回满能量");

    // 再打 2 张：12 点伤害，敌人死亡。
    for (int i = 0; i < 2; ++i) {
      const int id = battle.state().players[0].hand[0].instance_id;
      Play(&battle, id, 0);
    }
    Check(battle.state().enemies[0].hp == 0, "敌人被击败");
    Check(battle.state().result == BattleResult::kVictory, "判定胜利");
    Check(battle.state().phase == Phase::kBattleEnd, "进入战斗结束阶段");
    Check(observer.ended && observer.final_result == BattleResult::kVictory,
          "观察者收到胜利回调");
  }

  // ---------------------------------------------------------------------------
  // 2. 护盾吸收
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer;
    BattleManager battle;
    battle.StartBattle(
        MakeConfig(80, 30, std::vector<CardDefId>(10, "defend"), &slime, 7),
        &cards, nullptr, &observer);

    const int card_id = battle.state().players[0].hand[0].instance_id;
    Play(&battle, card_id, -1);
    Check(battle.state().players[0].block == 5, "防御获得 5 点护盾");

    battle.EndTurn(0);
    Check(battle.state().players[0].hp == 78, "护盾吸收 5 点，只掉 2 点");
  }

  // ---------------------------------------------------------------------------
  // 3. 中毒：出牌上毒 -> 敌人回合结束跳伤 -> 层数 -1
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer;
    BattleManager battle;
    battle.StartBattle(
        MakeConfig(80, 30, std::vector<CardDefId>(10, "poison_needle"), &slime,
                   9),
        &cards, nullptr, &observer);

    const int card_id = battle.state().players[0].hand[0].instance_id;
    Play(&battle, card_id, 0);
    Check(battle.state().enemies[0].statuses.size() == 1 &&
              battle.state().enemies[0].statuses[0].stacks == 3,
          "施加 3 层中毒");

    battle.EndTurn(0);
    Check(battle.state().enemies[0].hp == 27, "中毒跳 3 点伤害");
    Check(battle.state().enemies[0].statuses.size() == 1 &&
              battle.state().enemies[0].statuses[0].stacks == 2,
          "中毒层数衰减为 2");
  }

  // ---------------------------------------------------------------------------
  // 4. 引爆：消耗中毒层数造成伤害
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer;
    BattleManager battle;

    // 手牌随机，找一个同时含"淬毒"和"引爆"的种子。
    std::vector<CardDefId> deck;
    for (int i = 0; i < 5; ++i) {
      deck.push_back("poison_needle");
      deck.push_back("detonate");
    }

    bool found = false;
    for (uint64_t seed = 1; seed <= 200 && !found; ++seed) {
      battle.StartBattle(MakeConfig(80, 30, deck, &slime, seed), &cards,
                         nullptr, &observer);
      found = HandHas(battle.state(), "poison_needle") &&
              HandHas(battle.state(), "detonate");
    }
    Check(found, "找到同时含淬毒与引爆的手牌");

    const int poison_id = FirstCardOf(battle.state(), "poison_needle");
    const int detonate_id = FirstCardOf(battle.state(), "detonate");
    Play(&battle, poison_id, 0);
    Play(&battle, detonate_id, 0);
    Check(battle.state().enemies[0].hp == 24, "引爆消耗 3 层毒造成 6 点伤害");
    Check(battle.state().enemies[0].statuses.empty(), "引爆后中毒清空");
  }

  // ---------------------------------------------------------------------------
  // 5. 失败判定
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer;
    BattleManager battle;
    battle.StartBattle(
        MakeConfig(5, 30, std::vector<CardDefId>(10, "strike"), &slime, 3),
        &cards, nullptr, &observer);

    battle.EndTurn(0);
    Check(battle.state().players[0].hp == 0, "玩家生命归零");
    Check(battle.state().result == BattleResult::kDefeat, "判定失败");
    Check(observer.ended && observer.final_result == BattleResult::kDefeat,
          "观察者收到失败回调");
  }

  // ---------------------------------------------------------------------------
  // 6. 非法操作：不是你的回合 / 版本号过期
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer;
    BattleManager battle;
    battle.StartBattle(
        MakeConfig(80, 30, std::vector<CardDefId>(10, "strike"), &slime, 5),
        &cards, nullptr, &observer);

    PlayCardRequest request;
    request.player_id = 1;  // 场上没有玩家 1
    request.card_instance_id = battle.state().players[0].hand[0].instance_id;
    request.target_enemy_id = 0;
    request.target_player_id = kNoPlayer;
    request.expected_seq = battle.state().seq;
    Check(battle.PlayCard(request).reason == RejectReason::kNotYourTurn,
          "非当前玩家被拒绝");

    request.player_id = 0;
    request.expected_seq = 0;  // 落后一个版本
    Check(battle.PlayCard(request).reason == RejectReason::kStaleSeq,
          "版本号过期被拒绝");
  }

  // ---------------------------------------------------------------------------
  // 7. 确定性：同种子两次开局，手牌顺序一致
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer_a;
    RecordingObserver observer_b;
    BattleManager a;
    BattleManager b;
    std::vector<CardDefId> deck;
    for (int i = 0; i < 5; ++i) {
      deck.push_back("strike");
      deck.push_back("defend");
    }
    a.StartBattle(MakeConfig(80, 30, deck, &slime, 123), &cards, nullptr,
                  &observer_a);
    b.StartBattle(MakeConfig(80, 30, deck, &slime, 123), &cards, nullptr,
                  &observer_b);

    bool same = a.state().players[0].hand.size() ==
                b.state().players[0].hand.size();
    if (same) {
      for (std::size_t i = 0; i < a.state().players[0].hand.size(); ++i) {
        if (a.state().players[0].hand[i].def_id !=
            b.state().players[0].hand[i].def_id) {
          same = false;
          break;
        }
      }
    }
    Check(same, "同种子手牌顺序一致");
  }

  // ---------------------------------------------------------------------------
  // 8. 抽牌堆空时，弃牌堆洗回抽牌堆
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(1000);
    RecordingObserver observer;
    BattleManager battle;
    std::vector<CardDefId> deck(10, "strike");
    battle.StartBattle(MakeConfig(80, 1000, deck, &slime, 77),
                       &cards, nullptr, &observer);

    Check(battle.state().players[0].draw_count == 5 &&
              battle.state().players[0].discard_count == 0,
          "开局：抽牌堆 5、弃牌堆 0");

    battle.EndTurn(0);
    Check(battle.state().players[0].draw_count == 0 &&
              battle.state().players[0].discard_count == 5,
          "第一回合结束：抽牌堆 0、弃牌堆 5");

    battle.EndTurn(0);
    Check(battle.state().players[0].draw_count == 5 &&
              battle.state().players[0].discard_count == 0,
          "第二回合结束：弃牌堆洗回，抽牌堆 5、弃牌堆 0");

    bool shuffled = false;
    for (const auto& event : observer.events) {
      if (event.kind == EventKind::kShuffle) {
        shuffled = true;
        break;
      }
    }
    Check(shuffled, "洗牌事件 kShuffle 已触发");
  }

  // ---------------------------------------------------------------------------
  // 9. 战斗开始遗物：铁之心 +1 能量不能被首次回合回能覆盖
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer;
    RelicManager relics;
    std::string relic_error;
    Check(relics.LoadFromJson("Resources/data/relics.json", &relic_error),
          "加载 relics.json");
    BattleConfig config = MakeConfig(
        80, 30, std::vector<CardDefId>(10, "strike"), &slime, 99);
    config.players[0].relics = {"iron_heart"};
    relics.Attach(0, config.players[0].relics);
    BattleManager battle;
    battle.StartBattle(config, &cards, &relics, &observer);
    Check(battle.state().players[0].energy == 4,
          "铁之心：开局能量 4（3 + 1）");
  }

  // ---------------------------------------------------------------------------
  // 10. 其余遗物：回合开始 / 抽牌 / 每 3 张牌 / 回合结束 / 胜利回血
  // ---------------------------------------------------------------------------
  {
    EnemyDef slime = MakeSlime(30);
    RecordingObserver observer;
    RelicManager relics;
    std::string relic_error;
    relics.LoadFromJson("Resources/data/relics.json", &relic_error);

    // 余烬：回合开始 +1 护盾
    {
      BattleConfig config = MakeConfig(
          80, 30, std::vector<CardDefId>(10, "strike"), &slime, 100);
      config.players[0].relics = {"ember"};
      relics.Attach(0, config.players[0].relics);
      BattleManager battle;
      battle.StartBattle(config, &cards, &relics, &observer);
      Check(battle.state().players[0].block == 1,
            "余烬：回合开始获得 1 护盾");
    }

    // 疾行靴：回合开始抽 1 张牌
    {
      BattleConfig config = MakeConfig(
          80, 30, std::vector<CardDefId>(10, "strike"), &slime, 101);
      config.players[0].relics = {"swift_boots"};
      relics.Attach(0, config.players[0].relics);
      BattleManager battle;
      battle.StartBattle(config, &cards, &relics, &observer);
      Check(battle.state().players[0].hand.size() == 6,
            "疾行靴：开局手牌 6 张");
      battle.EndTurn(0);
      Check(battle.state().players[0].hand.size() == 6,
            "疾行靴：第二回合手牌仍为 6 张");
    }

    // 荆棘之环：每打出第 3 张牌 +3 护盾
    {
      BattleConfig config = MakeConfig(
          80, 30, std::vector<CardDefId>(10, "strike"), &slime, 102);
      config.players[0].relics = {"thorn_ring"};
      relics.Attach(0, config.players[0].relics);
      BattleManager battle;
      battle.StartBattle(config, &cards, &relics, &observer);
      for (int i = 0; i < 3; ++i) {
        Play(&battle, battle.state().players[0].hand[0].instance_id, 0);
      }
      Check(battle.state().players[0].block == 3,
            "荆棘之环：第 3 张牌触发 +3 护盾");
    }

    // 守夜灯：回合结束 +3 护盾，能挡住敌人 3 点伤害
    {
      BattleConfig config = MakeConfig(
          80, 30, std::vector<CardDefId>(10, "strike"), &slime, 103);
      config.players[0].relics = {"night_lamp"};
      relics.Attach(0, config.players[0].relics);
      BattleManager battle;
      battle.StartBattle(config, &cards, &relics, &observer);
      battle.EndTurn(0);
      Check(battle.state().players[0].hp == 76,
            "守夜灯：回合结束 +3 护盾，敌人 7 伤只掉 4");
    }

    // 战利品袋：战斗胜利回复 6 生命
    {
      BattleConfig config = MakeConfig(
          80, 1, std::vector<CardDefId>(10, "strike"), &slime, 104);
      config.players[0].hp = 50;
      config.players[0].relics = {"trophy_bag"};
      relics.Attach(0, config.players[0].relics);
      BattleManager battle;
      battle.StartBattle(config, &cards, &relics, &observer);
      Play(&battle, battle.state().players[0].hand[0].instance_id, 0);
      Check(battle.state().result == BattleResult::kVictory &&
                battle.state().players[0].hp == 56,
            "战利品袋：胜利回复 6 生命");
    }
  }

  std::printf("\n");
  if (g_failed == 0) {
    std::printf("全部通过\n");
    return 0;
  }
  std::printf("%d 项失败\n", g_failed);
  return 1;
}
