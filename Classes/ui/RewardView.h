// =============================================================================
// 文件：Classes/ui/RewardView.h
// 模块：ui（奖励界面）
// 所有者：C
// 消费者：D 的 RewardScene
//
// 职责：
//   - ShowCards：展示战后三选一（最多 3 张牌），点牌回调 on_card_picked；
//   - ShowRelic：展示一件遗物；
//   - 都有"跳过/继续"按钮回调 on_skip。
//
// 占位策略：卡牌用文字标签代替卡面，遗物用文字代替图标。
// =============================================================================
#pragma once

#include <functional>
#include <vector>

#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

class RewardView : public cocos2d::Node {
 public:
  static RewardView* create();
  virtual bool init() override;

  void ShowCards(const std::vector<CardDefId>& cards);
  void ShowRelic(const RelicDefId& relic);

  std::function<void(const CardDefId&)> on_card_picked;
  std::function<void()> on_skip;

 private:
  void Clear();

  cocos2d::Node* root_ = nullptr;
};

}  // namespace ccg
