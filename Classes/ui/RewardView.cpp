// =============================================================================
// 文件：Classes/ui/RewardView.cpp
// 负责人：C
//
// 奖励界面的实现：卡面复用 CardView（用 CardSnapshot 构造只读卡面），
// 点牌回调 on_card_picked(def_id)，点跳过回调 on_skip。
// =============================================================================
#include "ui/RewardView.h"

#include <string>

#include "battle/GameState.h"  // CardSnapshot
#include "cards/Card.h"
#include "cards/CardManager.h"
#include "ui/CardView.h"

USING_NS_CC;

namespace ccg {

namespace {
constexpr const char* kCjkFont = "Microsoft YaHei";
}  // namespace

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

void RewardView::SetCardManager(const CardManager* cards) {
  cards_ = cards;
}

void RewardView::ShowCards(const std::vector<CardDefId>& cards) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  // 标题
  auto title = Label::createWithSystemFont("选择一张卡牌加入牌组", kCjkFont, 24);
  title->setPosition(Vec2(0.0f, 120.0f));
  title->setTextColor(Color4B(231, 213, 173, 255));
  root_->addChild(title);

  // 三张卡，横向排开、整体居中
  const float w = CardView::kWidth;
  const float gap = 40.0f;
  const float total = static_cast<float>(cards.size()) * w +
                      static_cast<float>(cards.size() - 1) * gap;
  const float start_x = -total / 2.0f + w / 2.0f;

  for (std::size_t i = 0; i < cards.size(); ++i) {
    const CardDefId& def_id = cards[i];
    const Card* def = cards_ ? cards_->GetPrototype(def_id) : nullptr;
    if (def == nullptr) continue;

    CardSnapshot snap;
    snap.instance_id = kNoCard;
    snap.def_id = def_id;
    snap.cost = def->cost();

    CardView* view = CardView::create();
    if (view == nullptr) continue;
    view->Bind(snap, *def);
    // 使用真实卡面素材：与 cards.json 的 id 一一对应。
    view->SetFullCardTexture("cards/art/" + def_id + ".png");
    view->setPosition(Vec2(start_x + static_cast<float>(i) * (w + gap), 0.0f));
    // CardView 点击回调传的是 instance_id，这里用捕获的 def_id 转成"选了哪张"。
    view->on_tap = [this, def_id](int /*instance_id*/) {
      if (on_card_picked) on_card_picked(def_id);
    };
    root_->addChild(view);
  }

  // 跳过按钮：btn_skip.png（512x288 -> 约 220x124），素材缺失时退回文字按钮。
  Menu* menu = nullptr;
  auto* image_item = MenuItemImage::create(
      "images/reward/btn_skip.png", "images/reward/btn_skip.png",
      [this](Ref*) { if (on_skip) on_skip(); });
  if (image_item != nullptr) {
    image_item->setScale(220.0f / image_item->getContentSize().width);
    image_item->setPosition(Vec2(0.0f, -160.0f));
    menu = Menu::create(image_item, nullptr);
  } else {
    auto* skip_label = Label::createWithSystemFont("跳过", kCjkFont, 22);
    auto* skip_item = MenuItemLabel::create(skip_label, [this](Ref*) {
      if (on_skip) on_skip();
    });
    skip_item->setPosition(Vec2(0.0f, -160.0f));
    menu = Menu::create(skip_item, nullptr);
  }
  menu->setPosition(Vec2::ZERO);
  root_->addChild(menu);
}

void RewardView::ShowRelic(const RelicDefId& relic) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  auto label = Label::createWithSystemFont("获得遗物：" + relic, kCjkFont, 26);
  label->setTextColor(Color4B::WHITE);
  label->setPosition(Vec2(0.0f, 40.0f));
  root_->addChild(label);

  auto cont_label = Label::createWithSystemFont("继续", kCjkFont, 22);
  auto cont_item = MenuItemLabel::create(cont_label, [this](Ref*) {
    if (on_skip) on_skip();
  });
  cont_item->setPosition(Vec2(0.0f, -60.0f));
  auto menu = Menu::create(cont_item, nullptr);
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
