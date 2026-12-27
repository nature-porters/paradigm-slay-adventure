// =============================================================================
// 文件：Classes/scenes/ShopScene.h
// 模块：scenes（商店场景）
// 所有者：C
// 消费者：MapScene 休息节点「进入商店」
//
// 职责：展示休息节点商店——随机刷新 3 张卡 + 1 件遗物，用金币购买，
//       买完点「离开商店」回到地图。
// =============================================================================
#pragma once

#include <vector>

#include "adventure/ShopManager.h"  // ShopStock
#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

class ShopView;

class ShopScene : public cocos2d::Scene {
 public:
  CREATE_FUNC(ShopScene);

  bool init() override;

 private:
  void OnBuyCard(const CardDefId& card);
  void OnBuyRelic();
  void OnLeave();
  void Refresh();
  void ShowGoldReminder();

  ShopView* view_ = nullptr;
  ShopStock stock_;
};

}  // namespace ccg
