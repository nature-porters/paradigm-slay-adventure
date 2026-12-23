// =============================================================================
// 文件：Classes/ui/ShopView.h
// 模块：ui（商店界面）
// 所有者：C
// 消费者：C 的 ShopScene
//
// 职责：渲染商店的商品——金币 + 三张卡牌 + 一件遗物 + 离开按钮。
//   - 点卡牌回调 on_buy_card(def_id)；
//   - 点遗物回调 on_buy_relic；
//   - 点「离开商店」回调 on_leave。
//
// 卡面复用 B 的 CardView（用 CardSnapshot + 卡牌定义构造只读卡面），
// 遗物图标按 "images/icons/icon_relic_<id>.png" 加载，缺失退回文字。
// 本组件只负责渲染与点击回调，购买结算由 ShopScene 决定。
// =============================================================================
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

class CardManager;

// 商店里待售的一张卡。
struct ShopCardEntry {
  CardDefId id;
  int price;
};

// 商店里待售的一件遗物。
struct ShopRelicEntry {
  RelicDefId id;
  std::string name;
  std::string text;
  int price;
};

class ShopView : public cocos2d::Node {
 public:
  static ShopView* create();
  virtual bool init() override;

  // 注入卡池，用于把 def_id 解析成卡面。Show 之前必须调用一次。
  void SetCardManager(const CardManager* cards);

  // 整屏刷新：金币 + 待售卡牌 + 待售遗物（relic 为空表示无遗物可卖）。
  void Show(int gold, const std::vector<ShopCardEntry>& cards,
            const ShopRelicEntry* relic);

  std::function<void(const CardDefId&)> on_buy_card;
  std::function<void()> on_buy_relic;
  std::function<void()> on_leave;

 private:
  // 可悬停放大的商品（卡牌或遗物）。悬停时轻微放大，移开后恢复。
  struct HoverItem {
    cocos2d::Node* node = nullptr;  // 实际被缩放的节点
    cocos2d::Vec2 center;           // 命中中心（ShopView 局部坐标）
    float base_scale = 1.0f;        // 未悬停时的缩放
    float half_w = 0.0f;            // 命中区半宽（已乘缩放）
    float half_h = 0.0f;            // 命中区半高（已乘缩放）
    bool hovered = false;
  };

  void Clear();
  void OnMouseMove(const cocos2d::Vec2& position);

  cocos2d::Node* root_ = nullptr;
  const CardManager* cards_ = nullptr;
  std::vector<HoverItem> hover_items_;
};

}  // namespace ccg
