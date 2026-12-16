// =============================================================================
// 文件：Classes/scenes/RewardScene.h
// 模块：scenes（奖励场景）
// 所有者：C
// 消费者：AppDelegate 里 kBattle 工厂的 SetOnBattleEnd（胜利后跳转到这里）
//
// 职责：战斗胜利后展示三选一，玩家点牌加入牌组、点跳过后回到地图。
// =============================================================================
#pragma once

#include <vector>

#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

class RewardView;

class RewardScene : public cocos2d::Scene {
 public:
  CREATE_FUNC(RewardScene);

  bool init() override;

 private:
  void OnCardPicked(const CardDefId& card);
  void OnSkip();

  RewardView* view_ = nullptr;
  std::vector<CardDefId> choices_;
};

}  // namespace ccg
