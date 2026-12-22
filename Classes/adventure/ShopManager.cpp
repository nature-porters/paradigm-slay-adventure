// =============================================================================
// 文件：Classes/adventure/ShopManager.cpp
// 负责人：C
//
// 商店的商品刷新与购买结算：
//   1. RollStock 从卡池/遗物池抽候选（不重复、确定性随机）；
//   2. BuyCard / BuyRelic 校验金币后扣钱并写回 RunState。
//
// 随机源：Rng(run.seed + run.floor)，与 RewardManager 一致。
// =============================================================================
#include "adventure/ShopManager.h"

#include <algorithm>
#include <utility>

#include "adventure/RunManager.h"  // RunState 完整定义
#include "common/Rng.h"

namespace ccg {

void ShopManager::SetCardPool(std::vector<CardDefId> pool) {
  card_pool_ = std::move(pool);
}

void ShopManager::SetRelicPool(std::vector<RelicDefId> pool) {
  relic_pool_ = std::move(pool);
}

ShopStock ShopManager::RollStock(const RunState& run) const {
  ShopStock stock;
  Rng rng(run.seed + run.floor);

  // 卡牌：洗牌后取前 kShopCardCount 张，天然不重复。
  std::vector<CardDefId> cards = card_pool_;
  rng.Shuffle(cards);
  int n = static_cast<int>(cards.size());
  if (n > kShopCardCount) n = kShopCardCount;
  stock.cards.assign(cards.begin(), cards.begin() + n);

  // 遗物：排除已拥有的，再洗牌取 1 件。
  std::vector<RelicDefId> available;
  for (const auto& relic : relic_pool_) {
    if (std::find(run.relics.begin(), run.relics.end(), relic) ==
        run.relics.end()) {
      available.push_back(relic);
    }
  }
  if (!available.empty()) {
    rng.Shuffle(available);
    stock.relic = available.front();
  }
  return stock;
}

bool ShopManager::BuyCard(RunState* run, const CardDefId& card) {
  if (run == nullptr || card.empty()) return false;
  if (run->gold < kShopCardPrice) return false;
  run->gold -= kShopCardPrice;
  run->deck.push_back(card);
  return true;
}

bool ShopManager::BuyRelic(RunState* run, const RelicDefId& relic) {
  if (run == nullptr || relic.empty()) return false;
  if (run->gold < kShopRelicPrice) return false;
  if (std::find(run->relics.begin(), run->relics.end(), relic) !=
      run->relics.end()) {
    return false;  // 已拥有
  }
  run->gold -= kShopRelicPrice;
  run->relics.push_back(relic);
  return true;
}

}  // namespace ccg
