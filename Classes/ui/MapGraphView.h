// =============================================================================
// 文件：Classes/ui/MapGraphView.h
// 模块：ui（地图视图模型）
// 所有者：C
// 消费者：C 的 MapView，D 的 MapScene
//
// MapView 只认这个结构，不直接依赖 MapManager。这样：
//   1. MapScene 负责把 MapManager 的地图数据整理成 MapGraphView；
//   2. MapView 只负责"把这个结构画出来"，逻辑与渲染彻底解耦。
//
// 占位策略（docs/08 第 5 节）：前两周没有美术素材，节点用色块+文字，
// 后面再换成 icon_node_*.png。
// =============================================================================
#pragma once

#include <utility>
#include <vector>

#include "common/Types.h"

namespace ccg {

struct MapGraphView {
  // 一个节点的渲染所需信息（不含坐标，坐标由 MapView 按行布局计算）。
  struct NodeView {
    int id = 0;
    int row = 0;
    NodeType type = NodeType::kBattle;
    bool visited = false;
  };

  std::vector<NodeView> nodes;               // 所有节点
  std::vector<std::pair<int, int>> edges;    // 边： (from_id, to_id)
};

}  // namespace ccg
