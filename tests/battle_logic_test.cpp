// =============================================================================
// 文件：tests/battle_logic_test.cpp
// 模块：battle（A 的逻辑单元测试）
// 所有者：A
//
// 只链接不依赖 B 的部分：Types / BattleLog / Player / Enemy / EnemyAI /
// StatusEffect / Intent。BattleManager 依赖 DeckManager，等 B 写完再一起测。
//
// 运行：powershell -ExecutionPolicy Bypass -File tools\run_battle_test.ps1
// =============================================================================
#include <cstdio>
#include <map>
#include <string>

#include "battle/BattleLog.h"
#include "battle/Enemy.h"
#include "battle/EnemyAI.h"
#include "battle/Intent.h"
#include "battle/Player.h"
#include "battle/StatusEffect.h"
#include "cards/Character.h"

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

}  // namespace

int main() {
  using namespace ccg;

  // ---- 意图 ----
  {
    Intent intent;
    intent.kind = "attack";
    intent.damage = 8;
    intent.hits = 2;
    intent.label = "酸液喷射";
    Check(intent.Describe() == "攻击 8×2（酸液喷射）", "意图描述");

    Intent same = intent;
    Check(intent == same, "意图相等比较");

    same.damage = 9;
    Check(intent != same, "意图不等比较");
  }

  // ---- 玩家护盾与伤害 ----
  CharacterDef ironwall;
  ironwall.id = "ironwall";
  ironwall.max_hp = 80;
  ironwall.max_energy = 3;
  ironwall.retain_block = false;

  Player player(0, ironwall, nullptr);
  Check(player.hp() == 80, "玩家初始血量");

  player.GainBlock(5);
  DamageResult dealt = player.TakeDamage(3, false);
  Check(dealt.blocked == 3 && dealt.hp_loss == 0 && player.hp() == 80,
        "护盾先吸收");

  dealt = player.TakeDamage(4, false);
  Check(dealt.blocked == 2 && dealt.hp_loss == 2 && player.hp() == 78,
        "护盾不足时穿透到生命");

  Check(!player.ClearBlock(), "没有护盾时清盾返回 false");

  player.GainBlock(5);
  Check(player.ClearBlock() && player.block() == 0, "回合开始清空护盾");

  // ---- 铁壁保留护盾 ----
  {
    CharacterDef wall = ironwall;
    wall.id = "ironwall";
    wall.retain_block = true;
    Player tank(1, wall, nullptr);
    tank.GainBlock(5);
    Check(!tank.ClearBlock() && tank.block() == 5, "铁壁保留护盾");
  }

  // ---- 能量 ----
  {
    Player p(0, ironwall, nullptr);
    p.ResetEnergy();
    Check(p.energy() == 3, "回合开始回满能量");
    Check(p.SpendEnergy(2) && p.energy() == 1, "扣能量");
    Check(!p.SpendEnergy(2) && p.energy() == 1, "能量不足时不扣");
  }

  // ---- 中毒穿盾 ----
  {
    Player p(0, ironwall, nullptr);
    p.GainBlock(10);
    p.AddStatus("poison", 4);
    const DamageResult poison = p.TakeDamage(4, true);
    Check(poison.blocked == 0 && poison.hp_loss == 4, "中毒无视护盾");
    Check(p.block() == 10, "中毒后护盾不变");
  }

  // ---- 状态叠加与衰减 ----
  {
    std::map<StatusId, int> statuses;
    StatusEffect::Apply(&statuses, "poison", 3);
    StatusEffect::Apply(&statuses, "poison", 2);
    Check(statuses["poison"] == 5, "中毒层数相加");
    Check(StatusEffect::PoisonStacks(statuses) == 5, "读取中毒层数");

    StatusEffect::Apply(&statuses, "weak", 2);
    StatusEffect::Decay(&statuses);
    Check(statuses["poison"] == 4, "中毒每回合 -1");
    Check(statuses["weak"] == 1, "虚弱每回合 -1");

    StatusEffect::Decay(&statuses);
    Check(statuses.count("weak") == 0, "层数到 0 时移除");
  }

  // ---- 敌人受伤 ----
  EnemyDef slime;
  slime.id = "slime";
  slime.name = "酸液史莱姆";
  slime.max_hp = 28;

  Enemy enemy(0, slime);
  enemy.TakeDamage(10, false);
  Check(enemy.hp() == 18, "敌人受到伤害");

  // ---- 意图按血量切换 ----
  {
    IntentRule low_hp;
    low_hp.condition.kind = IntentCondition::Kind::kHpBelowPct;
    low_hp.condition.value = 50;
    low_hp.intent.kind = "defend";
    low_hp.intent.block = 5;

    IntentRule fallback;
    fallback.condition.kind = IntentCondition::Kind::kAlways;
    fallback.intent.kind = "attack";
    fallback.intent.damage = 7;

    slime.rules.push_back(low_hp);
    slime.rules.push_back(fallback);

    EnemyAI ai(slime);
    GameState state;
    state.round = 1;

    const Intent healthy = ai.Decide(enemy, state);
    Check(healthy.kind == "attack" && healthy.damage == 7, "血量充足时攻击");

    enemy.TakeDamage(10, false);  // 8/28 < 50%
    const Intent wounded = ai.Decide(enemy, state);
    Check(wounded.kind == "defend" && wounded.block == 5, "血量过低时改防御");
  }

  // ---- 日志 ----
  {
    BattleLog log;
    BattleEvent event;
    event.seq = 1;
    event.round = 1;
    event.kind = EventKind::kDamageDealt;
    event.text = "对 酸液史莱姆 造成 6 点伤害";
    log.Append(event);
    Check(log.ToText().find("酸液史莱姆") != std::string::npos,
          "日志导出文本");
  }

  std::printf("\n");
  if (g_failed == 0) {
    std::printf("全部通过\n");
    return 0;
  }
  std::printf("%d 项失败\n", g_failed);
  return 1;
}
