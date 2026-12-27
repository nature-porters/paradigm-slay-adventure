// =============================================================================
// 文件：Classes/cards/Card.h
// 模块：cards（卡牌）
// 所有者：B
// 消费者：B 的 CardManager / DeckManager，A 的 BattleManager
//
// 一张牌 = 静态数据（名字、费用、类型、描述）+ 一串效果。
// 战斗中真正被抽到手里的是 CardInstance（见 DeckManager.h），
// 它只存 instance_id 和 def_id；需要完整信息时用 def_id 回卡池查。
//
// 为什么这样拆：
//   牌堆里可能有 5 张"打击"，它们是 5 个不同的实例（instance_id 不同），
//   但共享同一份定义。分开存可以省内存，也方便"这张牌被升级/减费"。
// =============================================================================
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "cards/CardEffect.h"
#include "common/Types.h"

namespace ccg {

class Card {
 public:
  Card(std::string def_id, std::string name, CardType type, int cost,
       TargetType target, bool exhaust, bool unplayable,
       std::string description, Rarity rarity = Rarity::kCommon);
  virtual ~Card() = default;

  const std::string& def_id() const { return def_id_; }
  const std::string& name() const { return name_; }
  CardType type() const { return type_; }
  int cost() const { return cost_; }
  TargetType target_type() const { return target_; }
  bool exhausts() const { return exhaust_; }

  // 状态牌/诅咒：不能主动打出，只能被弃掉或消耗。
  bool unplayable() const { return unplayable_; }

  const std::string& description() const { return description_; }

  // 稀有度：战斗抽牌 / 商店定价 / 奖励加权都会用到。
  Rarity rarity() const { return rarity_; }

  // 加一个效果。只在 CardFactory 构造卡牌时调用。
  void AddEffect(std::unique_ptr<CardEffect> effect);

  // 打出这张牌：按顺序执行所有效果。
  // 由 BattleManager 在"扣能量、移出手牌"之后调用。
  //
  // 默认实现就是遍历 effects_ 逐个 Execute。
  // 子类一般不需要重写，除非有特殊逻辑（比如能力牌）。
  virtual void Apply(BattleContext& ctx, int owner_id,
                     const CardTarget& target) const;
  // 深拷贝当前卡牌及其所有效果
  virtual std::unique_ptr<Card> Clone() const;

  // 生成完整描述（如果 description_ 为空，用效果拼一个）。
  std::string Describe() const;

 private:
  std::string def_id_;
  std::string name_;
  CardType type_;
  int cost_;
  TargetType target_;
  bool exhaust_;
  bool unplayable_;
  std::string description_;
  Rarity rarity_ = Rarity::kCommon;
  std::vector<std::unique_ptr<CardEffect>> effects_;
};

// -----------------------------------------------------------------------------
// 三种卡牌子类
//
// 它们目前没有额外逻辑，存在的意义是：
//   1. 让"攻击/技能/能力"在类型系统里有区分，以后要加差异（比如能力牌
//      打出后不进入任何牌堆）时有地方放；
//   2. 答辩时能讲清"继承用在哪、为什么"。
// -----------------------------------------------------------------------------

class AttackCard : public Card {
 public:
  using Card::Card;  // 直接复用基类构造函数
};

class SkillCard : public Card {
 public:
  using Card::Card;
};

// 能力牌：打出后本场持续，不进入弃牌堆/消耗堆。
// BattleManager 根据 type() == kPower 做这个判断。
class PowerCard : public Card {
 public:
  using Card::Card;
};

}  // namespace ccg
