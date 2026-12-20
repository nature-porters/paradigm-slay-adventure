// =============================================================================
// 文件：Classes/ui/RewardView.h
// 模块：ui（奖励界面）
// 所有者：C
// 消费者：C 的 RewardScene
//
// 职责：
//   - ShowCards：展示战后三选一（最多 3 张牌），点牌回调 on_card_picked(def_id)；
//   - ShowRelic：展示一件遗物（当前为文字占位）；
//   - 都有"跳过/继续"按钮回调 on_skip。
//
// 卡面复用 B 的 CardView：用 CardSnapshot（instance_id=kNoCard）+ 卡牌定义
// 构造一张只读卡面，不改动 CardView 的任何代码。
// =============================================================================
#pragma once

#include <functional>
#include <vector>

#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

class CardManager;

class RewardView : public cocos2d::Node {
 public:
  static RewardView* create();
  virtual bool init() override;

  // 注入卡池，用于把 def_id 解析成卡面。ShowCards 之前必须调用一次。
  void SetCardManager(const CardManager* cards);

  void ShowCards(const std::vector<CardDefId>& cards);
  void ShowRelic(const RelicDefId& relic);

  std::function<void(const CardDefId&)> on_card_picked;
  std::function<void()> on_skip;

 private:
  struct HoverCard {
    cocos2d::Node* node = nullptr;
    cocos2d::Vec2 center;
    float base_scale = 1.0f;
    bool hovered = false;
  };

  void Clear();
  void OnMouseMove(const cocos2d::Vec2& position);

  cocos2d::Node* root_ = nullptr;
  const CardManager* cards_ = nullptr;
  std::vector<HoverCard> hover_cards_;
};

}  // namespace ccg
