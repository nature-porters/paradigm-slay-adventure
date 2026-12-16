// =============================================================================
// 文件：Classes/ui/BattleHud.h
// 所有者：A
//
// 战斗顶部的状态栏：轮数、血量、护盾、能量、敌人意图、胜负。
// 只负责显示，不碰 BattleManager。
// =============================================================================
#pragma once

#include "cocos2d.h"
#include "ui/BattleViewModel.h"

namespace ccg {

class BattleHud : public cocos2d::Node {
 public:
  static BattleHud* Create();
  bool init() override;

  // data 是 BuildBattleView 的结果；local_player 用来决定显示谁的血量。
  void Update(const BattleViewData& data, int local_player);

 private:
  cocos2d::Label* round_label_ = nullptr;
  cocos2d::Label* hp_label_ = nullptr;
  cocos2d::Label* block_label_ = nullptr;
  cocos2d::Label* energy_label_ = nullptr;
  cocos2d::Label* intent_label_ = nullptr;
  cocos2d::Label* result_label_ = nullptr;
};

}  // namespace ccg
