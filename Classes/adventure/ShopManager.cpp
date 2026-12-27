// =============================================================================
// 文件：Classes/adventure/ShopManager.cpp
// 负责人：C
//
// 商店的商品刷新与购买结算：
//   1. RollStock 从卡池/遗物池按稀有度加权抽候选（不重复、确定性随机）；
//   2. BuyCard / BuyRelic 按稀有度定价，校验金币后扣钱并写回 RunState。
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

void ShopManager::SetCardRarity(std::map<CardDefId, Rarity> rarity) {
  card_rarity_ = std::move(rarity);
}

void ShopManager::SetRelicRarity(std::map<RelicDefId, Rarity> rarity) {
  relic_rarity_ = std::move(rarity);
}

Rarity ShopManager::CardRarity(const CardDefId& card) const {
  auto it = card_rarity_.find(card);
  return it == card_rarity_.end() ? Rarity::kCommon : it->second;
}

Rarity ShopManager::RelicRarity(const RelicDefId& relic) const {
  auto it = relic_rarity_.find(relic);
  return it == relic_rarity_.end() ? Rarity::kCommon : it->second;
}

int ShopManager::CardPrice(const CardDefId& card) const {
  return CardPriceByRarity(CardRarity(card));
}

int ShopManager::RelicPrice(const RelicDefId& relic) const {
  return RelicPriceByRarity(RelicRarity(relic));
}

ShopStock ShopManager::RollStock(const RunState& run) const {
  ShopStock stock;
  Rng rng(run.seed + run.floor);

  // 卡牌：按稀有度加权抽 kShopCardCount 张，不重复。
  stock.cards = rng.WeightedDraw(card_pool_, [this](const CardDefId& id) {
    return CardWeightByRarity(CardRarity(id));
  }, kShopCardCount);
  for (const auto& card : stock.cards) {
    stock.card_prices.push_back(CardPrice(card));
  }

  // 遗物：排除已拥有的，再按稀有度加权抽 1 件。
  std::vector<RelicDefId> available;
  for (const auto& relic : relic_pool_) {
    if (std::find(run.relics.begin(), run.relics.end(), relic) ==
        run.relics.end()) {
      available.push_back(relic);
    }
  }
  if (!available.empty()) {
    auto picked = rng.WeightedDraw(available, [this](const RelicDefId& id) {
      return RelicWeightByRarity(RelicRarity(id));
    }, 1);
    stock.relic = picked.front();
    stock.relic_price = RelicPrice(stock.relic);
  }
  return stock;
}

bool ShopManager::BuyCard(RunState* run, const CardDefId& card) {
  if (run == nullptr || card.empty()) return false;
  const int price = CardPrice(card);
  if (run->gold < price) return false;
  run->gold -= price;
  run->deck.push_back(card);
  return true;
}

bool ShopManager::BuyRelic(RunState* run, const RelicDefId& relic) {
  if (run == nullptr || relic.empty()) return false;
  if (std::find(run->relics.begin(), run->relics.end(), relic) !=
      run->relics.end()) {
    return false;  // 已拥有
  }
  const int price = RelicPrice(relic);
  if (run->gold < price) return false;
  run->gold -= price;
  run->relics.push_back(relic);
  run->equipped_relics.push_back(relic);  // 新买到的遗物默认装备
  return true;
}

}  // namespace ccg
