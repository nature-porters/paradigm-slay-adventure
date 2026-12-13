// =============================================================================
// 文件：Classes/adventure/EventManager.cpp
// 负责人：C
//
// 处理三种非战斗节点：休息、宝箱、文本事件。
// 第一版故意简单：没有分支对话、没有条件判定，只保证能推进流程、能改状态。
// =============================================================================
#include "adventure/EventManager.h"

#include <algorithm>
#include <utility>

#include "adventure/RunManager.h"  // RunState 完整定义
#include "common/Rng.h"

namespace ccg {

namespace {

// 随机给一件玩家还没有的遗物。成功（给了）返回 true，全拿过返回 false。
bool GrantRandomRelic(RunState* run, const std::vector<RelicDefId>& pool) {
  if (run == nullptr) return false;
  Rng rng(run->seed + run->floor);

  std::vector<RelicDefId> available;
  for (const auto& relic : pool) {
    if (std::find(run->relics.begin(), run->relics.end(), relic) ==
        run->relics.end()) {
      available.push_back(relic);
    }
  }
  if (available.empty()) return false;

  rng.Shuffle(available);
  run->relics.push_back(available.front());
  return true;
}

}  // namespace

void EventManager::SetRelicPool(std::vector<RelicDefId> pool) {
  relic_pool_ = std::move(pool);
}

EventOutcome EventManager::ResolveRest(RunState* run, int choice) {
  if (run == nullptr) return EventOutcome::kNone;

  if (choice == 0) {
    // 回 30% 最大生命，向上取整。
    const int heal = (run->max_hp * 30 + 99) / 100;
    run->hp += heal;
    if (run->hp > run->max_hp) run->hp = run->max_hp;
    return EventOutcome::kHealed;
  }

  // choice == 1：删牌。具体删哪张由 RunManager::RestRemoveCard 指定，
  // 这里只负责告诉调用方"玩家选择了删牌"。
  return run->deck.empty() ? EventOutcome::kNothing : EventOutcome::kRemovedCard;
}

EventOutcome EventManager::ResolveTreasure(RunState* run) {
  if (run == nullptr) return EventOutcome::kNone;
  return GrantRandomRelic(run, relic_pool_) ? EventOutcome::kGainedRelic
                                            : EventOutcome::kNothing;
}

std::string EventManager::ResolveTextEvent(RunState* run, int event_id,
                                           int choice) {
  if (run == nullptr) return "";

  // 2-3 个固定小事件（docs/04-C 第 7 节：扣血换遗物 / 回血 / 无事发生）。
  switch (event_id) {
    case 0:
      // 矿工的遗物：扣 10 血换一件遗物，或离开。
      if (choice == 0) {
        run->hp -= 10;
        if (run->hp < 1) run->hp = 1;
        if (GrantRandomRelic(run, relic_pool_)) {
          return "你付出 10 点生命，从矿工手里换得一件遗物。";
        }
        return "你付出 10 点生命，但已经拿不到新遗物了。";
      }
      return "你摇了摇头，从矿工身边走过。";
    case 1:
      // 篝火余温：回复 15 点生命。
      run->hp += 15;
      if (run->hp > run->max_hp) run->hp = run->max_hp;
      return "你靠近篝火取暖，回复了 15 点生命。";
    default:
      // 空房间。
      return "这是一间空房，什么也没发生。";
  }
}

}  // namespace ccg
