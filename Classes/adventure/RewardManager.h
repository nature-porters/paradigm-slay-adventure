// =============================================================================
// 文件：Classes/adventure/RewardManager.h
// 模块：adventure（战后奖励）
// 所有者：C
// 消费者：C 的 RunManager，D 的 RewardScene
//
// 职责：
//   1. 战斗胜利后抽 3 张候选牌（或 1 件遗物）；
//   2. 把玩家选中的牌/遗物写回 RunState。
//
// 为什么奖励池由外部设置：
//   奖励要"按角色卡池抽"，但 RewardManager 不应该依赖 CardManager
//   （那会让冒险模块反向依赖卡牌模块）。所以 RunManager 在开局时
//   把该角色的卡池/遗物池塞进来，这里只负责随机抽取。
//
// 随机性：用 run.seed + run.floor 派生，保证"同一个种子、同一层"
// 抽到的奖励一致，方便测试和演示。
// =============================================================================
#pragma once

#include <map>
#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

struct RunState;  // 前向声明，避免和 RunManager.h 循环 include

class RewardManager {
 public:
  RewardManager() = default;

  // 设置候选池。RunManager 开局时按角色调用一次。
  void SetCardPool(std::vector<CardDefId> pool);
  void SetRelicPool(std::vector<RelicDefId> pool);

  // 设置稀有度表。RunManager 开局时调用，加权抽取用。
  void SetCardRarity(std::map<CardDefId, Rarity> rarity);
  void SetRelicRarity(std::map<RelicDefId, Rarity> rarity);

  // 按稀有度加权抽 count 张候选牌（一般 3 张），不重复。
  // 池子不够时返回全部，不报错。
  std::vector<CardDefId> RollCardChoices(const RunState& run, int count);

  // 按稀有度加权抽 count 件候选遗物，自动排除已经拥有的。
  std::vector<RelicDefId> RollRelicChoices(const RunState& run, int count);

  // 玩家选中后写回：
  //   ApplyCardChoice  -> run->deck 追加
  //   ApplyRelicChoice -> run->relics 追加
  bool ApplyCardChoice(RunState* run, const CardDefId& card);
  bool ApplyRelicChoice(RunState* run, const RelicDefId& relic);

  // 休息节点删牌：从牌组里移除一张同名卡。
  // 返回 false 表示牌组里没有这张牌。
  bool RemoveCard(RunState* run, const CardDefId& card);

 private:
  Rarity CardRarity(const CardDefId& card) const;
  Rarity RelicRarity(const RelicDefId& relic) const;

  std::vector<CardDefId> card_pool_;
  std::vector<RelicDefId> relic_pool_;
  std::map<CardDefId, Rarity> card_rarity_;
  std::map<RelicDefId, Rarity> relic_rarity_;
};

}  // namespace ccg
