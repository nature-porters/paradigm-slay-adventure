// =============================================================================
// 文件：Classes/cards/CardEffect.h
// 模块：cards（卡牌效果）
// 所有者：B
// 消费者：B 的 Card / CardFactory，A 的 BattleManager
//
// 一个"效果"就是一件小事：造成伤害、加护盾、上毒、抽牌、加能量、回血、
// 消耗中毒层数。
//
// 为什么用多态而不是一个大 switch：
//   加一种新效果（比如"吸血"）只需要加一个子类 + 工厂里一行，
//   Card::Apply 和 BattleManager 都不用改。
//
// 约束（很重要）：
//   Execute 里只能通过 BattleContext 改战斗状态，
//   不能直接拿 Player*/Enemy* 改数值，也不能发网络消息。
// =============================================================================
#pragma once

#include <string>
#include <memory>

#include "common/Interfaces.h"
#include "common/Types.h"

namespace ccg {

// 一次出牌的目标。没有目标时两个字段都是 -1。
struct CardTarget {
  int enemy_id = kNoEnemy;    // 指向哪个敌人
  int player_id = kNoPlayer;  // 指向哪个玩家（治疗/增益用）
};

// 效果基类。
class CardEffect {
 public:
  virtual ~CardEffect() = default;

  // 执行效果。
  //   ctx    : 战斗上下文（唯一能改状态的入口）
  //   owner  : 出牌者 id（伤害归属、抽牌给谁）
  //   target : 目标（可能为空）
  virtual void Execute(BattleContext& ctx, int owner_id,
                       const CardTarget& target) const = 0;

  // 生成中文描述，用于卡牌详情/日志。例如"造成 6 点伤害"。
  virtual std::string Describe() const = 0;
  // 深拷贝当前效果
  virtual std::unique_ptr<CardEffect> Clone() const = 0;
};

// 直接伤害。times > 1 时由 BattleContext 分段结算。
class DamageEffect : public CardEffect {
 public:
  DamageEffect(int amount, int times) : amount_(amount), times_(times) {}
  void Execute(BattleContext& ctx, int owner_id,
               const CardTarget& target) const override;
  std::string Describe() const override;
  std::unique_ptr<CardEffect> Clone() const override;

 private:
  int amount_;
  int times_;
};

// 获得护盾。
class BlockEffect : public CardEffect {
 public:
  explicit BlockEffect(int amount) : amount_(amount) {}
  void Execute(BattleContext& ctx, int owner_id,
               const CardTarget& target) const override;
  std::string Describe() const override;
  std::unique_ptr<CardEffect> Clone() const override;

 private:
  int amount_;
};

// 施加中毒。层数累加。
class PoisonEffect : public CardEffect {
 public:
  explicit PoisonEffect(int stacks) : stacks_(stacks) {}
  void Execute(BattleContext& ctx, int owner_id,
               const CardTarget& target) const override;
  std::string Describe() const override;
  std::unique_ptr<CardEffect> Clone() const override;

 private:
  int stacks_;
};

// 抽牌。
class DrawEffect : public CardEffect {
 public:
  explicit DrawEffect(int count) : count_(count) {}
  void Execute(BattleContext& ctx, int owner_id,
               const CardTarget& target) const override;
  std::string Describe() const override;
  std::unique_ptr<CardEffect> Clone() const override;

 private:
  int count_;
};

// 获得能量。
class EnergyEffect : public CardEffect {
 public:
  explicit EnergyEffect(int amount) : amount_(amount) {}
  void Execute(BattleContext& ctx, int owner_id,
               const CardTarget& target) const override;
  std::string Describe() const override;
  std::unique_ptr<CardEffect> Clone() const override;

 private:
  int amount_;
};

// 回复生命。
class HealEffect : public CardEffect {
 public:
  explicit HealEffect(int amount) : amount_(amount) {}
  void Execute(BattleContext& ctx, int owner_id,
               const CardTarget& target) const override;
  std::string Describe() const override;
  std::unique_ptr<CardEffect> Clone() const override;

 private:
  int amount_;
};

// 消耗目标全部中毒层数，每层造成 per_stack 伤害。
// 这是毒刃的专属机制（"引爆"）。
class ConsumePoisonEffect : public CardEffect {
 public:
  explicit ConsumePoisonEffect(int per_stack) : per_stack_(per_stack) {}
  void Execute(BattleContext& ctx, int owner_id,
               const CardTarget& target) const override;
  std::string Describe() const override;
  std::unique_ptr<CardEffect> Clone() const override;

 private:
  int per_stack_;
};

}  // namespace ccg
