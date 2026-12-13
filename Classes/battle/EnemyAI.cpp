// =============================================================================
// 文件：Classes/battle/EnemyAI.cpp
// 模块：battle（敌人决策）
// 所有者：A
//
// 按 EnemyDef.rules 的顺序取第一条命中的意图。
// 这个文件是纯函数：不修改任何状态、不取随机数，所以可以放心重复调用。
//
// 规则来源：
//   "按血量阈值切换行为"是《杀戮尖塔》敌人设计的常见做法，
//   这里只借鉴思路，规则数据由 C 的 enemies.json 提供。
// =============================================================================
#include "battle/EnemyAI.h"

namespace ccg {

Intent EnemyAI::Decide(const Enemy& self, const GameState& state) const {
  for (const IntentRule& rule : def_.rules) {
    if (Match(rule.condition, self, state)) {
      return rule.intent;
    }
  }

  // 兜底：校验器要求最后一条必须是 kAlways，正常不会走到这里。
  // 真的走到说明配置有错，用一个固定攻击保证战斗还能继续。
  Intent fallback;
  fallback.kind = "attack";
  fallback.damage = 5;
  fallback.label = "攻击";
  return fallback;
}

bool EnemyAI::Match(const IntentCondition& cond, const Enemy& self,
                    const GameState& state) const {
  switch (cond.kind) {
    case IntentCondition::Kind::kAlways:
      return true;

    case IntentCondition::Kind::kHpBelowPct: {
      // 用整数比较避免浮点误差：hp / max_hp < value / 100
      //   <=> hp * 100 < value * max_hp
      return self.hp() * 100 < cond.value * self.max_hp();
    }

    case IntentCondition::Kind::kRoundAtLeast:
      return state.round >= cond.value;

    case IntentCondition::Kind::kEnemyCountAtMost: {
      int alive = 0;
      for (const EnemySnapshot& enemy : state.enemies) {
        if (enemy.hp > 0) {
          ++alive;
        }
      }
      return alive <= cond.value;
    }
  }
  return false;
}

}  // namespace ccg
