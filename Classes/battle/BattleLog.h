// =============================================================================
// 文件：Classes/battle/BattleLog.h
// 模块：battle（战斗事件与日志）
// 所有者：A
// 消费者：D 的 BattleScene（右侧日志面板）、A 的测试
//
// 事件流是整个项目的"事实记录"：
//   - UI 按事件播放动画；
//   - 日志按事件显示文字；
//   - 联机时事件随 GameState 一起下发；
//   - 测试用事件序列断言结算顺序。
//
// 关键约定：
//   1. 事件描述"已经发生的事"，不是"准备做的事"；
//   2. seq 全局递增且连续，一次成功操作产生一串连续 seq；
//   3. amount 是最终值（已算过力量/虚弱/护盾），UI 不再算第二遍；
//   4. 被拒绝的操作不产生任何事件。
// =============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

// 事件类型。加新事件时：
//   1. 这里加一个枚举值；
//   2. 在 BattleManager 对应位置 Emit；
//   3. 在 BattleScene 的动画映射表里加一条（没有动画也要加"无操作"）。
enum class EventKind {
  kBattleStarted,       // 战斗初始化完成，双方就位
  kRoundStarted,        // 新一轮开始，round 已 +1
  kTurnStarted,         // 某角色回合开始（清盾/回能/抽牌之前）
  kTurnEnded,           // 某角色回合结束（弃牌/遗物/中毒之后）
  kCardDrawn,           // 抽到一张牌，card_def 是牌 id
  kCardPlayed,          // 打出一张牌，source 是出牌者
  kCardDiscarded,       // 弃牌
  kCardExhausted,       // 消耗
  kShuffle,             // 弃牌堆洗回抽牌堆，amount 是洗入张数
  kEnergySpent,         // 消耗能量
  kEnergyGained,        // 获得能量
  kDamageDealt,         // 一次命中：amount=最终伤害，blocked=被挡，hp_loss=掉血
  kBlockGained,         // 获得护盾
  kBlockCleared,        // 回合开始清空护盾，amount 是清掉的数值
  kStatusApplied,       // 施加状态
  kStatusRemoved,       // 状态清空/被消耗
  kPoisonTicked,        // 中毒结算，amount 是掉血
  kHealed,              // 回复生命
  kRelicTriggered,      // 遗物触发，card_def 是遗物 id
  kEnemyIntentChanged,  // 敌人意图变化，target 是敌人
  kEnemyActed,          // 敌人执行意图
  kActorDied,           // 角色死亡
  kBattleEnded,         // 战斗结束
  kDrawFailed,          // 抽牌中止（两堆皆空或手牌满）
};

// 一条事件。字段看起来有点多，是为了"一个结构体走天下"，
// 避免为每种事件定义一个类导致序列化代码爆炸。
// 每个字段在不同 kind 下的含义见上面的注释。
struct BattleEvent {
  EventKind kind = EventKind::kBattleStarted;
  uint32_t seq = 0;   // 全局递增，从 1 开始
  int round = 0;      // 发生在第几轮

  int source_player = kNoPlayer;  // 谁造成的（玩家）
  int source_enemy = kNoEnemy;    // 谁造成的（敌人）
  int target_player = kNoPlayer;  // 作用在哪个玩家
  int target_enemy = kNoEnemy;    // 作用在哪个敌人

  int amount = 0;   // 主数值（伤害/护盾/层数/回复量）
  int blocked = 0;  // kDamageDealt 专用：被护盾吸收
  int hp_loss = 0;  // kDamageDealt 专用：实际掉血

  std::string status;    // 状态 id
  std::string card_def;  // 卡牌/遗物定义 id
  std::string text;      // 中文可读文案，直接进日志面板
};

// 日志容器：只追加，不修改历史。
class BattleLog {
 public:
  // 追加一条事件。由 BattleManager 内部调用。
  void Append(const BattleEvent& event) { events_.push_back(event); }

  // 给 UI 读取全部事件（例如做"回放"或导出）。
  const std::vector<BattleEvent>& events() const { return events_; }

  // 导出成多行文本，答辩时可以直接展示"按顺序发生了什么"。
  std::string ToText() const;

  // 重开一局时清空。
  void Clear() { events_.clear(); }

 private:
  std::vector<BattleEvent> events_;
};

}  // namespace ccg
