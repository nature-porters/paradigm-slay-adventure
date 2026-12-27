// =============================================================================
// 文件：Classes/ui/MapView.h
// 模块：ui（地图界面）
// 所有者：C
// 消费者：D 的 MapScene
//
// 职责：把一张 MapGraphView 画成"节点 + 连线"的地图。
//   - 可达节点高亮（白框）
//   - 已访问节点置灰
//   - 当前节点加金色光圈
//   - 点击可达节点回调 on_node_selected(id)
//
// 渲染策略：节点用 maps/icon_node_*.png 图标；没有对应图标的类型（事件）退回圆形+文字。
// =============================================================================
#pragma once

#include <functional>
#include <map>
#include <set>
#include <vector>

#include "cocos2d.h"
#include "ui/MapGraphView.h"

namespace ccg {

class MapView : public cocos2d::Node {
 public:
  static MapView* create();
  virtual bool init() override;

  // 绑定一张地图视图 + 当前节点，重建整个显示。
  void Bind(const MapGraphView& graph, int current);

  // 标记哪些节点可达（高亮）。进入节点后由 MapScene 调用。
  void SetReachable(const std::vector<int>& ids);

  // 玩家点了一个可达节点，回调传节点 id。
  std::function<void(int)> on_node_selected;

 private:
  // 悬停可放大的节点（仅可达节点会放大）。
  struct HoverNode {
    cocos2d::Node* node = nullptr;
    cocos2d::Vec2 center;
    bool reachable = false;
    bool hovered = false;
  };

  void Rebuild();
  cocos2d::Vec2 PositionFor(int row, int index, int count) const;
  cocos2d::Color4F ColorFor(NodeType type) const;
  const char* LabelFor(NodeType type) const;
  // 节点类型 -> 图标素材路径；没有对应素材（如事件）返回 nullptr，走色块兜底。
  const char* IconFor(NodeType type) const;
  bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event);
  void OnMouseMove(const cocos2d::Vec2& position);
  // 构造发光光圈（软光晕 + 清晰圆环 + 呼吸动画）。
  cocos2d::Node* BuildHalo(const cocos2d::Color4F& color, float ring_radius);

  MapGraphView graph_;
  int current_ = -1;
  std::set<int> reachable_;

  // 布局参数
  float node_radius_ = 26.0f;
  float row_gap_ = 80.0f;    // 行与行之间的垂直间距
  float col_gap_ = 110.0f;   // 同行的节点水平间距
  float margin_ = 60.0f;     // 四周留白

  cocos2d::DrawNode* edges_node_ = nullptr;      // 连线层
  std::map<int, cocos2d::Vec2> positions_;       // id -> 屏幕坐标（点击命中用）
  std::map<int, cocos2d::Node*> node_views_;     // id -> 节点容器（清理用）
  std::vector<HoverNode> hover_nodes_;           // 悬停放大的节点
};

}  // namespace ccg
