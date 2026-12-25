// =============================================================================
// 文件：Classes/ui/RewardView.cpp
// 负责人：C
//
// 奖励界面的实现：卡面复用 CardView（用 CardSnapshot 构造只读卡面），
// 点牌回调 on_card_picked(def_id)，点跳过回调 on_skip。
// =============================================================================
#include "ui/RewardView.h"
#include "ui/UiTheme.h"

#include <cmath>
#include <string>

#include "battle/GameState.h"  // CardSnapshot
#include "cards/Card.h"
#include "cards/CardManager.h"
#include "ui/CardView.h"

USING_NS_CC;

namespace ccg {

namespace {
constexpr const char* kCjkFont = ui_theme::kFont;
// 奖励卡牌比战斗手牌放大一些，方便看清卡面。
constexpr float kRewardCardScale = 1.35f;
constexpr float kRewardCardGap = 40.0f;
constexpr float kRewardTitleY = 185.0f;
constexpr float kRewardSkipY = -188.0f;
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

  // 鼠标移动：悬停的奖励卡牌轻微放大，移开后恢复。
  auto* mouseListener = EventListenerMouse::create();
  mouseListener->onMouseMove = [this](Event* event) {
    auto* mouse = static_cast<EventMouse*>(event);
    OnMouseMove(convertToNodeSpace(mouse->getLocationInView()));
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouseListener, this);

  return true;
}

void RewardView::SetCardManager(const CardManager* cards) {
  cards_ = cards;
}

void RewardView::ShowCards(const std::vector<CardDefId>& cards) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  // 标题：优先使用图片素材，找不到时退回文字。
  if (auto* title = Sprite::create("images/reward/title_reward_pick.png")) {
    const auto img = title->getContentSize();
    if (img.width > 0.0f && img.height > 0.0f) {
      title->setScale(380.0f / img.width);
    }
    title->setPosition(Vec2(0.0f, kRewardTitleY));
    root_->addChild(title);
  } else {
    auto titleLabel =
        Label::createWithSystemFont("选择一张卡牌加入牌组", kCjkFont, 22);
    titleLabel->setPosition(Vec2(0.0f, kRewardTitleY));
    titleLabel->setTextColor(Color4B(231, 213, 173, 255));
    root_->addChild(titleLabel);
  }

  // 三张卡，横向排开、整体居中；奖励界面卡牌放大显示。
  const float w = CardView::kWidth * kRewardCardScale;
  const float gap = kRewardCardGap;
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
    view->setScale(kRewardCardScale);
    view->setPosition(Vec2(start_x + static_cast<float>(i) * (w + gap), 0.0f));

    HoverCard hover;
    hover.node = view;
    hover.center = view->getPosition();
    hover.base_scale = kRewardCardScale;
    hover_cards_.push_back(hover);

    // CardView 点击回调传的是 instance_id，这里用捕获的 def_id 转成"选了哪张"。
    view->on_tap = [this, def_id](int /*instance_id*/) {
      if (on_card_picked) on_card_picked(def_id);
    };
    root_->addChild(view);
  }

  // 跳过按钮：优先使用图片素材，找不到时退回文字。
  MenuItem* skip_item = nullptr;
  if (FileUtils::getInstance()->isFileExist("images/reward/btn_skip.png")) {
    skip_item = MenuItemImage::create(
        "images/reward/btn_skip.png",
        "images/reward/btn_skip.png",
        [this](Ref*) {
          if (on_skip) on_skip();
        });
    if (skip_item != nullptr) {
      skip_item->setScale(0.45f);
    }
  }
  if (skip_item == nullptr) {
    auto skip_label = Label::createWithSystemFont("跳过", kCjkFont, 22);
    skip_item = MenuItemLabel::create(skip_label, [this](Ref*) {
      if (on_skip) on_skip();
    });
  }
  skip_item->setPosition(Vec2(0.0f, kRewardSkipY));
  auto menu = Menu::create(skip_item, nullptr);
  menu->setPosition(Vec2::ZERO);
  root_->addChild(menu);
}

void RewardView::ShowRelic(const RelicDefId& relic) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  auto label = Label::createWithSystemFont("获得遗物：" + relic, kCjkFont, 22);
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
  hover_cards_.clear();
  if (root_ != nullptr) {
    root_->removeFromParent();
    root_ = nullptr;
  }
}

void RewardView::OnMouseMove(const cocos2d::Vec2& position) {
  for (auto& card : hover_cards_) {
    if (card.node == nullptr) {
      continue;
    }
    const float half_w = CardView::kWidth * card.base_scale * 0.5f;
    const float half_h = CardView::kHeight * card.base_scale * 0.5f;
    const bool inside =
        std::fabs(position.x - card.center.x) <= half_w &&
        std::fabs(position.y - card.center.y) <= half_h;
    if (inside == card.hovered) {
      continue;
    }
    card.hovered = inside;

    // 悬停时轻微放大，移开后恢复原大小。
    const float target = card.base_scale * (inside ? 1.06f : 1.0f);

    card.node->stopActionByTag(1);
    auto* scale = ScaleTo::create(0.08f, target);
    scale->setTag(1);
    card.node->runAction(scale);
  }
}

}  // namespace ccg
