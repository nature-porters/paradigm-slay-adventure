// =============================================================================
// 文件：Classes/cards/CardFactory.h
// 模块：cards（卡牌构建）
// 所有者：B
// 消费者：B 的 CardManager
//
// 作用：把 JSON 读出来的"数据"变成"对象"。
//
// 为什么要工厂：
//   卡牌和效果都是多态的（AttackCard/SkillCard/PowerCard，
//   DamageEffect/BlockEffect/...）。如果让加载器直接 new 各种子类，
//   加载器就会依赖所有子类；工厂把"字符串 kind -> 具体类"的映射
//   收在一处，加新效果只改工厂。
//
// 注意：这里只负责"造对象"，不负责"读文件"。读文件在 CardManager。
// =============================================================================
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "cards/Card.h"
#include "cards/CardEffect.h"
#include "common/Types.h"

namespace ccg {

// 一条效果配置，对应 cards.json 里 effects 数组的一项。
struct EffectDef {
  std::string kind;  // "damage" / "block" / "apply_status" / "draw" /
                     // "gain_energy" / "heal" / "consume_status"
  int amount = 0;
  int times = 1;
  std::string target;  // "self" / "single_enemy" / "all_enemies"
  std::string status;  // 状态 id，仅 apply_status / consume_status 使用
  int stacks = 0;
  int per_stack = 0;
};

// 一张卡的完整配置，对应 cards.json 里的一项。
struct CardDef {
  std::string id;
  std::string name;
  std::string text;  // 展示用描述
  CardType type = CardType::kAttack;
  TargetType target = TargetType::kNone;
  int cost = 1;
  Rarity rarity = Rarity::kCommon;  // 稀有度：定价/加权/战斗抽牌
  bool exhaust = false;
  bool unplayable = false;
  std::vector<EffectDef> effects;
};

class CardFactory {
 public:
  // 按 kind 创建效果对象。未知 kind 返回 nullptr（由调用方报错）。
  static std::unique_ptr<CardEffect> CreateEffect(const EffectDef& def);

  // 按配置创建卡牌对象。
  // 会根据 type 选择 AttackCard / SkillCard / PowerCard。
  static std::unique_ptr<Card> CreateCard(const CardDef& def);
};

}  // namespace ccg
