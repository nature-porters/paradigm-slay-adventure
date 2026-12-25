// =============================================================================
// 文件：Classes/ui/ShopView.cpp
// 负责人：C
//
// 商店界面的实现：金币 + 三张卡牌 + 一件遗物 + 离开按钮。
// 卡面复用 CardView，遗物图标用 MenuItemImage（缺失退回文字按钮）。
// =============================================================================
#include "ui/ShopView.h"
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
// 商店卡牌比战斗手牌略大，方便看清卡面与价格。
constexpr float kCardScale = 1.15f;
constexpr float kGoldY = 245.0f;
constexpr float kRowY = 30.0f;
constexpr float kPriceY = -175.0f;  // 商品价格落在货架下方价签木板上
constexpr float kLeaveY = -245.0f;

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
  if (!Node::init()) return false;

  // 鼠标移动：悬停的商品（卡牌/遗物）轻微放大，移开后恢复。
  auto* mouseListener = EventListenerMouse::create();
  mouseListener->onMouseMove = [this](Event* event) {
    auto* mouse = static_cast<EventMouse*>(event);
    OnMouseMove(convertToNodeSpace(mouse->getLocationInView()));
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouseListener, this);

  return true;
}

void ShopView::SetCardManager(const CardManager* cards) {
  cards_ = cards;
}

void ShopView::Show(int gold, const std::vector<ShopCardEntry>& cards,
                    const ShopRelicEntry* relic) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  auto add_price = [&](Node* parent, int price_value, float y) {
    auto* coin = Sprite::create("images/shop/icon_coin.png");
    float text_x = 0.0f;
    if (coin != nullptr) {
      coin->setScale(0.25f);
      coin->setPosition(Vec2(-12.0f, y));
      parent->addChild(coin);
      text_x = 6.0f;
    }
    auto* price_label = Label::createWithSystemFont(
        std::to_string(price_value), kCjkFont, 22);
    price_label->setTextColor(kGoldColor);
    price_label->setAnchorPoint(Vec2(0.0f, 0.5f));
    price_label->setPosition(Vec2(text_x, y));
    parent->addChild(price_label);
  };

  // 货架面板（背景）。
  if (auto* shelf = Sprite::create("images/shop/panel_shelf.png")) {
    shelf->setScale(0.95f);
    shelf->setPosition(Vec2(0.0f, 0.0f));
    root_->addChild(shelf, -1);
  }

  // 金币：钱袋图标 + 数字。
  if (auto* bag = Sprite::create("images/shop/icon_gold_bag.png")) {
    bag->setScale(0.25f);
    bag->setPosition(Vec2(-40.0f, kGoldY));
    root_->addChild(bag);
  }
  auto* gold_label = Label::createWithSystemFont(
      std::to_string(gold), kCjkFont, 30);
  gold_label->setTextColor(kGoldColor);
  gold_label->setAnchorPoint(Vec2(0.0f, 0.5f));
  gold_label->setPosition(Vec2(-5.0f, kGoldY));
  root_->addChild(gold_label);

  // 卡牌 + 遗物分别对齐货架四格的中心，避免压住格子边框。
  const int n = static_cast<int>(cards.size());
  const bool has_relic = (relic != nullptr && !relic->id.empty());
  const float card_centers[3] = {-400.0f, -131.0f, 141.0f};
  const float relic_center = 410.0f;

  for (int i = 0; i < n; ++i) {
    const CardDefId& def_id = cards[i].id;
    const Card* def = cards_ ? cards_->GetPrototype(def_id) : nullptr;

    auto* node = Node::create();
    node->setPosition(Vec2(card_centers[i < 3 ? i : 2], kRowY));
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

        // 悬停放大的命中区：只缩放卡面，不带动下方的价格文字。
        HoverItem hover;
        hover.node = view;
        hover.center = node->getPosition();
        hover.base_scale = kCardScale;
        hover.half_w = CardView::kWidth * kCardScale * 0.5f;
        hover.half_h = CardView::kHeight * kCardScale * 0.5f;
        hover_items_.push_back(hover);
      }
    }

    add_price(node, cards[i].price, kPriceY);
  }

  // 遗物：图标可点，下方标名称与价格。
  if (has_relic) {
    const float relic_x = relic_center;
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

    // 遗物图标悬停放大：命中区按缩放后的实际尺寸算。
    const Size item_size = item->getContentSize();
    const float item_scale = item->getScale();
    HoverItem hover;
    hover.node = item;
    hover.center = Vec2(relic_x, kRowY + 40.0f);
    hover.base_scale = item_scale;
    hover.half_w = item_size.width * item_scale * 0.5f;
    hover.half_h = item_size.height * item_scale * 0.5f;
    hover_items_.push_back(hover);

    auto* name = Label::createWithSystemFont(relic->name, kCjkFont, 22);
    name->setTextColor(kNameColor);
    name->setPosition(Vec2(0.0f, -48.0f));
    rnode->addChild(name);

    // 遗物效果注释。
    if (!relic->text.empty()) {
      auto* desc = Label::createWithSystemFont(relic->text, kCjkFont, 18);
      desc->setTextColor(Color4B(210, 215, 230, 255));
      desc->setWidth(200.0f);
      desc->setAlignment(TextHAlignment::CENTER);
      desc->setPosition(Vec2(0.0f, -80.0f));
      rnode->addChild(desc);
    }

    add_price(rnode, relic->price, kPriceY);
  }

  // 离开商店按钮。
  MenuItem* leave_item = MenuItemImage::create(
      "images/shop/btn_leave.png",
      "images/shop/btn_leave.png",
      [this](Ref*) {
        if (on_leave) on_leave();
      });
  if (leave_item != nullptr) {
    leave_item->setScale(0.6f);
  } else {
    auto* leave_label = Label::createWithSystemFont("离开", kCjkFont, 22);
    leave_item = MenuItemLabel::create(leave_label, [this](Ref*) {
      if (on_leave) on_leave();
    });
  }
  leave_item->setPosition(Vec2(0.0f, kLeaveY));
  auto* leave_menu = Menu::create(leave_item, nullptr);
  leave_menu->setPosition(Vec2::ZERO);
  root_->addChild(leave_menu);
}

void ShopView::Clear() {
  hover_items_.clear();
  if (root_ != nullptr) {
    root_->removeFromParent();
    root_ = nullptr;
  }
}

void ShopView::OnMouseMove(const cocos2d::Vec2& position) {
  for (auto& item : hover_items_) {
    if (item.node == nullptr) {
      continue;
    }
    const bool inside =
        std::fabs(position.x - item.center.x) <= item.half_w &&
        std::fabs(position.y - item.center.y) <= item.half_h;
    if (inside == item.hovered) {
      continue;
    }
    item.hovered = inside;

    // 悬停时轻微放大，移开后恢复原大小。
    const float target = item.base_scale * (inside ? 1.06f : 1.0f);

    item.node->stopActionByTag(1);
    auto* scale = ScaleTo::create(0.08f, target);
    scale->setTag(1);
    item.node->runAction(scale);
  }
}

}  // namespace ccg
