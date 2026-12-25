// =============================================================================
// 文件：Classes/ui/RelicView.cpp
// 负责人：C
//
// 遗物展示组件的实现：图标（images/icons/icon_relic_<id>.png）+ 名称 + 描述 + 继续。
// 图标缺失时退回同尺寸色块，不依赖真实素材也能跑。
// =============================================================================
#include "ui/RelicView.h"
#include "ui/UiTheme.h"

#include <new>

USING_NS_CC;

namespace ccg {

namespace {
constexpr const char* kCjkFont = ui_theme::kFont;
// 图标原图 64×64，展示时放大到 128，方便看清。
constexpr float kIconSize = 128.0f;
}  // namespace

RelicView* RelicView::create() {
  RelicView* view = new (std::nothrow) RelicView();
  if (view && view->init()) {
    view->autorelease();
    return view;
  }
  CC_SAFE_DELETE(view);
  return nullptr;
}

bool RelicView::init() {
  return Node::init();
}

std::string RelicView::IconPathFor(const RelicDefId& relic_id) {
  // 命名约定（docs/24-素材命名与存放.md §14.2）：
  //   images/icons/icon_relic_<relic_id>.png
  return "images/icons/icon_relic_" + relic_id + ".png";
}

void RelicView::Show(const RelicDefId& relic_id, const std::string& name,
                     const std::string& text) {
  Clear();
  root_ = Node::create();
  addChild(root_);

  // 图标：优先素材，缺失退回同尺寸色块占位。
  if (auto* icon = Sprite::create(IconPathFor(relic_id))) {
    const Size isize = icon->getContentSize();
    if (isize.width > 0.0f) {
      icon->setScale(kIconSize / isize.width);
    }
    icon->setPosition(Vec2(0.0f, 66.0f));
    root_->addChild(icon);
  } else {
    auto* box = LayerColor::create(Color4B(120, 100, 80, 255), kIconSize,
                                   kIconSize);
    box->setPosition(Vec2(-kIconSize * 0.5f, 66.0f - kIconSize * 0.5f));
    root_->addChild(box);
  }

  // 名称。
  auto* name_label = Label::createWithSystemFont(name, kCjkFont, 30);
  name_label->setTextColor(Color4B(231, 213, 173, 255));
  name_label->setPosition(Vec2(0.0f, -12.0f));
  root_->addChild(name_label);

  // 描述。
  auto* text_label = Label::createWithSystemFont(text, kCjkFont, 22);
  text_label->setTextColor(Color4B(210, 215, 230, 255));
  text_label->setPosition(Vec2(0.0f, -54.0f));
  root_->addChild(text_label);

  // 继续按钮（文字按钮，与 RewardView 的 ShowRelic 一致）。
  auto* cont_label = Label::createWithSystemFont("继续", kCjkFont, 22);
  auto* cont_item = MenuItemLabel::create(cont_label, [this](Ref*) {
    if (on_continue) on_continue();
  });
  cont_item->setPosition(Vec2(0.0f, -112.0f));
  auto* menu = Menu::create(cont_item, nullptr);
  menu->setPosition(Vec2::ZERO);
  root_->addChild(menu);
}

void RelicView::Clear() {
  if (root_ != nullptr) {
    root_->removeFromParent();
    root_ = nullptr;
  }
}

}  // namespace ccg
