// =============================================================================
// 文件：Classes/battle/DamageCalc.h
// 模块：battle（伤害公式）
// 所有者：A
// 消费者：A 的 BattleManager、B 的卡牌预览、测试
//
// 这个文件是"伤害怎么算"的唯一答案。
//
// 为什么用 inline 函数而不是普通声明：
//   如果只在 .cpp 里实现，UI 想显示"预计造成 9 点伤害"时只能自己再算一遍，
//   迟早和结算不一致。写成 inline，UI 和结算调的是同一份代码。
//
// 公式（详见 docs/09-规则裁决.md）：
//   raw     = max(0, base + strength)
//   final   = 攻击方虚弱 ? floor(raw * 0.75) : raw
//   blocked = min(目标护盾, final)
//   hp_loss = final - blocked
//
// 顺序不能换：先加力量，再乘虚弱；先扣护盾，再扣血。
// =============================================================================
#pragma once

#include <algorithm>

#include "common/Types.h"

namespace ccg {

// 一次命中的结算结果。
// 拆成三个数是为了让 UI 能分别显示"被挡了多少 / 掉了多少"，
// 也方便测试逐项断言。
struct DamageResult {
  int final_damage = 0;  // 虚弱之后、护盾之前的数值（飘字用这个）
  int blocked = 0;       // 被护盾吸收的部分
  int hp_loss = 0;       // 实际掉的血
};

// 计算一次命中。多段攻击（times > 1）必须每段单独调用一次，
// 因为每段都要重新和"当前的护盾"交互：
//   6×3 打 10 护盾 -> 第 1 段吃 6（盾剩 4），第 2 段吃 4 掉 2 血，第 3 段掉 6 血。
inline DamageResult ResolveDamage(int base, int strength, bool attacker_weak,
                                  int target_block) {
  int raw = base + strength;
  if (raw < 0) raw = 0;  // 力量为负时，伤害最低为 0，不能变成治疗

  if (attacker_weak) {
    raw = (raw * 3) / 4;  // ×0.75 向下取整（整数除法天然向下取整）
  }

  const int block = std::max(0, target_block);
  DamageResult out;
  out.final_damage = raw;
  out.blocked = std::min(raw, block);
  out.hp_loss = raw - out.blocked;
  return out;
}

// 中毒结算伤害：直接等于层数，且**完全无视护盾**。
// 单独一个函数是为了让"中毒穿盾"这件事在代码里有明确落点，
// 答辩时能直接指出来。
inline int PoisonTickDamage(int stacks) { return std::max(0, stacks); }

// 中毒结算后的剩余层数：跳完伤害减 1，最低 0。
inline int PoisonAfterTick(int stacks) {
  return std::max(0, stacks - kPoisonDecayPerTurn);
}

}  // namespace ccg
