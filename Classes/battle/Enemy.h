// =============================================================================
// 文件：Classes/battle/Enemy.h
// 模块：battle（敌人）
// 所有者：A
// 消费者：A 的 EnemyAI / BattleManager，D 的 BattleScene
//
// 这个文件同时放两类东西：
//   1. EnemyDef / IntentRule —— 敌人的静态配置（从 enemies.json 读）
//   2. Enemy —— 战斗中的一个敌人实例
//
// 为什么配置和实例放一起：
//   它们总是一起被用到，拆开反而要多一个头文件。注意 EnemyDef 是只读的，
//   由 C 的加载器创建，A 只读不写。
// =============================================================================
#pragma once

#include <map>
#include <string>
#include <vector>

#include "battle/DamageCalc.h"
#include "battle/Intent.h"
#include "common/Types.h"

namespace ccg {

// 意图规则的触发条件。
struct IntentCondition {
  enum class Kind {
    kAlways,           // 永远命中，必须放在规则数组最后当兜底
    kHpBelowPct,       // 自己血量百分比 < value（value 是 0-100）
    kRoundAtLeast,     // 当前轮数 >= value
    kEnemyCountAtMost, // 存活敌人 <= value
  };
  Kind kind = Kind::kAlways;
  int value = 0;
};

// 一条"条件 -> 意图"规则。
struct IntentRule {
  IntentCondition condition;
  Intent intent;
};

// 敌人定义。C 从 enemies.json 加载，A 只读。
struct EnemyDef {
  std::string id;    // "slime"
  std::string name;  // "酸液史莱姆"
  int max_hp = 1;
  // 有序规则表：从上往下取第一条命中的。
  // 最后一条必须是 kAlways，否则校验器报错。
  std::vector<IntentRule> rules;
};

// 战斗中的一个敌人。
class Enemy {
 public:
  Enemy(int id, const EnemyDef& def);

  int id() const { return id_; }
  const std::string& def_id() const { return def_.id; }
  const std::string& name() const { return def_.name; }

  int hp() const { return hp_; }
  int max_hp() const { return max_hp_; }
  int block() const { return block_; }
  bool alive() const { return hp_ > 0; }

  void GainBlock(int amount);
  // 回合开始清盾，返回是否清掉。
  bool ClearBlock();

  // 受到伤害。敌人没有力量/虚弱加成，amount 直接进公式。
  DamageResult TakeDamage(int amount, bool bypass_block);

  void AddStatus(const StatusId& id, int stacks);
  int Status(const StatusId& id) const;
  // 直接设值（0 表示移除）。"引爆"消耗全部中毒层数时用。
  void SetStatus(const StatusId& id, int stacks);
  void DecayStatusesAtTurnEnd();

  // 当前意图。玩家在操作前看到的就是它。
  const Intent& intent() const { return intent_; }
  void SetIntent(const Intent& intent) { intent_ = intent; }

  // 读取配置，EnemyAI 需要按规则表决策。
  const EnemyDef& def() const { return def_; }

  // 只读状态表。BattleManager 生成快照时需要遍历，不能通过它改值。
  const std::map<StatusId, int>& statuses() const { return statuses_; }

 private:
  int id_ = kNoEnemy;
  const EnemyDef& def_;  // 引用配置，不拥有（配置的生命周期比战斗长）
  int hp_ = 1;
  int max_hp_ = 1;
  int block_ = 0;
  std::map<StatusId, int> statuses_;
  Intent intent_;
};

}  // namespace ccg
