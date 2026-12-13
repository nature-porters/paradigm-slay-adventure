// =============================================================================
// 文件：Classes/battle/EnemyAI.h
// 模块：battle（敌人决策）
// 所有者：A
// 消费者：A 的 BattleManager
//
// 职责：根据敌人的规则表和当前战况，算出"下一步做什么"。
//
// 为什么单独一个类：
//   决策逻辑（按血量/轮数选意图）和结算逻辑（真的打出去）是两件事。
//   分开后 Decide() 可以是纯函数——不修改任何状态，单元测试很好写。
// =============================================================================
#pragma once

#include "battle/Enemy.h"
#include "battle/GameState.h"

namespace ccg {

class EnemyAI {
 public:
  explicit EnemyAI(const EnemyDef& def) : def_(def) {}

  // 计算这个敌人当前应该用的意图。
  //
  // 参数：
  //   self  : 敌人自己（要读血量百分比）
  //   state : 当前战斗快照（要读轮数、存活敌人数量、玩家血量）
  //
  // 返回：命中的第一条规则的意图。规则表最后一条必须是 kAlways，
  //       所以正常情况下一定能返回。
  //
  // 这个函数**不修改任何状态**，也不消耗随机数——同样的输入永远同样输出。
  // 这样"重算意图"可以随便调用，不会影响联机一致性。
  Intent Decide(const Enemy& self, const GameState& state) const;

 private:
  // 判断一条规则的条件是否满足。
  bool Match(const IntentCondition& cond, const Enemy& self,
             const GameState& state) const;

  const EnemyDef& def_;  // 引用配置，不拥有
};

}  // namespace ccg
