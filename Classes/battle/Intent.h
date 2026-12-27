// =============================================================================
// 文件：Classes/battle/Intent.h
// 模块：battle（敌人意图）
// 所有者：A
// 消费者：A 的 EnemyAI / BattleManager，D 的 BattleScene
//
// 敌人意图 = "这个敌人下回合准备干什么"。玩家在操作前就能看到，
// 这是卡牌游戏的核心信息，也是验收项 R6 的要求。
//
// 为什么单独一个文件而不是塞进 Enemy.h：
//   Intent 是值类型，会被复制进 GameState、被比较、被序列化；
//   Enemy 是有状态的运行时对象。分开后依赖更清楚。
// =============================================================================
#pragma once

#include <string>

#include "common/Types.h"

namespace ccg {

struct Intent {
  // 行为类型，用字符串是为了和 JSON 直接对应：
  //   "attack"        纯攻击
  //   "attack_defend" 攻击 + 自己加护盾
  //   "defend"        只加护盾
  //   "buff"          给自己上正面状态
  //   "debuff"        给玩家上负面状态
  std::string kind;

  int damage = 0;  // 单段伤害（已经算好，不再吃力量/虚弱）
  int hits = 1;    // 段数；damage × hits 才是总伤害
  int block = 0;   // 执行时给自己加多少护盾

  std::string status;  // 要施加的状态 id
  int stacks = 0;      // 状态层数

  // 打哪个玩家。kNoPlayer(-1) 表示"由引擎按规则选"：
  // 选血量最低的存活玩家，血量相同取 id 小的。
  int target_player = kNoPlayer;

  // 中文名，UI 显示用，例如"酸液喷射"。没填时 UI 用 kind 兜底。
  std::string label;

  // 生成给玩家看的一行描述，例如：
  //   "攻击 8×2" / "防御 +6" / "攻击 5 + 防御 5" / "施加 3 层中毒"
  // 实现放在 src/battle/Intent.cpp。
  std::string Describe() const;

  // 判断两个意图是否相同。
  //
  // 用途：BattleManager 每次结算后重算意图，只有"变了"才发
  // kEnemyIntentChanged 事件。没有这个比较，UI 每回合都会闪一下。
  bool operator==(const Intent& other) const;
  bool operator!=(const Intent& other) const { return !(*this == other); }
};

}  // namespace ccg
