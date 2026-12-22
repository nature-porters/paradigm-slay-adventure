// =============================================================================
// 文件：Classes/adventure/ShopManager.h
// 模块：adventure（商店）
// 所有者：C
// 消费者：C 的 RunManager，D 的 ShopScene
//
// 职责：休息节点进入商店时的商品刷新与购买结算。
//   - RollStock：随机刷 3 张卡 + 1 件遗物（遗物自动排除已拥有的）；
//   - BuyCard / BuyRelic：金币足够才扣钱并写回 RunState。
//
// 与 RewardManager 一样，卡池/遗物池由外部（RunManager 开局时）设置，
// 这里不依赖 CardManager / RelicManager，避免冒险模块反向依赖内容模块。
//
// 随机性：Rng(run.seed + run.floor)，保证"同一个种子 + 同一个节点"
// 刷出的商品一致，方便测试和演示。
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

struct RunState;  // 前向声明，避免和 RunManager.h 循环 include

// 一次商店刷新出的商品：三张卡 + 一件遗物。
struct ShopStock {
  std::vector<CardDefId> cards;  // 最多 kShopCardCount 张
  RelicDefId relic;              // 空串表示遗物已全部拥有
};

class ShopManager {
 public:
  ShopManager() = default;

  // 设置候选池。RunManager 开局时按角色调用一次。
  void SetCardPool(std::vector<CardDefId> pool);
  void SetRelicPool(std::vector<RelicDefId> pool);

  // 刷新商品：卡牌从卡池抽 kShopCardCount 张（不重复），
  // 遗物从遗物池抽 kShopRelicCount 件（排除已拥有）。池子不够时返回全部。
  ShopStock RollStock(const RunState& run) const;

  int CardPrice() const { return kShopCardPrice; }
  int RelicPrice() const { return kShopRelicPrice; }

  // 购买：金币足够才扣钱并写回。失败返回 false（金币不足 / 空 id / 已拥有）。
  bool BuyCard(RunState* run, const CardDefId& card);
  bool BuyRelic(RunState* run, const RelicDefId& relic);

 private:
  std::vector<CardDefId> card_pool_;
  std::vector<RelicDefId> relic_pool_;
};

}  // namespace ccg
