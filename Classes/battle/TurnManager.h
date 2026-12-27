// =============================================================================
// 文件：Classes/battle/TurnManager.h
// 模块：battle（回合状态机）
// 所有者：A
// 消费者：A 的 BattleManager
//
// 职责：只回答"现在该谁行动、进入哪个阶段"，不执行具体动作。
//
// 为什么把"回合控制"从 BattleManager 拆出来：
//   BattleManager 已经有出牌校验、伤害、抽牌、遗物、事件……再加回合推进
//   会变成一个什么都干的大类。拆开后：
//     TurnManager  —— 决定顺序（P0 -> P1 -> 敌人 -> 下一轮）
//     BattleManager —— 执行动作（开始回合、结束回合、敌人行动）
//   两边通过构造函数注入的引用互相调用，职责清楚。
//
// 顺序（写死，见 docs/09-规则裁决.md）：
//   round 1: 玩家0 -> 玩家1 -> 敌人0 -> 敌人1 -> round 2 ...
// =============================================================================
#pragma once

#include <cstddef>

#include "common/Types.h"

namespace ccg {

class BattleManager;  // 前向声明，避免头文件循环 include

class TurnManager {
 public:
  // battle 必须比 TurnManager 活得久（BattleManager 是它的成员）。
  explicit TurnManager(BattleManager& battle);

  // 战斗开始：初始化轮数为 0，然后进入第一轮的第一个玩家。
  void StartBattle();

  // 当前是不是这个玩家的回合（阶段 + active_player 都对）。
  bool IsPlayerTurn(int player_id) const;

  // 玩家请求结束回合。内部会依次处理：
  //   结束当前玩家 -> 下一个玩家；都结束了 -> 敌人依次行动 -> 下一轮。
  // 返回 false 表示"现在不该你结束"（调用方已经校验过，这里兜底）。
  bool EndPlayerTurn(int player_id);

  // 让所有存活敌人依次行动。通常由 EndPlayerTurn 内部调用，
  // 单独公开是为了单测能直接驱动敌人回合。
  void RunEnemyTurns();

  Phase phase() const { return phase_; }
  int active_player() const { return active_player_; }
  int round() const { return round_; }

 private:
  // 进入新一轮：round + 1，发事件，然后从第一个存活玩家开始。
  void BeginRound();

  // 进入某个玩家的回合：清盾、回能、抽牌、触发回合开始遗物。
  void BeginPlayerTurn(int player_id);

  // 进入某个敌人的回合：清盾、执行意图、中毒结算。
  void BeginEnemyTurn(int enemy_id);

  // 本轮所有角色都行动完了，回到 BeginRound。
  void EndRound();

  BattleManager& battle_;
  Phase phase_ = Phase::kBattleStart;
  int round_ = 0;
  int active_player_ = kNoPlayer;
  std::size_t enemy_cursor_ = 0;  // 当前轮到第几个敌人
};

}  // namespace ccg
