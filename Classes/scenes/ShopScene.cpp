// =============================================================================
// 文件：Classes/scenes/ShopScene.cpp
// 负责人：C
//
// 商店场景：从休息节点进入，随机刷新 3 张卡 + 1 件遗物，金币购买后回地图。
// =============================================================================
#include "scenes/ShopScene.h"
#include "ui/UiTheme.h"

#include <algorithm>
#include <string>

#include "adventure/RelicManager.h"  // RelicDef（遗物名称/描述）
#include "app/GameContext.h"
#include "scenes/SceneManager.h"
#include "ui/ShopView.h"

USING_NS_CC;

namespace ccg {

bool ShopScene::init() {
  if (!Scene::init()) return false;

  const Size size = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();
  const float center_x = origin.x + size.width / 2.0f;

  // 背景：商店场景图；素材缺失时退回深色底。
  auto* fallback_bg = LayerColor::create(
      Color4B(20, 28, 41, 255), size.width, size.height);
  fallback_bg->setPosition(origin);
  addChild(fallback_bg, -3);

  if (auto* bg = Sprite::create("images/shop/bg_shop.png")) {
    const auto bg_size = bg->getContentSize();
    if (bg_size.width > 0.0f && bg_size.height > 0.0f) {
      bg->setScale(std::max(size.width / bg_size.width,
                            size.height / bg_size.height));
    }
    bg->setPosition(center_x, origin.y + size.height / 2.0f);
    addChild(bg, -2);
  }

  // 背景压暗，突出货架和标题。
  auto* dim = LayerColor::create(
      Color4B(0, 0, 0, 60), size.width, size.height);
  dim->setPosition(origin);
  addChild(dim, -1);

  if (auto* title = Sprite::create("images/shop/title_shop.png")) {
    title->setScale(0.35f);
    title->setPosition(center_x, origin.y + size.height - 45.0f);
    addChild(title, 1);
  } else {
    auto* fallback_title = Label::createWithSystemFont(
        "商店 SHOP", ui_theme::kFont, 40);
    fallback_title->setColor(Color3B(230, 180, 80));
    fallback_title->setPosition(center_x, origin.y + size.height - 45.0f);
    addChild(fallback_title, 1);
  }

  // 随机刷新商品（随机源 = seed + floor，同种子同节点一致）。
  auto& run = GameContext::Get().run();
  stock_ = run.RollShopStock();

  view_ = ShopView::create();
  view_->SetCardManager(&GameContext::Get().cards());
  view_->setPosition(origin + Vec2(size.width / 2.0f, size.height / 2.0f));
  view_->on_buy_card = [this](const CardDefId& card) { OnBuyCard(card); };
  view_->on_buy_relic = [this]() { OnBuyRelic(); };
  view_->on_leave = [this]() { OnLeave(); };
  addChild(view_);

  Refresh();
  return true;
}

void ShopScene::OnBuyCard(const CardDefId& card) {
  auto& ctx = GameContext::Get();
  auto& run = ctx.run();

  if (!run.BuyShopCard(card)) {
    ShowGoldReminder();
    return;
  }

  // 已售出：从待售列表移除，刷新界面。
  stock_.cards.erase(
      std::remove(stock_.cards.begin(), stock_.cards.end(), card),
      stock_.cards.end());
  ctx.SaveRun();
  Refresh();
}

void ShopScene::OnBuyRelic() {
  auto& ctx = GameContext::Get();
  auto& run = ctx.run();

  if (stock_.relic.empty()) return;

  const RelicDefId relic = stock_.relic;
  if (!run.BuyShopRelic(relic)) {
    ShowGoldReminder();
    return;
  }

  stock_.relic.clear();
  ctx.SaveRun();
  Refresh();
}

void ShopScene::OnLeave() {
  GameContext::Get().SaveRun();
  SceneManager::Get().GoTo(SceneId::kMap);
}

void ShopScene::ShowGoldReminder() {
  const Size size = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();
  const float center_x = origin.x + size.width / 2.0f;
  const float center_y = origin.y + size.height / 2.0f;

  // 全屏半透明遮罩，拦截下层点击。
  auto* overlay = LayerColor::create(
      Color4B(0, 0, 0, 160), size.width, size.height);
  overlay->setPosition(origin);
  addChild(overlay, 100);

  auto* blocker = EventListenerTouchOneByOne::create();
  blocker->setSwallowTouches(true);
  blocker->onTouchBegan = [](Touch*, Event*) { return true; };
  overlay->getEventDispatcher()
      ->addEventListenerWithSceneGraphPriority(blocker, overlay);

  // 金币不足提示贴图。
  float reminder_bottom = center_y;
  if (auto* reminder = Sprite::create(
          "images/shop/short_of_gold_reminder.png")) {
    const auto img = reminder->getContentSize();
    const float scale = 500.0f / img.width;
    reminder->setScale(scale);
    const float h = img.height * scale;
    reminder->setPosition(center_x, center_y + 30.0f);
    reminder_bottom = reminder->getPositionY() - h * 0.5f;
    overlay->addChild(reminder, 1);
  }

  // 返回按钮：关闭弹窗，回到商店。
  const auto on_back = [overlay](Ref*) {
    overlay->removeFromParent();
  };

  MenuItem* back_item = nullptr;
  if (FileUtils::getInstance()->isFileExist(
          "images/shop/btn_back.png")) {
    back_item = MenuItemImage::create(
        "images/shop/btn_back.png",
        "images/shop/btn_back.png",
        on_back);
    if (back_item != nullptr) {
      back_item->setScale(0.44f);
    }
  }
  if (back_item == nullptr) {
    auto* back_label = Label::createWithSystemFont(
        "返回", ui_theme::kFont, 22);
    back_item = MenuItemLabel::create(back_label, on_back);
  }

  auto* menu = Menu::create(back_item, nullptr);
  menu->setPosition(center_x, reminder_bottom - 45.0f);
  overlay->addChild(menu, 2);
}

void ShopScene::Refresh() {
  auto& ctx = GameContext::Get();
  const int gold = ctx.run().run().gold;

  std::vector<ShopCardEntry> cards;
  cards.reserve(stock_.cards.size());
  for (int i = 0; i < static_cast<int>(stock_.cards.size()); ++i) {
    const int price = (i < static_cast<int>(stock_.card_prices.size()))
                          ? stock_.card_prices[i] : kShopCardPrice;
    cards.push_back({stock_.cards[i], price});
  }

  ShopRelicEntry relic;
  const ShopRelicEntry* relic_ptr = nullptr;
  if (!stock_.relic.empty()) {
    const RelicDef* def = ctx.relics().Get(stock_.relic);
    relic.id = stock_.relic;
    relic.name = (def != nullptr) ? def->name : stock_.relic;
    relic.text = (def != nullptr) ? def->text : "";
    relic.price = stock_.relic_price;
    relic_ptr = &relic;
  }

  view_->Show(gold, cards, relic_ptr);
}

}  // namespace ccg
