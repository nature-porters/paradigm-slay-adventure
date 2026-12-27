// =============================================================================
// 文件：Classes/adventure/MapNode.h
// 模块：adventure（地图节点）
// 所有者：C
// 消费者：C 的 MapManager / MapView，D 的 MapScene
//
// 一个节点就是地图上的一个圆圈：第几行、什么类型、打完去哪。
// 节点之间的连接是单向的（只能往下一行走），所以整张图是一个 DAG。
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

struct MapNode {
  int id = 0;        // 图内唯一
  int row = 0;       // 第几行，从 0 开始
  NodeType type = NodeType::kBattle;

  // 战斗/精英/首领节点必填，对应 encounters.json 的 id。
  // 其他类型留空。
  std::string encounter;

  // 事件节点（kEvent）必填，对应 events.json 的 id。
  // 其他类型留空。
  std::string event;

  // 下一行可以去的节点 id。空表示终点（Boss 之后）。
  // 只允许指向 row + 1 的节点，校验器会检查。
  std::vector<int> next;

  // 运行时标记：是否已经走过。由 RunManager 维护，不写进地图配置。
  bool visited = false;

  // 是否是需要进战斗的节点（战斗/精英/首领）。
  bool IsCombat() const {
    return type == NodeType::kBattle || type == NodeType::kElite ||
           type == NodeType::kBoss;
  }
};

}  // namespace ccg
