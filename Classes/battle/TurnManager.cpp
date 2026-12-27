// =============================================================================
// 文件：Classes/battle/TurnManager.cpp
// 模块：battle（回合状态机）
// 所有者：A
//
// 只负责"下一个该谁"，具体动作全部交给 BattleManager 的内部方法。
// 顺序写死为：玩家 0 -> 玩家 1 -> 敌人 0..N -> 下一轮（见 docs/09-规则裁决.md）。
// =============================================================================
#include "battle/TurnManager.h"

#include <vector>

#include "battle/BattleManager.h"

namespace ccg {

TurnManager::TurnManager(BattleManager& battle) : battle_(battle) {}

void TurnManager::StartBattle() {
  round_ = 0;
  phase_ = Phase::kPlayerTurn;
  BeginRound();
}

bool TurnManager::IsPlayerTurn(int player_id) const {
  return phase_ == Phase::kPlayerTurn && active_player_ == player_id;
}

bool TurnManager::EndPlayerTurn(int player_id) {
  if (!IsPlayerTurn(player_id)) {
    return false;
  }

  battle_.EndPlayerTurnInternal(player_id);
  if (battle_.IsOver()) {
    return true;
  }

  const int next = battle_.NextAlivePlayer(player_id);
  if (next != kNoPlayer) {
    BeginPlayerTurn(next);
  } else {
    RunEnemyTurns();
  }
  return true;
}

void TurnManager::RunEnemyTurns() {
  phase_ = Phase::kEnemyTurn;
  active_player_ = kNoPlayer;

  // 先拷贝 id 列表：敌人可能在行动中死亡，不能边遍历边依赖容器。
  const std::vector<int> enemy_ids = battle_.AliveEnemyIds();
  for (int enemy_id : enemy_ids) {
    if (battle_.IsOver()) {
      return;
    }
    BeginEnemyTurn(enemy_id);
  }

  if (!battle_.IsOver()) {
    EndRound();
  }
}

void TurnManager::BeginRound() {
  ++round_;
  phase_ = Phase::kPlayerTurn;
  battle_.BeginRoundInternal();

  const int first = battle_.FirstAlivePlayer();
  if (first == kNoPlayer) {
    battle_.CheckBattleEnd();
    return;
  }
  BeginPlayerTurn(first);
}

void TurnManager::BeginPlayerTurn(int player_id) {
  phase_ = Phase::kPlayerTurn;
  active_player_ = player_id;
  battle_.BeginPlayerTurnInternal(player_id);
}

void TurnManager::BeginEnemyTurn(int enemy_id) {
  phase_ = Phase::kEnemyTurn;
  active_player_ = kNoPlayer;
  battle_.BeginEnemyTurnInternal(enemy_id);
}

void TurnManager::EndRound() { BeginRound(); }

}  // namespace ccg
