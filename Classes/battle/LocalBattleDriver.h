// =============================================================================
// 文件：Classes/battle/LocalBattleDriver.h
// 模块：battle（单机驱动）
// 所有者：A
// 消费者：D 的 BattleScene
//
// 作用：把 BattleManager 包装成 IBattleDriver，让单机模式和联机模式
// 在界面层看起来完全一样。
//
// 对比：
//   LocalBattleDriver —— 调用直接进 BattleManager，同步返回
//   RoomManager       —— 把请求发给主机，等 GAME_STATE 回来才更新
// 两者都实现 IBattleDriver，BattleScene 只认接口。
// =============================================================================
#pragma once

#include "battle/BattleManager.h"
#include "common/Interfaces.h"
#include "common/Types.h"

namespace ccg {

class CardManager;  // B 的卡池

class LocalBattleDriver : public IBattleDriver {
 public:
  // 单机开局。local_player 一般是 0。
  // cards/relics/observer 的生命周期必须长于本对象。
  void Start(const BattleConfig& config, CardManager* cards,
             IRelicService* relics, IBattleObserver* observer,
             int local_player = 0);

  // 场景在 Start 之后创建时，用它补挂观察者。
  void SetObserver(IBattleObserver* observer);

  // ---- IBattleDriver ----
  void SubmitPlayCard(int card_instance_id, int target_enemy_id,
                      int target_player_id) override;
  void SubmitEndTurn() override;
  const GameState& state() const override;
  bool CanAct() const override;

 private:
  BattleManager battle_;
  int local_player_ = 0;
};

}  // namespace ccg
