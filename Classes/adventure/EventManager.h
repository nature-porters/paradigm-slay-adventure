// =============================================================================
// 文件：Classes/adventure/EventManager.h
// 模块：adventure（地图事件）
// 所有者：C
// 消费者：C 的 RunManager，D 的 MapScene
//
// 处理三种非战斗节点：
//   休息（kRest）    —— 回血或删牌，二选一
//   宝箱（kTreasure）—— 随机获得一件没有的遗物
//   文本事件（kEvent）—— 2-3 个固定小事件，扣血换遗物之类
//
// 第一版故意做得很简单：没有分支对话、没有条件判定，
// 只保证"能推进流程、能改状态、能反馈结果"。
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

struct RunState;  // 前向声明

// 事件处理结果，UI 据此决定显示什么提示。
enum class EventOutcome {
  kNone,
  kHealed,       // 回了血
  kRemovedCard,  // 删了一张牌
  kGainedRelic,  // 拿到了遗物
  kNothing,      // 什么都没发生（例如没牌可删）
};

class EventManager {
 public:
  EventManager() = default;

  // 设置全部遗物池。RunManager 开局时调用，宝箱/事件给遗物用。
  void SetRelicPool(std::vector<RelicDefId> pool);

  // 休息节点。
  //   choice: 0 = 回血（30% 最大生命，向上取整），1 = 删牌
  // 删牌需要后续再调用 RunManager::RestRemoveCard 指定删哪张，
  // 这里只负责回血或返回"请选择要删的牌"。
  EventOutcome ResolveRest(RunState* run, int choice);

  // 宝箱节点：随机给一件玩家还没有的遗物。
  // 如果所有遗物都拿过了，返回 kNothing。
  EventOutcome ResolveTreasure(RunState* run);

  // 文本事件。event_id 对应 maps/chapter1.json 里的事件编号，
  // choice 是玩家点的选项（0/1）。
  // 返回一段给玩家看的文本。
  std::string ResolveTextEvent(RunState* run, int event_id, int choice);

 private:
  std::vector<RelicDefId> relic_pool_;  // 全部遗物 id，宝箱/事件随机给遗物用
};

}  // namespace ccg
