// =============================================================================
// 文件：Classes/ui/CardView.cpp
// 负责人：B
//
// 卡面用 DrawNode 画色块占位：外框 + 费用圆 + 类型色条 + 名称 + 描述。
// 换真素材时只需要调 SetFrameTexture / SetArtTexture，这里的分支已经留好。
//
// 中文显示：Windows 上没有中文 TTF 时用系统字体 ui_theme::kFont，
// Label::createWithSystemFont 会走 GDI，不依赖 Resources/fonts。
// =============================================================================
#include "ui/CardView.h"
#include "ui/UiTheme.h"

#include <string>

#include "cards/Card.h"

USING_NS_CC;

namespace ccg {

namespace {

// 卡面统一用的系统字体。换成 Resources/fonts 里的 TTF 时只改这两行。
constexpr const char* kCjkFont = ui_theme::kFont;
constexpr const char* kNumFont = ui_theme::kFont;

}  // namespace

CardView* CardView::create() {
  CardView* view = new (std::nothrow) CardView();
  if (view && view->init()) {
    view->autorelease();
    return view;
  }
  CC_SAFE_DELETE(view);
  return nullptr;
}

bool CardView::init() {
  if (!Node::init()) return false;

  setContentSize(Size(kWidth, kHeight));

  content_ = Node::create();
  addChild(content_, 0);

  auto listener = EventListenerTouchOneByOne::create();
  listener->setSwallowTouches(true);
  listener->onTouchBegan = CC_CALLBACK_2(CardView::onTouchBegan, this);
  listener->onTouchEnded = CC_CALLBACK_2(CardView::onTouchEnded, this);
  _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

  Rebuild();
  return true;
}

// -----------------------------------------------------------------------------
// 绑定
// -----------------------------------------------------------------------------

void CardView::Bind(const CardInstance& instance, const Card& def) {
  instance_id_ = instance.instance_id;
  def_id_ = def.def_id();
  name_ = def.name();
  // 费用含本场临时加减费：实例上的 cost_delta 优先。
  cost_ = def.cost() + instance.cost_delta;
  if (cost_ < 0) cost_ = 0;
  type_ = def.type();
  exhaust_ = def.exhausts();
  desc_ = def.description().empty() ? def.Describe() : def.description();
  Rebuild();
}

void CardView::Bind(const CardSnapshot& snapshot, const Card& def) {
  instance_id_ = snapshot.instance_id;
  def_id_ = snapshot.def_id.empty() ? def.def_id() : snapshot.def_id;
  name_ = def.name();
  // 快照里的 cost 已经是"当前实际费用"，不要再加 cost_delta。
  cost_ = snapshot.cost;
  type_ = def.type();
  exhaust_ = def.exhausts();
  desc_ = def.description().empty() ? def.Describe() : def.description();
  Rebuild();
}

// -----------------------------------------------------------------------------
// 状态
// -----------------------------------------------------------------------------

void CardView::SetSelected(bool selected) {
  if (selected_ == selected) return;
  selected_ = selected;
  Rebuild();
}

void CardView::SetPlayable(bool playable) {
  if (playable_ == playable) return;
  playable_ = playable;
  Rebuild();
}

void CardView::SetFrameTexture(const std::string& path) {
  frame_path_ = path;
  Rebuild();
}

void CardView::SetArtTexture(const std::string& path) {
  art_path_ = path;
  Rebuild();
}

void CardView::SetFullCardTexture(const std::string& path) {
  full_path_ = path;
  Rebuild();
}

void CardView::PlayToCenter(const std::function<void()>& on_done) {
  Node* parent = getParent();
  if (!parent) {
    if (on_done) on_done();
    return;
  }

  const Size visible = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();
  // 屏幕中心换算到父节点的局部坐标
  const Vec2 center_world = origin + Vec2(visible.width / 2, visible.height / 2);
  const Vec2 target = parent->convertToNodeSpace(center_world);

  // 自身位置也要跟着走，否则 content_ 会飞出父节点可见范围。
  const Vec2 self_target =
      target - Vec2(0.0f, selected_ ? 18.0f : 0.0f);

  auto move_self = MoveTo::create(0.16f, self_target);
  auto scale = ScaleTo::create(0.16f, 1.15f);
  auto fade = FadeTo::create(0.16f, 210);
  auto group = Spawn::create(move_self, scale, fade, nullptr);
  auto done = CallFunc::create([on_done]() {
    if (on_done) on_done();
  });
  runAction(Sequence::create(EaseOut::create(group, 2.0f), done, nullptr));
}

// -----------------------------------------------------------------------------
// 绘制
// -----------------------------------------------------------------------------

cocos2d::Color4F CardView::TypeColor() const {
  switch (type_) {
    case CardType::kAttack: return Color4F(0.86f, 0.32f, 0.30f, 1.0f);  // 红
    case CardType::kSkill:  return Color4F(0.28f, 0.58f, 0.88f, 1.0f);  // 蓝
    case CardType::kPower:  return Color4F(0.62f, 0.38f, 0.85f, 1.0f);  // 紫
    case CardType::kStatus: return Color4F(0.55f, 0.55f, 0.55f, 1.0f);  // 灰
    case CardType::kCurse:  return Color4F(0.35f, 0.20f, 0.20f, 1.0f);  // 暗红
  }
  return Color4F(0.80f, 0.80f, 0.80f, 1.0f);
}

const char* CardView::TypeName() const {
  switch (type_) {
    case CardType::kAttack: return "攻击";
    case CardType::kSkill:  return "技能";
    case CardType::kPower:  return "能力";
    case CardType::kStatus: return "状态";
    case CardType::kCurse:  return "诅咒";
  }
  return "";
}

void CardView::Rebuild() {
  if (!content_) return;

  content_->removeAllChildren();
  frame_sprite_ = nullptr;
  art_sprite_ = nullptr;
  bg_ = nullptr;
  cost_label_ = nullptr;
  name_label_ = nullptr;
  desc_label_ = nullptr;
  tag_label_ = nullptr;
  type_label_ = nullptr;
  full_art_loaded_ = false;

  const float w = kWidth;
  const float h = kHeight;
  const Vec2 bl(-w / 2, -h / 2);
  const Vec2 tr(w / 2, h / 2);

  // 选中时整体上浮，让玩家看清"我选了哪张"。
  content_->setPosition(Vec2(0, selected_ ? 18.0f : 0.0f));

  // 0. 整张卡面素材：铺满整张卡，不再画费用/名称/描述——
  //    这些信息素材里已经画好了，再叠一层会重影。
  //    素材加载失败时落到下面的色块分支，不至于变空白。
  if (!full_path_.empty()) {
    if (Sprite* art = Sprite::create(full_path_)) {
      full_art_loaded_ = true;
      const Size s = art->getContentSize();
      if (s.width > 0 && s.height > 0) {
        art->setScale(w / s.width, h / s.height);
      }
      art->setPosition(Vec2::ZERO);
      content_->addChild(art, 0);

      bg_ = DrawNode::create();
      if (!playable_) {
        // 不可打出：压暗而不是变透明，否则看不清卡面
        bg_->drawSolidRect(bl, tr, Color4F(0.0f, 0.0f, 0.0f, 0.5f));
      }
      if (selected_) {
        const Color4F gold(1.0f, 0.90f, 0.45f, 1.0f);
        bg_->drawRect(bl, tr, gold);
        bg_->drawRect(bl + Vec2(1.5f, 1.5f), tr - Vec2(1.5f, 1.5f), gold);
      } else if (playable_) {
        bg_->drawRect(bl, tr, TypeColor());
      }
      content_->addChild(bg_, 1);
      return;
    }
  }

  // 1. 卡图（有素材才画，画在卡框下面）
  if (!art_path_.empty()) {
    art_sprite_ = Sprite::create(art_path_);
    if (art_sprite_) {
      const Size art_size = art_sprite_->getContentSize();
      if (art_size.width > 0 && art_size.height > 0) {
        art_sprite_->setScale(w / art_size.width,
                              (h * 0.42f) / art_size.height);
      }
      art_sprite_->setPosition(Vec2(0, h / 2 - h * 0.21f - 8));
      content_->addChild(art_sprite_, 0);
    }
  }

  // 2. 底色 + 边框
  const Color4F card_bg =
      playable_ ? Color4F(0.13f, 0.14f, 0.19f, 0.97f)
                : Color4F(0.17f, 0.17f, 0.17f, 0.97f);
  const Color4F border =
      selected_ ? Color4F(1.0f, 0.90f, 0.45f, 1.0f)
                : (playable_ ? TypeColor() : Color4F(0.45f, 0.45f, 0.45f, 1.0f));

  bg_ = DrawNode::create();
  bg_->drawSolidRect(bl, tr, card_bg);
  // 描边：DrawNode 的三参数 drawRect 是 1px 外框，
  // 想加粗就再套一圈内缩 1px 的框，比五参数版本更直观。
  bg_->drawRect(bl, tr, border);
  bg_->drawRect(bl + Vec2(1.0f, 1.0f), tr - Vec2(1.0f, 1.0f), border);

  // 3. 类型色条：费用圆下面一条横线，一眼能分出攻击/技能
  const float band_y = h / 2 - 38.0f;
  bg_->drawSolidRect(Vec2(-w / 2 + 4, band_y - 1.0f),
                     Vec2(w / 2 - 4, band_y + 1.0f),
                     playable_ ? TypeColor() : Color4F(0.45f, 0.45f, 0.45f, 1.0f));

  // 4. 费用圆
  const Vec2 cost_center(-w / 2 + 18.0f, h / 2 - 19.0f);
  bg_->drawSolidCircle(cost_center, 14.0f, 0.0f, 24,
                       Color4F(0.05f, 0.06f, 0.10f, 1.0f));
  bg_->drawCircle(cost_center, 14.0f, 0.0f, 24, false,
                  playable_ ? Color4F(1.0f, 0.85f, 0.35f, 1.0f)
                            : Color4F(0.50f, 0.50f, 0.50f, 1.0f));
  content_->addChild(bg_, 1);

  // 5. 费用数字
  cost_label_ = Label::createWithSystemFont(std::to_string(cost_), kNumFont, 22);
  cost_label_->setPosition(cost_center);
  cost_label_->setTextColor(playable_ ? Color4B::WHITE
                                      : Color4B(160, 160, 160, 255));
  content_->addChild(cost_label_, 2);

  // 6. 名称（费用圆右侧）
  name_label_ = Label::createWithSystemFont(name_, kCjkFont, 18);
  name_label_->setAnchorPoint(Vec2(0.0f, 0.5f));
  name_label_->setPosition(Vec2(-w / 2 + 36.0f, h / 2 - 19.0f));
  name_label_->setTextColor(playable_ ? Color4B::WHITE
                                      : Color4B(150, 150, 150, 255));
  // 名字太长就缩一点，避免压到边框
  if (name_label_->getContentSize().width > w - 44.0f) {
    name_label_->setScale((w - 44.0f) / name_label_->getContentSize().width);
  }
  content_->addChild(name_label_, 2);

  // 7. 描述（自动换行）
  desc_label_ = Label::createWithSystemFont(
      desc_, kCjkFont, 14, Size(w - 14.0f, h * 0.5f),
      TextHAlignment::CENTER, TextVAlignment::TOP);
  desc_label_->setPosition(Vec2(0, -14.0f));
  desc_label_->setTextColor(playable_ ? Color4B(226, 226, 232, 255)
                                      : Color4B(140, 140, 140, 255));
  content_->addChild(desc_label_, 2);

  // 8. 左下角类型、右下角"消耗"
  type_label_ = Label::createWithSystemFont(TypeName(), kCjkFont, 12);
  type_label_->setAnchorPoint(Vec2(0.0f, 0.5f));
  type_label_->setPosition(Vec2(-w / 2 + 7.0f, -h / 2 + 12.0f));
  type_label_->setTextColor(Color4B(150, 150, 160, 255));
  content_->addChild(type_label_, 2);

  if (exhaust_) {
    tag_label_ = Label::createWithSystemFont("消耗", kCjkFont, 12);
    tag_label_->setAnchorPoint(Vec2(1.0f, 0.5f));
    tag_label_->setPosition(Vec2(w / 2 - 7.0f, -h / 2 + 12.0f));
    tag_label_->setTextColor(Color4B(220, 160, 90, 255));
    content_->addChild(tag_label_, 2);
  }

  // 9. 卡框贴图（有素材才画，盖在最上层）
  if (!frame_path_.empty()) {
    frame_sprite_ = Sprite::create(frame_path_);
    if (frame_sprite_) {
      const Size s = frame_sprite_->getContentSize();
      if (s.width > 0 && s.height > 0) {
        frame_sprite_->setScale(w / s.width, h / s.height);
      }
      frame_sprite_->setPosition(Vec2::ZERO);
      content_->addChild(frame_sprite_, 3);
    }
  }
}

// -----------------------------------------------------------------------------
// 点击
// -----------------------------------------------------------------------------

bool CardView::onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* /*event*/) {
  const Vec2 p = convertTouchToNodeSpace(touch);
  const Rect box(-kWidth / 2, -kHeight / 2, kWidth, kHeight);
  return box.containsPoint(p);
}

void CardView::onTouchEnded(cocos2d::Touch* touch, cocos2d::Event* /*event*/) {
  const Vec2 p = convertTouchToNodeSpace(touch);
  const Rect box(-kWidth / 2, -kHeight / 2, kWidth, kHeight);
  // 手指/鼠标移出卡面再松开，不算点击。
  if (!box.containsPoint(p)) return;
  if (on_tap) on_tap(instance_id_);
}

}  // namespace ccg
