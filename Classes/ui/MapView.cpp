// =============================================================================
// 文件：Classes/ui/MapView.cpp
// 负责人：C
//
// 地图界面的实现：节点用 maps/icon_node_*.png 图标，连线用直线。
// 没有对应图标的节点类型（如事件）退回 DrawNode 圆形 + 类型文字。
// =============================================================================
#include "ui/MapView.h"
#include "ui/UiTheme.h"

#include <algorithm>

USING_NS_CC;

namespace ccg {

namespace {
// 连线：深色、加粗（drawSegment 的 radius 是半宽，约 6px），比原来的 1px 灰线清晰。
constexpr float kEdgeThickness = 3.0f;
// 悬停放大倍数与动画 tag。
constexpr float kHoverScale = 1.2f;
constexpr int kHoverActionTag = 0x7A0D;
// 光圈素材（1440x1444 放射光晕，中心透明）：主光环在源图里的半径，用于按节点尺寸缩放。
constexpr const char* kRingTexture = "maps/yellow_ring.png";
constexpr float kRingBandSourceRadius = 629.0f;
}  // namespace

MapView* MapView::create() {
  MapView* view = new (std::nothrow) MapView();
  if (view && view->init()) {
    view->autorelease();
    return view;
  }
  CC_SAFE_DELETE(view);
  return nullptr;
}

bool MapView::init() {
  if (!Node::init()) return false;

  setContentSize(Director::getInstance()->getVisibleSize());

  edges_node_ = DrawNode::create();
  addChild(edges_node_, 0);

  auto listener = EventListenerTouchOneByOne::create();
  listener->onTouchBegan = CC_CALLBACK_2(MapView::onTouchBegan, this);
  _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

  // 鼠标移动：悬停的可达节点放大，移开后恢复。
  auto* mouseListener = EventListenerMouse::create();
  mouseListener->onMouseMove = [this](Event* event) {
    auto* mouse = static_cast<EventMouse*>(event);
    OnMouseMove(convertToNodeSpace(mouse->getLocationInView()));
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouseListener, this);

  return true;
}

void MapView::Bind(const MapGraphView& graph, int current) {
  graph_ = graph;
  current_ = current;
  reachable_.clear();
  Rebuild();
}

void MapView::SetReachable(const std::vector<int>& ids) {
  reachable_.clear();
  for (int id : ids) reachable_.insert(id);
  Rebuild();
}

void MapView::Rebuild() {
  // 清理上一次的节点视图。
  for (auto& kv : node_views_) kv.second->removeFromParent();
  node_views_.clear();
  positions_.clear();
  hover_nodes_.clear();
  edges_node_->clear();

  if (graph_.nodes.empty()) return;

  // 1. 每行节点数 + 最大行号（用于垂直布局）。
  int max_row = 0;
  std::map<int, int> count_per_row;
  for (const auto& n : graph_.nodes) {
    max_row = std::max(max_row, n.row);
    ++count_per_row[n.row];
  }

  const Size visible = Director::getInstance()->getVisibleSize();
  const float center_x = visible.width / 2;

  // 2. 计算每个节点的位置（row 0 在底部，向上递增）。
  std::map<int, int> idx_per_row;
  for (const auto& n : graph_.nodes) {
    const int count = count_per_row[n.row];
    const int idx = idx_per_row[n.row]++;
    const float x = center_x + (idx - (count - 1) / 2.0f) * col_gap_;
    const float y = margin_ + n.row * row_gap_;
    positions_[n.id] = Vec2(x, y);
  }

  // 3. 画连线：深色 + 加粗，比原来的 1px 灰线更清晰。
  for (const auto& e : graph_.edges) {
    auto a = positions_.find(e.first);
    auto b = positions_.find(e.second);
    if (a != positions_.end() && b != positions_.end()) {
      edges_node_->drawSegment(a->second, b->second, kEdgeThickness,
                               Color4F(0.08f, 0.10f, 0.14f, 1.0f));
    }
  }

  // 4. 画节点：有素材用 icon_node_*.png，没有的类型退回色块+文字。
  for (const auto& n : graph_.nodes) {
    const Vec2 p = positions_[n.id];
    const bool is_current = (n.id == current_);
    const bool is_reachable = reachable_.count(n.id) > 0;

    auto container = Node::create();
    container->setPosition(p);

    // 发光光圈：当前=金、可达=白，带呼吸动画，画在图标下面一层。
    if (is_current || is_reachable) {
      const Color4F halo_color = is_current
          ? Color4F(1.0f, 0.82f, 0.15f, 1.0f)
          : Color4F(1.0f, 1.0f, 1.0f, 1.0f);
      const float ring_radius = node_radius_ + (is_current ? 7.0f : 5.0f);
      container->addChild(BuildHalo(halo_color, ring_radius), 0);
    }

    const char* path = IconFor(n.type);
    auto* icon = path && FileUtils::getInstance()->isFileExist(path)
                     ? Sprite::create(path) : nullptr;
    if (icon != nullptr) {
      // 图标按 96x96 原图缩放到节点直径（约 52px），与原来的圆同尺寸。
      const Size isize = icon->getContentSize();
      if (isize.width > 0.0f) {
        icon->setScale((node_radius_ * 2.0f) / isize.width);
      }
      if (n.visited && !is_current) {
        icon->setColor(Color3B(110, 110, 110));  // 已访问置灰
      }
      container->addChild(icon, 1);
    } else {
      Color4F color = ColorFor(n.type);
      if (n.visited && !is_current) {
        color = Color4F(0.45f, 0.45f, 0.45f, 0.7f);  // 已访问置灰
      }

      auto dot = DrawNode::create();
      dot->drawSolidCircle(Vec2::ZERO, node_radius_, 0.0f, 32, color);
      container->addChild(dot, 1);

      auto label = Label::createWithSystemFont(LabelFor(n.type), ui_theme::kFont, 18);
      label->setTextColor(Color4B::WHITE);
      container->addChild(label, 2);
    }

    // 仅可达节点参与悬停放大（它们才是可被"选择"的节点）。
    if (is_reachable) {
      HoverNode hover;
      hover.node = container;
      hover.center = p;
      hover.reachable = true;
      hover_nodes_.push_back(hover);
    }

    addChild(container, 1);
    node_views_[n.id] = container;
  }
}

cocos2d::Color4F MapView::ColorFor(NodeType type) const {
  switch (type) {
    case NodeType::kBattle: return Color4F(0.85f, 0.30f, 0.30f, 1.0f);    // 红
    case NodeType::kElite: return Color4F(0.90f, 0.50f, 0.10f, 1.0f);     // 橙
    case NodeType::kRest: return Color4F(0.20f, 0.65f, 0.30f, 1.0f);      // 绿
    case NodeType::kTreasure: return Color4F(0.90f, 0.80f, 0.20f, 1.0f);  // 金
    case NodeType::kEvent: return Color4F(0.50f, 0.40f, 0.90f, 1.0f);     // 紫
    case NodeType::kBoss: return Color4F(0.60f, 0.10f, 0.10f, 1.0f);      // 深红
  }
  return Color4F(0.80f, 0.80f, 0.80f, 1.0f);
}

const char* MapView::LabelFor(NodeType type) const {
  switch (type) {
    case NodeType::kBattle: return "M";      // monster
    case NodeType::kElite: return "E";       // elite
    case NodeType::kRest: return "R";        // rest
    case NodeType::kTreasure: return "T";    // treasure
    case NodeType::kEvent: return "?";       // event
    case NodeType::kBoss: return "BOSS";
  }
  return "";
}

const char* MapView::IconFor(NodeType type) const {
  switch (type) {
    case NodeType::kBattle: return "maps/icon_node_battle.png";
    case NodeType::kElite: return "maps/icon_node_elite.png";
    case NodeType::kRest: return "maps/icon_node_rest.png";
    case NodeType::kTreasure: return "maps/icon_node_treasure.png";
    case NodeType::kBoss: return "maps/icon_node_boss.png";
    case NodeType::kEvent: return nullptr;  // 暂无事件图标，走色块兜底
  }
  return nullptr;
}

bool MapView::onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event) {
  const Vec2 p = convertTouchToNodeSpace(touch);
  for (const auto& kv : positions_) {
    if (p.getDistance(kv.second) <= node_radius_ + 8.0f) {
      const int id = kv.first;
      if (reachable_.count(id) > 0 && on_node_selected) {
        on_node_selected(id);
        return true;
      }
    }
  }
  return false;
}

