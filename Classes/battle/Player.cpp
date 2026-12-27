// =============================================================================
// 文件：Classes/battle/Player.cpp
// 模块：battle（玩家状态）
// 所有者：A
//
// 玩家数值的唯一入口。所有伤害都走 DamageCalc::ResolveDamage，
// 这里不写第二套公式。
// =============================================================================
#include "battle/Player.h"

#include <algorithm>

#include "battle/StatusEffect.h"
#include "cards/Character.h"

namespace ccg {

Player::Player(int id, const CharacterDef& def, DeckManager* deck)
    : id_(id),
      character_(def.id),
      hp_(def.max_hp),
      max_hp_(def.max_hp),
      max_energy_(def.max_energy),
      retain_block_(def.retain_block),
      deck_(deck) {}

void Player::GainBlock(int amount) {
  if (amount <= 0) {
    return;
  }
  block_ += amount;
}

void Player::SetHp(int hp) {
  hp_ = std::max(0, std::min(hp, max_hp_));
}

bool Player::ClearBlock() {
  // 铁壁的专属机制：回合开始不清盾。
  if (retain_block_ || block_ == 0) {
    return false;
  }
  block_ = 0;
  return true;
}

void Player::ResetEnergy() { energy_ = max_energy_; }

bool Player::SpendEnergy(int amount) {
  if (amount <= 0) {
    return true;
  }
  if (energy_ < amount) {
    return false;  // 不足时一分都不扣，这是 R3 的要求
  }
  energy_ -= amount;
  return true;
}

void Player::GainEnergy(int amount) {
  if (amount > 0) {
    energy_ += amount;
  }
}

DamageResult Player::TakeDamage(int amount, bool bypass_block) {
  DamageResult result;
  if (amount <= 0) {
    return result;
  }

  if (bypass_block) {
    // 中毒走这条：护盾完全不参与。
    result.final_damage = amount;
    result.blocked = 0;
    result.hp_loss = amount;
  } else {
    // 玩家受到敌人攻击时不吃自己的力量/虚弱，所以后两个参数传 0/false。
    result = ResolveDamage(amount, 0, false, block_);
    block_ -= result.blocked;
  }

  hp_ -= result.hp_loss;
  if (hp_ < 0) {
    hp_ = 0;
  }
  return result;
}

void Player::Heal(int amount) {
  if (amount <= 0) {
    return;
  }
  hp_ = std::min(max_hp_, hp_ + amount);
}

void Player::AddStatus(const StatusId& id, int stacks) {
  StatusEffect::Apply(&statuses_, id, stacks);
}

int Player::Status(const StatusId& id) const {
  const auto it = statuses_.find(id);
  return it == statuses_.end() ? 0 : it->second;
}

void Player::SetStatus(const StatusId& id, int stacks) {
  if (stacks <= 0) {
    statuses_.erase(id);
  } else {
    statuses_[id] = stacks;
  }
}

void Player::DecayStatusesAtTurnEnd() { StatusEffect::Decay(&statuses_); }

}  // namespace ccg
