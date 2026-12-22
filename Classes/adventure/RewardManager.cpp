// =============================================================================
// 文件：Classes/adventure/RewardManager.cpp
// 负责人：C
//
// 战后奖励的抽取与写回：
//   1. 从卡池/遗物池抽候选（不重复、确定性随机）；
//   2. 把玩家选中的牌/遗物写回 RunState。
//
// 随机源：Rng(run.seed + run.floor)，保证"同一个种子 + 同一层"
// 抽到的候选一致（docs/04-C 第 5 节）。
// =============================================================================
#include "adventure/RewardManager.h"

#include <algorithm>
#include <utility>

#include "adventure/RunManager.h"  // 为了拿到 RunState 的完整定义
#include "common/Rng.h"

namespace ccg {

void RewardManager::SetCardPool(std::vector<CardDefId> pool) {
  card_pool_ = std::move(pool);
}

void RewardManager::SetRelicPool(std::vector<RelicDefId> pool) {
  relic_pool_ = std::move(pool);
}

std::vector<CardDefId> RewardManager::RollCardChoices(const RunState& run,
                                                      int count) {
  Rng rng(run.seed + run.floor);

  std::vector<CardDefId> pool;
  for (const auto& card : card_pool_) {
    // 只出现本角色卡池里、还没加入当前牌组的牌。
    if (std::find(run.deck.begin(), run.deck.end(), card) == run.deck.end()) {
      pool.push_back(card);
    }
  }
  rng.Shuffle(pool);  // 洗牌后取前 count 个，天然不重复

  if (count < 0) count = 0;
  if (count > static_cast<int>(pool.size())) count = static_cast<int>(pool.size());
  return std::vector<CardDefId>(pool.begin(), pool.begin() + count);
}

std::vector<RelicDefId> RewardManager::RollRelicChoices(const RunState& run,
                                                        int count) {
  Rng rng(run.seed + run.floor);

  // 先排除已经拥有的遗物，再洗牌抽取。
  std::vector<RelicDefId> available;
  for (const auto& relic : relic_pool_) {
    if (std::find(run.relics.begin(), run.relics.end(), relic) ==
        run.relics.end()) {
      available.push_back(relic);
    }
  }
  rng.Shuffle(available);

  if (count < 0) count = 0;
  if (count > static_cast<int>(available.size())) {
    count = static_cast<int>(available.size());
  }
  return std::vector<RelicDefId>(available.begin(), available.begin() + count);
}

bool RewardManager::ApplyCardChoice(RunState* run, const CardDefId& card) {
  if (run == nullptr || card.empty()) return false;
  run->deck.push_back(card);
  return true;
}

bool RewardManager::ApplyRelicChoice(RunState* run, const RelicDefId& relic) {
  if (run == nullptr || relic.empty()) return false;
  // 已经拥有就拒绝，避免重复。
  if (std::find(run->relics.begin(), run->relics.end(), relic) !=
      run->relics.end()) {
    return false;
  }
  run->relics.push_back(relic);
  return true;
}

bool RewardManager::RemoveCard(RunState* run, const CardDefId& card) {
  if (run == nullptr) return false;
  auto it = std::find(run->deck.begin(), run->deck.end(), card);
  if (it == run->deck.end()) return false;
  run->deck.erase(it);
  return true;
}

}  // namespace ccg
