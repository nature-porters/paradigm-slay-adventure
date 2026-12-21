// =============================================================================
// 文件：Classes/adventure/MapManager.h
// 模块：adventure（地图）
// 所有者：C
// 消费者：C 的 RunManager，D 的 MapScene
//
// 职责：加载/生成一张章节地图，回答"从当前节点能去哪"。
//
// 地图规则：
//   - 7 行，每行 2-3 个节点；
//   - 只能往下一行走，禁止回边；
//   - 每个节点至少有一条入边、一条出边（最后一行除外）；
//   - 最后一行为 Boss，只有一个节点；
//   - 校验器检查：无孤立节点、无回边、Boss 可达。
// =============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "adventure/MapNode.h"

namespace ccg {

class MapManager {
 public:
  // 从 chapter1.json 加载。节点 id、row、type、encounter、next 都来自文件。
  bool LoadFromJson(const std::string& path, std::string* error);

  // 没有配表时的兜底：按 seed 随机生成一张 7 行图（StS 路径追踪风格）。
  // 同一个 seed 生成同样的图（用于测试和"随机地图"扩展）。
  // 生成结果保证通过 Validate。
  void Generate(uint64_t seed);

  // 校验地图结构，三条规则（对应任务书"校验器"）：
  //   1) 无孤立节点：除首行外每个节点至少一条入边，除末行外至少一条出边；
  //   2) 无回边：next 只能指向 row + 1 的节点；
  //   3) Boss 可达：从起点出发能走到最后一行的节点。
  // 通过返回 true；否则把第一条错误写进 error 并返回 false。
  bool Validate(std::string* error) const;

  // 按 id 查节点。查不到返回 nullptr。
  const MapNode* Get(int id) const;

  // 从 current 出发能去的节点。空表示已到终点。
  std::vector<int> Reachable(int current) const;

  // 判断 from -> to 是否是合法的一步（to 在 from.next 里）。
  bool CanMove(int from, int to) const;

  int start_node() const { return start_node_; }
  int rows() const { return rows_; }
  const std::vector<MapNode>& nodes() const { return nodes_; }

  // 标记节点已访问。RunManager 进入节点时调用。
  void MarkVisited(int id);

  // 撤销节点已访问标记。RunManager 中止节点时调用（战斗返回 / 休息取消）。
  void UnmarkVisited(int id);

 private:
  std::vector<MapNode> nodes_;
  int start_node_ = 0;
  int rows_ = 0;
};

}  // namespace ccg