void MapView::OnMouseMove(const cocos2d::Vec2& position) {
  for (auto& h : hover_nodes_) {
    if (h.node == nullptr) continue;
    const bool inside = position.getDistance(h.center) <= node_radius_ + 6.0f;
    if (inside == h.hovered) continue;
    h.hovered = inside;

    // 悬停时放大，移开后恢复原大小。
    const float target = inside ? kHoverScale : 1.0f;
    h.node->stopActionByTag(kHoverActionTag);
    auto* scale = ScaleTo::create(0.12f, target);
    scale->setTag(kHoverActionTag);
    h.node->runAction(scale);
  }
}

cocos2d::Node* MapView::BuildHalo(const cocos2d::Color4F& color,
                                  float ring_radius) {
  auto* halo = Node::create();

  // 优先用素材：yellow_ring.png 是中心透明的放射光晕，主光环缩放到 ring_radius 处。
  Sprite* ring = Sprite::create(kRingTexture);
  if (ring != nullptr) {
    const Size isize = ring->getContentSize();
    if (isize.width > 0.0f) {
      ring->setScale(ring_radius / kRingBandSourceRadius);
    }
    // 贴图本身近白暖色，靠 setColor 乘色区分：当前=金、可达=白。
    ring->setColor(Color3B(static_cast<GLubyte>(color.r * 255.0f),
                           static_cast<GLubyte>(color.g * 255.0f),
                           static_cast<GLubyte>(color.b * 255.0f)));
    halo->addChild(ring, 0);

    // 放射光晕缓慢旋转，配合呼吸动画更像"发光"。
    ring->runAction(RepeatForever::create(RotateBy::create(6.0f, 360.0f)));
  } else {
    // 素材缺失：退回程序化软光晕 + 圆环。
    auto* glow = DrawNode::create();
    glow->setBlendFunc(BlendFunc::ADDITIVE);
    const float glow_base = ring_radius - 2.0f;
    const int kGlowSteps = 5;
    for (int i = 0; i < kGlowSteps; ++i) {
      const float fade = 1.0f - static_cast<float>(i) / kGlowSteps;
      glow->drawSolidCircle(Vec2::ZERO, glow_base + i * 5.0f, 0.0f, 32,
                            Color4F(color.r, color.g, color.b, 0.07f * fade));
    }
    halo->addChild(glow, 0);

    auto* ring_draw = DrawNode::create();
    ring_draw->drawCircle(Vec2::ZERO, ring_radius, 0.0f, 40, false, color);
    halo->addChild(ring_draw, 1);
  }

  // 呼吸式发光：缩放与透明度同步往返，无限循环。
  auto* pulse = Sequence::create(
      Spawn::create(ScaleTo::create(0.7f, 1.15f),
                    FadeTo::create(0.7f, 240), nullptr),
      Spawn::create(ScaleTo::create(0.7f, 0.95f),
                    FadeTo::create(0.7f, 150), nullptr),
      nullptr);
  halo->runAction(RepeatForever::create(pulse));

  return halo;
}

}  // namespace ccg
