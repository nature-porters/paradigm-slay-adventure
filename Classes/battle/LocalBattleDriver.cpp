// =============================================================================
// 文件：Classes/battle/LocalBattleDriver.cpp
// 模块：battle（单机驱动）
// 所有者：A
//
// 把 BattleManager 包装成 IBattleDriver：场景层只调这四个方法，
// 不需要知道底下是单机还是联机。
// =============================================================================
#include "battle/LocalBattleDriver.h"

#include "cards/CardManager.h"

namespace ccg {

void LocalBattleDriver::Start(const BattleConfig& config, CardManager* cards,
                              IRelicService* relics, IBattleObserver* observer,
                              int local_player) {
  local_player_ = local_player;
  last_error_.clear();
  battle_.StartBattle(config, cards, relics, observer);
}

void LocalBattleDriver::SetObserver(IBattleObserver* observer) {
  battle_.SetObserver(observer);
}

void LocalBattleDriver::SubmitPlayCard(int card_instance_id,
                                       int target_enemy_id,
                                       int target_player_id) {
  PlayCardRequest request;
  request.player_id = local_player_;
  request.card_instance_id = card_instance_id;
  request.target_enemy_id = target_enemy_id;
  request.target_player_id = target_player_id;
  // 单机没有网络延迟，直接用当前版本号，一定不会过期。
  request.expected_seq = battle_.state().seq;
  const PlayCardResult result = battle_.PlayCard(request);
  last_error_ = result.ok ? "" : result.message;
}

void LocalBattleDriver::SubmitEndTurn() {
  last_error_ = battle_.EndTurn(local_player_) ? "" : "当前不能结束回合";
}

const GameState& LocalBattleDriver::state() const { return battle_.state(); }

bool LocalBattleDriver::CanAct() const {
  const GameState& snapshot = battle_.state();
  return !battle_.IsOver() && snapshot.phase == Phase::kPlayerTurn &&
         snapshot.active_player == local_player_;
}

}  // namespace ccg
