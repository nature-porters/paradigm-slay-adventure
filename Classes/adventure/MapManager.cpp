// =============================================================================
// 文件：Classes/adventure/MapManager.cpp
// 负责人：C
//
// 地图的完整实现：
//   1. 查询   —— 按 id 找节点、找下一批可达节点、判断一步是否合法；
//   2. 生成   —— 按 seed 用"路径追踪"生成一张 7 行 DAG（参考《杀戮尖塔》算法）；
//   3. 加载   —— 从 chapter1.json 读地图（nlohmann/json）；
//   4. 校验   —— 无孤立节点、无回边、Boss 可达。
// =============================================================================
#include "adventure/MapManager.h"

#include <algorithm>
#include <fstream>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>

#include "common/Rng.h"

// 本仓库把 nlohmann/json 单头文件放在 third_party/nlohmann_json/json.hpp，
// 所以这里 include <json.hpp>，编译时加 -I third_party/nlohmann_json。
// 若以后把目录改成标准的 third_party/nlohmann/，请改回 <nlohmann/json.hpp>。
#include <nlohmann_json/json.hpp>

namespace ccg {

namespace {

// 地图生成参数（与 docs/04-C-冒险与地图.md 第 3 节一致）。
constexpr int kMapRows = 7;     // 总行数（含起点和 Boss）
constexpr int kMinMidRow = 2;   // 中间行最少节点数
constexpr int kMaxMidRow = 3;   // 中间行最多节点数
constexpr int kPathCount = 4;   // 描多少条从起点到 Boss 的路径

// "battle"/"elite"/"rest"/"treasure"/"event"/"boss" -> NodeType。
// 未知字符串按普通战斗兜底，避免一张图因为一个拼写错误整体加载失败。
NodeType ParseNodeType(const std::string& s) {
  if (s == "elite") return NodeType::kElite;
  if (s == "rest") return NodeType::kRest;
  if (s == "treasure") return NodeType::kTreasure;
  if (s == "event") return NodeType::kEvent;
  if (s == "boss") return NodeType::kBoss;
  return NodeType::kBattle;  // 默认，也覆盖 "battle"
}

// 战斗节点随机挑一个遭遇。encounters.json 里的 id。
const char* kBattleEncounters[] = {
    "encounter_slime", "encounter_cultist", "encounter_slimes"};

// 事件节点随机挑一个事件。events.json 里的 id。
const char* kEvents[] = {
    "miner", "bonfire", "wandering_merchant", "mysterious_altar", "blacksmith"};

}  // namespace

// -----------------------------------------------------------------------------
// 查询
// -----------------------------------------------------------------------------

const MapNode* MapManager::Get(int id) const {
  for (const auto& node : nodes_) {
    if (node.id == id) {
      return &node;
    }
  }
  return nullptr;
}

std::vector<int> MapManager::Reachable(int current) const {
  const MapNode* node = Get(current);
  if (node == nullptr) {
    return {};
  }
  return node->next;
}

bool MapManager::CanMove(int from, int to) const {
  const MapNode* node = Get(from);
  if (node == nullptr) {
    return false;
  }
  return std::find(node->next.begin(), node->next.end(), to) !=
         node->next.end();
}

void MapManager::MarkVisited(int id) {
  for (auto& node : nodes_) {
    if (node.id == id) {
      node.visited = true;
      return;
    }
  }
}

void MapManager::UnmarkVisited(int id) {
  for (auto& node : nodes_) {
    if (node.id == id) {
      node.visited = false;
      return;
    }
  }
}

// -----------------------------------------------------------------------------
// 生成（StS 路径追踪风格）
//
// 思路（参考社区逆向出的《杀戮尖塔》地图算法，简化成 7 行 × 2-3 节点）：
//   1. 定每行节点数：首行 1（起点）、末行 1（Boss）、中间行 2-3；
//   2. 从起点往 Boss 描 kPathCount 条路径，每步只横移 -1/0/+1 列，
//      路径重叠即合并，形成"扇形散开再收敛到 Boss"的经典形状；
//   3. 补齐孤立节点（补入边/出边），保证每个节点都可进可出。
//
// 这样构造出的图天然满足：无回边、无孤立节点、Boss 必达。
// -----------------------------------------------------------------------------
void MapManager::Generate(uint64_t seed) {
  Rng rng(seed);

  nodes_.clear();
  rows_ = kMapRows;
  start_node_ = 0;

  // 1. 每行节点数
  std::vector<int> count(kMapRows, 0);
  count[0] = 1;
  count[kMapRows - 1] = 1;
  for (int r = 1; r < kMapRows - 1; ++r) {
    count[r] = rng.Range(kMinMidRow, kMaxMidRow);
  }

  // 每行第一个节点的 id（节点按行、按列顺序连续编号）。
  std::vector<int> first_id(kMapRows, 0);
  for (int r = 1; r < kMapRows; ++r) {
    first_id[r] = first_id[r - 1] + count[r - 1];
  }

  // 2. 创建节点（先给默认类型，第 5 步再细化）。
  for (int r = 0; r < kMapRows; ++r) {
    for (int c = 0; c < count[r]; ++c) {
      MapNode node;
      node.id = first_id[r] + c;
      node.row = r;
      node.type = (r == kMapRows - 1) ? NodeType::kBoss : NodeType::kBattle;
      nodes_.push_back(node);
    }
  }

  // (row, col) -> 节点 id；加一条去重边。
  auto at = [&](int row, int col) { return first_id[row] + col; };
  auto add_edge = [&](int from, int to) {
    MapNode& f = nodes_[from];
    if (std::find(f.next.begin(), f.next.end(), to) == f.next.end()) {
      f.next.push_back(to);
    }
  };

  // 3. 描路径：每条从 (0,0) 走到 (kMapRows-1, 0)，每步横移 -1/0/+1。
  for (int p = 0; p < kPathCount; ++p) {
    std::vector<int> col(kMapRows, 0);
    col[0] = 0;
    col[kMapRows - 1] = 0;
    for (int r = 1; r < kMapRows - 1; ++r) {
      const int lo = std::max(0, col[r - 1] - 1);
      const int hi = std::min(count[r] - 1, col[r - 1] + 1);
      col[r] = (hi <= lo) ? lo : rng.Range(lo, hi);
    }
    for (int r = 0; r < kMapRows - 1; ++r) {
      add_edge(at(r, col[r]), at(r + 1, col[r + 1]));
    }
  }

  // 4. 补齐孤立节点：入度为 0 的补入边，出度为 0 的补出边。
  for (int r = 1; r < kMapRows; ++r) {
    for (int c = 0; c < count[r]; ++c) {
      const int id = at(r, c);
      bool has_in = false;
      for (const auto& n : nodes_) {
        if (std::find(n.next.begin(), n.next.end(), id) != n.next.end()) {
          has_in = true;
          break;
        }
      }
      if (!has_in) {
        add_edge(at(r - 1, rng.Range(0, count[r - 1] - 1)), id);
      }
    }
  }
  for (int r = 0; r < kMapRows - 1; ++r) {
    for (int c = 0; c < count[r]; ++c) {
      const int id = at(r, c);
      if (nodes_[id].next.empty()) {
        add_edge(id, at(r + 1, rng.Range(0, count[r + 1] - 1)));
      }
    }
  }

  // 5. 分配节点类型与遭遇。
  //    规则（参考 StS）：首行=战斗，末行=Boss，Boss 前一行=休息；
  //    中间行加权随机，战斗为主，混入精英/休息/宝箱/事件。
  for (int r = 0; r < kMapRows; ++r) {
    for (int c = 0; c < count[r]; ++c) {
      MapNode& node = nodes_[at(r, c)];
      if (r == 0) {
        node.type = NodeType::kBattle;
        node.encounter = "encounter_slime";
      } else if (r == kMapRows - 1) {
        node.type = NodeType::kBoss;
        node.encounter = "encounter_slime_boss";
      } else if (r == kMapRows - 2) {
        node.type = NodeType::kRest;
        node.encounter = "";
      } else {
        const int roll = rng.Range(0, 99);
        NodeType t = NodeType::kBattle;
        if (roll < 50) t = NodeType::kBattle;
        else if (roll < 60) t = NodeType::kElite;
        else if (roll < 75) t = NodeType::kRest;
        else if (roll < 87) t = NodeType::kTreasure;
        else t = NodeType::kEvent;

        node.type = t;
        if (t == NodeType::kBattle) {
          node.encounter =
              kBattleEncounters[rng.Range(0, 2)];
        } else if (t == NodeType::kElite) {
          node.encounter = "encounter_nob";
        } else if (t == NodeType::kEvent) {
          node.event =
              kEvents[rng.Range(0, static_cast<int>(
                                       sizeof(kEvents) / sizeof(kEvents[0])) -
                                       1)];
        } else {
          node.encounter = "";
        }
      }
    }
  }

  // next 排序，输出更稳定可读（对结构无影响）。
  for (auto& n : nodes_) {
    std::sort(n.next.begin(), n.next.end());
  }
}

// -----------------------------------------------------------------------------
// 加载 chapter1.json
// -----------------------------------------------------------------------------

bool MapManager::LoadFromJson(const std::string& path, std::string* error) {
  auto fail = [&](const std::string& msg) {
    if (error != nullptr) *error = msg;
    return false;
  };

  std::ifstream in(path);
  if (!in.is_open()) {
    return fail("无法打开地图文件: " + path);
  }

  nlohmann::json j;
  try {
    in >> j;
  } catch (const std::exception& e) {
    return fail(std::string("地图 JSON 解析失败: ") + e.what());
  }

  if (!j.contains("nodes") || !j["nodes"].is_array()) {
    return fail("地图 JSON 缺少 nodes 数组");
  }

  nodes_.clear();
  rows_ = j.value("rows", 0);
  start_node_ = j.value("start_node", 0);

  for (const auto& item : j["nodes"]) {
    MapNode node;
    node.id = item.value("id", 0);
    node.row = item.value("row", 0);
    node.type = ParseNodeType(item.value("type", "battle"));
    node.encounter = item.value("encounter", "");
    node.event = item.value("event", "");
    node.next = item.value("next", std::vector<int>{});
    node.visited = false;
    nodes_.push_back(node);
  }

  // 加载完立刻校验，坏地图不能进入游戏。
  std::string verr;
  if (!Validate(&verr)) {
    nodes_.clear();
    return fail("地图校验失败: " + verr);
  }

  return true;
}

// -----------------------------------------------------------------------------
// 校验
// -----------------------------------------------------------------------------

bool MapManager::Validate(std::string* error) const {
  auto fail = [&](const std::string& msg) {
    if (error != nullptr) *error = msg;
    return false;
  };

  if (nodes_.empty()) {
    return fail("地图为空");
  }

  // 1. 回边检查 + 入度统计。
  std::unordered_map<int, int> indegree;
  for (const auto& n : nodes_) {
    for (int to : n.next) {
      const MapNode* target = Get(to);
      if (target == nullptr) {
        return fail("节点 " + std::to_string(n.id) +
                    " 的 next 指向不存在的节点 " + std::to_string(to));
      }
      if (target->row != n.row + 1) {
        return fail("节点 " + std::to_string(n.id) + " -> " +
                    std::to_string(to) + " 没有走到下一行（存在回边/跨行边）");
      }
      ++indegree[to];
    }
  }

  // 2. 无孤立节点：除首行外每节点有入边，除末行外每节点有出边。
  for (const auto& n : nodes_) {
    if (n.row > 0 && indegree[n.id] == 0) {
      return fail("节点 " + std::to_string(n.id) + " 没有入边（孤立）");
    }
    const bool is_last_row = (n.row == rows_ - 1);
    if (!is_last_row && n.next.empty()) {
      return fail("节点 " + std::to_string(n.id) + " 没有出边（孤立）");
    }
  }

  // 3. Boss 可达：从起点 BFS，最后一行的每个节点都必须能走到。
  std::set<int> seen;
  std::queue<int> q;
  q.push(start_node_);
  seen.insert(start_node_);
  while (!q.empty()) {
    const int cur = q.front();
    q.pop();
    const MapNode* node = Get(cur);
    if (node == nullptr) continue;
    for (int next : node->next) {
      if (seen.insert(next).second) {
        q.push(next);
      }
    }
  }
  for (const auto& n : nodes_) {
    if (n.row == rows_ - 1 && seen.count(n.id) == 0) {
      return fail("Boss 节点 " + std::to_string(n.id) + " 不可达");
    }
  }

  return true;
}

}  // namespace ccg
