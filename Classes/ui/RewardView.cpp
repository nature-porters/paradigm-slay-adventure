// =============================================================================
// 文件：Classes/ui/RewardView.cpp
// 负责人：C
//
// 奖励界面的占位符实现：卡牌用文字标签，遗物用文字。真实卡面/遗物图标
// （frame_*.png / icon_relic_*.png）接入后替换文字即可。
// =============================================================================
#include "ui/RewardView.h"

USING_NS_CC;

namespace ccg {

RewardView* RewardView::create() {
  RewardView* view = new (std::nothrow) RewardView();
  if (view && view->init()) {
    view->autorelease();
    return view;
  }
  CC_SAFE_DELETE(view);
  return nullptr;
}

bool RewardView::init() {
  if (!Node::init()) return false;
  return true;
}

void RewardView::ShowCards(const std::vector<CardDefId>& cards) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  auto menu = Menu::create();

  float x = 150.0f;
  for (const auto& card : cards) {
    auto label = Label::createWithSystemFont(card, "Arial", 22);
    label->setTextColor(Color4B::WHITE);
    auto item = MenuItemLabel::create(label, [this, card](Ref*) {
      if (on_card_picked) on_card_picked(card);
    });
    item->setPosition(Vec2(x, 80.0f));
    menu->addChild(item);
    x += 160.0f;
  }

  auto skipLabel = Label::createWithSystemFont("skip", "Arial", 20);
  skipLabel->setTextColor(Color4B(180, 180, 180, 255));
  auto skipItem = MenuItemLabel::create(skipLabel, [this](Ref*) {
    if (on_skip) on_skip();
  });
  skipItem->setPosition(Vec2(x, 80.0f));
  menu->addChild(skipItem);

  menu->setPosition(Vec2::ZERO);
  root_->addChild(menu);
}

void RewardView::ShowRelic(const RelicDefId& relic) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  auto label = Label::createWithSystemFont("Relic: " + relic, "Arial", 26);
  label->setTextColor(Color4B::WHITE);
  label->setPosition(Vec2(400.0f, 180.0f));
  root_->addChild(label);

  auto contLabel = Label::createWithSystemFont("continue", "Arial", 20);
  auto contItem = MenuItemLabel::create(contLabel, [this](Ref*) {
    if (on_skip) on_skip();
  });
  auto menu = Menu::create();
  menu->addChild(contItem);
  contItem->setPosition(Vec2(400.0f, 80.0f));
  menu->setPosition(Vec2::ZERO);
  root_->addChild(menu);
}

void RewardView::Clear() {
  if (root_ != nullptr) {
    root_->removeFromParent();
    root_ = nullptr;
  }
}

}  // namespace ccg
