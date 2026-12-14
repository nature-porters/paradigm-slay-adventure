// =============================================================================
// 文件：Classes/ui/MapView.cpp
// 负责人：C
//
// 地图界面的占位符实现：节点用 DrawNode 圆形 + 类型字母，连线用直线。
// 真实图标（icon_node_*.png）接入后，把 Rebuild 里画圆形的部分换成 Sprite 即可。
// =============================================================================
#include "ui/MapView.h"

#include <algorithm>

USING_NS_CC;

namespace ccg {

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

  // 3. 画连线。
  for (const auto& e : graph_.edges) {
    auto a = positions_.find(e.first);
    auto b = positions_.find(e.second);
    if (a != positions_.end() && b != positions_.end()) {
      edges_node_->drawLine(a->second, b->second,
                            Color4F(0.55f, 0.55f, 0.55f, 1.0f));
    }
  }

  // 4. 画节点。
  for (const auto& n : graph_.nodes) {
    const Vec2 p = positions_[n.id];
    const bool is_current = (n.id == current_);
    const bool is_reachable = reachable_.count(n.id) > 0;

    Color4F color = ColorFor(n.type);
    if (n.visited && !is_current) {
      color = Color4F(0.45f, 0.45f, 0.45f, 0.7f);  // 已访问置灰
    }

    auto container = Node::create();
    container->setPosition(p);

    auto dot = DrawNode::create();
    dot->drawSolidCircle(Vec2::ZERO, node_radius_, 0.0f, 32, color);
    if (is_current) {
      // 当前节点：金色光圈
      dot->drawCircle(Vec2::ZERO, node_radius_ + 5, 0.0f, 32, false,
                      Color4F(1.0f, 0.85f, 0.0f, 1.0f));
    } else if (is_reachable) {
      // 可达节点：白框
      dot->drawCircle(Vec2::ZERO, node_radius_ + 4, 0.0f, 32, false,
                      Color4F(1.0f, 1.0f, 1.0f, 1.0f));
    }
    container->addChild(dot);

    auto label = Label::createWithSystemFont(LabelFor(n.type), "Arial", 18);
    label->setTextColor(Color4B::WHITE);
    container->addChild(label);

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

}  // namespace ccg
