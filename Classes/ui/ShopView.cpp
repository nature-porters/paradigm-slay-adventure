// =============================================================================
// 文件：Classes/ui/ShopView.cpp
// 负责人：C
//
// 商店界面的实现：金币 + 三张卡牌 + 一件遗物 + 离开按钮。
// 卡面复用 CardView，遗物图标用 MenuItemImage（缺失退回文字按钮）。
// =============================================================================
#include "ui/ShopView.h"

#include <string>

#include "battle/GameState.h"  // CardSnapshot
#include "cards/Card.h"
#include "cards/CardManager.h"
#include "ui/CardView.h"

USING_NS_CC;

namespace ccg {

namespace {
constexpr const char* kCjkFont = "Microsoft YaHei";
// 商店卡牌比战斗手牌略大，方便看清卡面与价格。
constexpr float kCardScale = 1.15f;
constexpr float kCardGap = 40.0f;
constexpr float kRelicGap = 80.0f;   // 卡牌行与遗物之间的间距
constexpr float kRelicWidth = 220.0f; // 遗物占位宽度（命中/居中用）
constexpr float kGoldY = 220.0f;
constexpr float kRowY = 30.0f;
constexpr float kLeaveY = -230.0f;

// 金币颜色：偏金黄，与描述文字区分。
const Color4B kGoldColor(255, 210, 90, 255);
const Color4B kNameColor(231, 213, 173, 255);
}  // namespace

ShopView* ShopView::create() {
  ShopView* view = new (std::nothrow) ShopView();
  if (view && view->init()) {
    view->autorelease();
    return view;
  }
  CC_SAFE_DELETE(view);
  return nullptr;
}

bool ShopView::init() {
  return Node::init();
}

void ShopView::SetCardManager(const CardManager* cards) {
  cards_ = cards;
}

void ShopView::Show(int gold, const std::vector<ShopCardEntry>& cards,
                    const ShopRelicEntry* relic) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  // 金币。
  auto* gold_label = Label::createWithSystemFont(
      "金币： " + std::to_string(gold), kCjkFont, 32);
  gold_label->setTextColor(kGoldColor);
  gold_label->setPosition(Vec2(0.0f, kGoldY));
  root_->addChild(gold_label);

  // 卡牌 + 右侧遗物，整体水平居中排一行。
  const float card_w = CardView::kWidth * kCardScale;
  const int n = static_cast<int>(cards.size());
  const float cards_width =
      n * card_w + (n > 1 ? (n - 1) * kCardGap : 0.0f);
  const bool has_relic = (relic != nullptr && !relic->id.empty());
  const float total_width =
      cards_width + (has_relic ? kRelicGap + kRelicWidth : 0.0f);

  float cursor = -total_width / 2.0f + card_w / 2.0f;

  for (int i = 0; i < n; ++i) {
    const CardDefId& def_id = cards[i].id;
    const Card* def = cards_ ? cards_->GetPrototype(def_id) : nullptr;

    auto* node = Node::create();
    node->setPosition(Vec2(cursor, kRowY));
    root_->addChild(node);

    if (def != nullptr) {
      CardSnapshot snap;
      snap.instance_id = kNoCard;
      snap.def_id = def_id;
      snap.cost = def->cost();

      auto* view = CardView::create();
      if (view != nullptr) {
        view->Bind(snap, *def);
        view->SetFullCardTexture("cards/art/" + def_id + ".png");
        view->setScale(kCardScale);
        view->on_tap = [this, def_id](int /*instance_id*/) {
          if (on_buy_card) on_buy_card(def_id);
        };
        node->addChild(view);
      }
    }

    auto* price = Label::createWithSystemFont(
        std::to_string(cards[i].price) + " 金币", kCjkFont, 20);
    price->setTextColor(kGoldColor);
    price->setPosition(Vec2(0.0f, -CardView::kHeight * kCardScale * 0.5f - 20.0f));
    node->addChild(price);

    cursor += card_w + kCardGap;
  }

  // 遗物：图标可点，下方标名称与价格。
  if (has_relic) {
    const float relic_x = cursor - kCardGap + kRelicGap + kRelicWidth / 2.0f;
    auto* rnode = Node::create();
    rnode->setPosition(Vec2(relic_x, kRowY));
    root_->addChild(rnode);

    const std::string icon_path =
        "images/icons/icon_relic_" + relic->id + ".png";

    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);

    MenuItem* item = MenuItemImage::create(icon_path, icon_path, [this](Ref*) {
      if (on_buy_relic) on_buy_relic();
    });
    if (item != nullptr) {
      const Size isize = item->getContentSize();
      if (isize.width > 0.0f) {
        item->setScale(128.0f / isize.width);
      }
    } else {
      auto* lbl = Label::createWithSystemFont("遗物", kCjkFont, 22);
      item = MenuItemLabel::create(lbl, [this](Ref*) {
        if (on_buy_relic) on_buy_relic();
      });
    }
    item->setPosition(Vec2(0.0f, 40.0f));
    menu->addChild(item);
    rnode->addChild(menu);

    auto* name = Label::createWithSystemFont(relic->name, kCjkFont, 24);
    name->setTextColor(kNameColor);
    name->setPosition(Vec2(0.0f, -48.0f));
    rnode->addChild(name);

    // 遗物效果注释。
    if (!relic->text.empty()) {
      auto* desc = Label::createWithSystemFont(relic->text, kCjkFont, 18);
      desc->setTextColor(Color4B(210, 215, 230, 255));
      desc->setPosition(Vec2(0.0f, -80.0f));
      rnode->addChild(desc);
    }

    auto* price = Label::createWithSystemFont(
        std::to_string(relic->price) + " 金币", kCjkFont, 20);
    price->setTextColor(kGoldColor);
    price->setPosition(Vec2(0.0f, -112.0f));
    rnode->addChild(price);
  }

  // 离开商店按钮。
  auto* leave_label = Label::createWithSystemFont("离开商店", kCjkFont, 24);
  auto* leave_item = MenuItemLabel::create(leave_label, [this](Ref*) {
    if (on_leave) on_leave();
  });
  leave_item->setPosition(Vec2(0.0f, kLeaveY));
  auto* leave_menu = Menu::create(leave_item, nullptr);
  leave_menu->setPosition(Vec2::ZERO);
  root_->addChild(leave_menu);
}

void ShopView::Clear() {
  if (root_ != nullptr) {
    root_->removeFromParent();
    root_ = nullptr;
  }
}

}  // namespace ccg
