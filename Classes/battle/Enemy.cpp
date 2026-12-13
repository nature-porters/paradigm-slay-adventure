// =============================================================================
// 文件：Classes/battle/Enemy.cpp
// 模块：battle（敌人）
// 所有者：A
//
// 敌人的数值逻辑。和 Player 的区别只有两点：
//   1. 敌人不吃力量/虚弱，受到的就是最终值；
//   2. 敌人没有能量，所以没有能量相关方法。
// =============================================================================
#include "battle/Enemy.h"

#include <algorithm>

#include "battle/StatusEffect.h"

namespace ccg {

Enemy::Enemy(int id, const EnemyDef& def)
    : id_(id), def_(def), hp_(def.max_hp), max_hp_(def.max_hp) {}

void Enemy::GainBlock(int amount) {
  if (amount <= 0) {
    return;
  }
  block_ += amount;
}

bool Enemy::ClearBlock() {
  if (block_ == 0) {
    return false;
  }
  block_ = 0;
  return true;
}

DamageResult Enemy::TakeDamage(int amount, bool bypass_block) {
  DamageResult result;
  if (amount <= 0) {
    return result;
  }

  if (bypass_block) {
    result.final_damage = amount;
    result.blocked = 0;
    result.hp_loss = amount;
  } else {
    result = ResolveDamage(amount, 0, false, block_);
    block_ -= result.blocked;
  }

  hp_ -= result.hp_loss;
  if (hp_ < 0) {
    hp_ = 0;
  }
  return result;
}

void Enemy::AddStatus(const StatusId& id, int stacks) {
  StatusEffect::Apply(&statuses_, id, stacks);
}

int Enemy::Status(const StatusId& id) const {
  const auto it = statuses_.find(id);
  return it == statuses_.end() ? 0 : it->second;
}

void Enemy::SetStatus(const StatusId& id, int stacks) {
  if (stacks <= 0) {
    statuses_.erase(id);
  } else {
    statuses_[id] = stacks;
  }
}

void Enemy::DecayStatusesAtTurnEnd() { StatusEffect::Decay(&statuses_); }

}  // namespace ccg
