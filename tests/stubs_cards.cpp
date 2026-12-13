// =============================================================================
// 文件：tests/stubs_cards.cpp
// 用途：**仅用于 A 的端到端测试**，不参与正式构建。
//
// 为什么需要它：
//   BattleManager 依赖 B 的 DeckManager / CardManager。B 还没写完时，
//   A 想验证"开局 -> 出牌 -> 结束回合 -> 胜负"整条链路，就需要一个最小替身。
//
// 注意：
//   - 这些实现只覆盖测试用到的行为，不是正式实现；
//   - B 的 DeckManager.cpp / CardManager.cpp 写好后，本文件应删除；
//   - 它不放进 Classes/，避免和 B 的真实实现重复定义。
// =============================================================================
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "cards/Card.h"
#include "cards/CardEffect.h"
#include "cards/CardManager.h"
#include "cards/DeckManager.h"
#include "common/Rng.h"

namespace ccg {

// -----------------------------------------------------------------------------
// CardManager 替身：内置 4 张测试卡
// -----------------------------------------------------------------------------
bool CardManager::LoadFromJson(const std::string& path, std::string* error) {
  (void)path;
  (void)error;
  prototypes_.clear();

  auto add = [this](std::unique_ptr<Card> card) {
    prototypes_[card->def_id()] = std::move(card);
  };

  {
    auto card = std::make_unique<AttackCard>(
        "strike", "打击", CardType::kAttack, 1, TargetType::kSingleEnemy,
        false, false, "造成 6 点伤害。");
    card->AddEffect(std::make_unique<DamageEffect>(6, 1));
    add(std::move(card));
  }
  {
    auto card = std::make_unique<SkillCard>(
        "defend", "防御", CardType::kSkill, 1, TargetType::kSelf, false, false,
        "获得 5 点护盾。");
    card->AddEffect(std::make_unique<BlockEffect>(5));
    add(std::move(card));
  }
  {
    auto card = std::make_unique<SkillCard>(
        "poison_needle", "淬毒", CardType::kSkill, 1, TargetType::kSingleEnemy,
        false, false, "施加 3 层中毒。");
    card->AddEffect(std::make_unique<PoisonEffect>(3));
    add(std::move(card));
  }
  {
    auto card = std::make_unique<SkillCard>(
        "detonate", "引爆", CardType::kSkill, 1, TargetType::kSingleEnemy,
        false, false, "消耗全部中毒，每层 2 点伤害。");
    card->AddEffect(std::make_unique<ConsumePoisonEffect>(2));
    add(std::move(card));
  }
  return true;
}

const Card* CardManager::GetPrototype(const CardDefId& id) const {
  const auto it = prototypes_.find(id);
  return it == prototypes_.end() ? nullptr : it->second.get();
}

std::unique_ptr<Card> CardManager::Create(const CardDefId& id) const {
  (void)id;
  return nullptr;  // 测试不用，正式实现由 B 写
}

RejectReason CardManager::ValidatePlay(const Player& player,
                                       int card_instance_id,
                                       const CardTarget& target,
                                       const GameState& state) const {
  (void)player;
  (void)card_instance_id;
  (void)target;
  (void)state;
  return RejectReason::kNone;  // 测试里由 BattleManager 自己校验
}

std::vector<CardDefId> CardManager::CardsForCharacter(
    const CharacterId& id) const {
  (void)id;
  return AllCardIds();
}

std::vector<CardDefId> CardManager::AllCardIds() const {
  std::vector<CardDefId> ids;
  for (const auto& entry : prototypes_) {
    ids.push_back(entry.first);
  }
  return ids;
}

// -----------------------------------------------------------------------------
// DeckManager 替身：三堆 + 消耗堆的最小实现
// -----------------------------------------------------------------------------
void DeckManager::Init(const std::vector<CardDefId>& deck, CardManager& cards,
                       Rng& rng) {
  cards_ = &cards;
  rng_ = &rng;
  draw_.clear();
  hand_.clear();
  discard_.clear();
  exhaust_.clear();
  next_instance_id_ = 1;

  for (const CardDefId& id : deck) {
    CardInstance instance;
    instance.instance_id = next_instance_id_++;
    instance.def_id = id;
    draw_.push_back(instance);
  }
  rng.Shuffle(draw_);
}

bool DeckManager::Draw(int count) {
  for (int i = 0; i < count; ++i) {
    if (static_cast<int>(hand_.size()) >= kHandLimit) {
      return false;
    }
    if (draw_.empty()) {
      if (discard_.empty()) {
        return false;
      }
      ShuffleDiscardIntoDraw();
    }
    if (draw_.empty()) {
      return false;
    }
    hand_.push_back(draw_.front());
    draw_.erase(draw_.begin());
  }
  return true;
}

void DeckManager::DiscardHand() {
  discard_.insert(discard_.end(), hand_.begin(), hand_.end());
  hand_.clear();
}

bool DeckManager::Discard(int instance_id) {
  for (auto it = hand_.begin(); it != hand_.end(); ++it) {
    if (it->instance_id == instance_id) {
      discard_.push_back(*it);
      hand_.erase(it);
      return true;
    }
  }
  return false;
}

bool DeckManager::Exhaust(int instance_id) {
  for (auto it = hand_.begin(); it != hand_.end(); ++it) {
    if (it->instance_id == instance_id) {
      exhaust_.push_back(*it);
      hand_.erase(it);
      return true;
    }
  }
  return false;
}

bool DeckManager::RemoveFromHand(int instance_id) {
  for (auto it = hand_.begin(); it != hand_.end(); ++it) {
    if (it->instance_id == instance_id) {
      hand_.erase(it);
      return true;
    }
  }
  return false;
}

bool DeckManager::FindInHand(int instance_id, CardInstance* out) const {
  for (const CardInstance& instance : hand_) {
    if (instance.instance_id == instance_id) {
      if (out != nullptr) {
        *out = instance;
      }
      return true;
    }
  }
  return false;
}

void DeckManager::ShuffleDiscardIntoDraw() {
  draw_.insert(draw_.end(), discard_.begin(), discard_.end());
  discard_.clear();
  if (rng_ != nullptr) {
    rng_->Shuffle(draw_);
  }
}

}  // namespace ccg
