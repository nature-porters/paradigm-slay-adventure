// =============================================================================
// MapManager 冒烟测试（C 部分）。
//
// 编译（在仓库根目录执行）：
//   g++ -std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8
//       -I Classes -I third_party/nlohmann_json
//       tests/map_smoke.cpp Classes/adventure/MapManager.cpp -o map_smoke.exe
// 运行：
//   .\map_smoke.exe
//
// 可选：把 chapter1.json 路径作为第一个参数传入，默认从仓库根目录找。
// =============================================================================
#include <cstdio>
#include <string>

#include "adventure/MapManager.h"

namespace {

const char* type_str(ccg::NodeType t) {
  switch (t) {
    case ccg::NodeType::kBattle: return "battle";
    case ccg::NodeType::kElite: return "elite";
    case ccg::NodeType::kRest: return "rest";
    case ccg::NodeType::kTreasure: return "treasure";
    case ccg::NodeType::kEvent: return "event";
    case ccg::NodeType::kBoss: return "boss";
  }
  return "?";
}

}  // namespace

int main(int argc, char** argv) {
  using namespace ccg;
  int failed = 0;
  auto check = [&](bool c, const char* name) {
    if (c) {
      std::printf("[OK] %s\n", name);
    } else {
      std::printf("[X ] %s\n", name);
      ++failed;
    }
  };

  // 1. 生成 + 校验
  {
    MapManager m;
    m.Generate(42);
    std::string err;
    check(m.Validate(&err), "生成地图通过校验");
    if (!err.empty()) std::printf("    err=%s\n", err.c_str());
    check(m.rows() == 7, "7 行");
    check(m.start_node() == 0, "起点为 0");

    int boss_count = 0;
    bool boss_ok = true;
    for (const auto& n : m.nodes()) {
      if (n.row == m.rows() - 1) {
        ++boss_count;
        if (n.type != NodeType::kBoss) boss_ok = false;
      }
    }
    check(boss_count == 1, "末行只有 1 个节点");
    check(boss_ok, "末行是 Boss");
  }

  // 2. 同 seed 确定性
  {
    MapManager a, b;
    a.Generate(123456);
    b.Generate(123456);
    bool same = a.nodes().size() == b.nodes().size();
    if (same) {
      for (size_t i = 0; i < a.nodes().size(); ++i) {
        const MapNode& na = a.nodes()[i];
        const MapNode& nb = b.nodes()[i];
        if (na.id != nb.id || na.row != nb.row || na.type != nb.type ||
            na.next != nb.next) { same = false; break; }
      }
    }
    check(same, "同 seed 生成一致");
  }

  // 3. 查询接口
  {
    MapManager m;
    m.Generate(7);
    const auto reach = m.Reachable(m.start_node());
    check(!reach.empty(), "起点有可达节点");
    check(m.CanMove(m.start_node(), reach[0]), "CanMove 起点第一步为真");
    check(m.Get(0) != nullptr, "Get(0) 非空");
    check(m.Get(99999) == nullptr, "Get(不存在) 为空");
    m.MarkVisited(0);
    check(m.Get(0)->visited, "MarkVisited 生效");
  }

  // 4. 加载 chapter1.json
  {
    const char* path = (argc > 1) ? argv[1]
                                   : "Resources/data/maps/chapter1.json";
    MapManager m;
    std::string err;
    bool ok = m.LoadFromJson(path, &err);
    check(ok, "加载 chapter1.json");
    if (ok) {
      check(m.nodes().size() == 12, "12 个节点");
      check(m.rows() == 7, "rows=7");
      std::string verr;
      check(m.Validate(&verr), "加载后校验通过");
    } else {
      std::printf("    错误: %s\n", err.c_str());
    }
  }

  // 5. 打印一张生成的地图（方便肉眼确认 StS 形状）
  {
    MapManager m;
    m.Generate(2026);
    std::printf("\n=== seed=2026 生成的地图 ===\n");
    for (int r = 0; r < m.rows(); ++r) {
      std::printf("row %d:", r);
      for (const auto& n : m.nodes()) {
        if (n.row == r) std::printf("  #%d:%s", n.id, type_str(n.type));
      }
      std::printf("\n");
    }
    std::printf("边:\n");
    for (const auto& n : m.nodes()) {
      for (int to : n.next) std::printf("  #%d -> #%d\n", n.id, to);
    }
  }

  std::printf("\n结果: %d 项失败\n", failed);
  return failed == 0 ? 0 : 1;
}
