// =============================================================================
// 文件：Classes/adventure/EventManager.h
// 模块：adventure（地图事件）
// 所有者：C
// 消费者：C 的 RunManager，D 的 MapScene
//
// 处理非战斗节点：
//   休息（kRest）    —— 回血或删牌，二选一
//   宝箱（kTreasure）—— 随机获得一件没有的遗物
//   文本事件（kEvent）—— 数据驱动：从 events.json 读事件，按条件展示选项、
//                        按效果结算。加事件 = 加 JSON，不改代码。
//
// 数据驱动事件由 events.json 定义，每条事件 = 标题 + 正文 + 若干选项；
// 每个选项 = 按钮文字 + 显示条件 + 效果列表 + 结算文本。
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
  kGainedCard,   // 拿到了一张卡牌
  kNothing,      // 什么都没发生（例如没牌可删）
};

// 事件选项的显示条件。
enum class EventConditionKind {
  kAlways,     // 永远显示
  kHpAbove,    // 生命 >= value
  kHpBelow,    // 生命 < value
  kGoldAbove,  // 金币 >= value
  kGoldBelow,  // 金币 < value
  kHasRelic,   // 已拥有 relic 指定的遗物
  kHasCard,    // 牌组里有 card 指定的卡牌
};

struct EventCondition {
  EventConditionKind kind = EventConditionKind::kAlways;
  int value = 0;          // hp/gold 阈值
  std::string relic;      // kHasRelic 用：遗物 id
  std::string card;       // kHasCard 用：卡牌 id
};

// 事件选项的效果（只改 RunState，不涉及战斗）。
enum class EventEffectKind {
  kHeal,        // 回血 amount（不超过上限）
  kLoseHp,      // 扣血 amount（最低降到 1）
  kGainGold,    // 得金币 amount
  kLoseGold,    // 扣金币 amount（最低降到 0）
  kGainRelic,   // 随机获得一件未拥有的遗物（忽略 amount/card）
  kGainCard,    // 获得一张 card 指定的卡牌
  kRemoveCard,  // 删除一张 card 指定的卡牌
  kGainMaxHp,   // 增加最大生命 amount，并回等量生命
};

struct EventEffect {
  EventEffectKind kind = EventEffectKind::kHeal;
  int amount = 0;
  std::string card;  // kGainCard / kRemoveCard 用：卡牌 id
};

// 一个选项：按钮文字 + 条件 + 效果 + 结算文本。
struct EventOption {
  std::string text;                        // 按钮上的文字
  EventCondition condition;                // 满足才显示
  std::vector<EventEffect> effects;        // 选择后依次结算
  std::string result;                      // 结算后展示给玩家的文本
};

// 一条事件：标题 + 正文 + 选项列表。
struct EventDef {
  std::string id;
  std::string title;
  std::string body;
  std::vector<EventOption> options;
};

// 事件结算结果，UI 据此决定展示什么。
struct EventResult {
  std::string text;                          // 结算文本（选项的 result）
  EventOutcome outcome = EventOutcome::kNone;
  std::string relic_id;                      // 拿到遗物时填（空 = 没有）
  std::string card_id;                       // 拿到卡牌时填（空 = 没有）
};

class EventManager {
 public:
  EventManager() = default;

  // 从 events.json 读事件定义。失败返回 false 并写 error。
  bool LoadFromJson(const std::string& path, std::string* error);

  // 按 id 查事件。查不到返回 nullptr。
  const EventDef* Get(const std::string& id) const;

  // 全部事件（旧接口 ResolveEvent 按数组下标引用）。
  const std::vector<EventDef>& events() const { return events_; }

  // 从全部事件里随机抽一个（确定性：Rng(seed + floor)）。
  // 用于"随机节点"：地图节点没写死具体事件时，从这里抽。
  // 事件池为空返回 nullptr。
  const EventDef* PickRandom(const RunState& run) const;

  // 设置全部遗物池。RunManager 开局时调用，宝箱/事件给遗物用。
  void SetRelicPool(std::vector<RelicDefId> pool);

  // 休息节点。
  //   choice: 0 = 回血（30% 最大生命，向上取整），1 = 删牌
  // 删牌需要后续再调用 RunManager::RestRemoveCard 指定删哪张，
  // 这里只负责回血或返回"请选择要删的牌"。
  EventOutcome ResolveRest(RunState* run, int choice);

  // 宝箱节点：随机给一件玩家还没有的遗物。
  EventOutcome ResolveTreasure(RunState* run);

  // 判断一个选项在当前状态下是否满足显示条件。
  bool IsEligible(const RunState& run, const EventOption& option) const;

  // 返回某条事件里所有满足条件的选项下标（升序）。
  std::vector<int> EligibleOptions(const RunState& run,
                                   const EventDef& event) const;

  // 结算某条事件的某个选项，写回 RunState，返回结果（含结算文本/拿到的遗物/卡牌）。
  // option_index 越界时返回空结果（text 为空）。
  EventResult Resolve(RunState* run, const EventDef& event, int option_index);

 private:
  std::vector<EventDef> events_;
  std::vector<RelicDefId> relic_pool_;  // 全部遗物 id，宝箱/事件随机给遗物用
};

}  // namespace ccg
