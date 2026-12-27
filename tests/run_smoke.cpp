// =============================================================================
// RunManager 冒烟测试（C 部分）。
//
// 编译（在仓库根目录执行）：
//   g++ -std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8
//       -I Classes -I third_party/nlohmann_json
//       tests\run_smoke.cpp Classes\adventure\RunManager.cpp
//       Classes\adventure\ContentDatabase.cpp
//       Classes\adventure\RewardManager.cpp Classes\adventure\MapManager.cpp
//       -o run_smoke.exe
// 运行：
//   .\run_smoke.exe
//
// 注意：下面的 CharacterDatabase 实现是【测试专用】的最小桩，
// 因为 B 的 Character.cpp 还没提供。等 B 补上后，删掉这段即可。
// =============================================================================
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "adventure/RunManager.h"
#include "cards/Character.h"


int main() {
  using namespace ccg;
  int failed = 0;
  auto check = [&](bool c, const char* name) {
    if (c) std::printf("[OK] %s\n", name);
    else { std::printf("[X ] %s\n", name); ++failed; }
  };

  CharacterDatabase db;
  std::string err;
  if (!db.LoadFromJson("Resources/data/characters.json", &err)) {
    std::printf("加载角色失败: %s\n", err.c_str());
    return 1;
  }

  // 1. 开新局
  RunManager rm(db);
  check(rm.StartNewRun("ironwall", 42, &err), "开新局成功");
  check(rm.run().hp == 80 && rm.run().max_hp == 80, "初始血量 80");
  check(rm.run().deck.size() == 10, "初始牌组 10 张");
  check(rm.run().relics.size() == 1 && rm.run().relics[0] == "iron_heart",
        "初始遗物 iron_heart");
  check(rm.run().current_node == 0, "落在起点");
  check(rm.run().floor == 0, "floor 从 0 开始");
  check(!rm.finished(), "开局未结束");

  // 2. 可达 + 进入节点
  check(rm.ReachableNodes() == std::vector<int>({1, 2}), "起点可达 [1,2]");
  check(rm.EnterNode(1, &err), "进入节点 1");
  check(rm.run().current_node == 1 && rm.run().floor == 1, "current=1, floor=1");
  check(rm.current_node_type() == NodeType::kBattle, "节点 1 是战斗");
  check(!rm.EnterNode(5, &err), "不可达节点被拒绝");

  // 3. MakeBattleConfig
  {
    BattleConfig cfg = rm.MakeBattleConfig();
    check(cfg.players.size() == 1, "单机 1 名玩家");
    check(cfg.players[0].character == "ironwall", "玩家是 ironwall");
    check(cfg.players[0].deck.size() >= 30,
          "战斗配置带至少 30 张牌（起手 5 + 手牌堆 25）");
    check(cfg.players[0].retain_block, "铁壁 retain_block=true");
    check(!cfg.enemies.empty(), "随机遭遇仍带敌人");
    check(cfg.enemies[0].def != nullptr, "敌人带 EnemyDef 指针（内容注册表）");
  }

  // 4. 战斗结果 + 奖励 + 休息
  {
    RunManager r(db);
    r.StartNewRun("ironwall", 1, &err);
    r.EnterNode(1, &err);
    r.ApplyBattleResult(BattleResult::kVictory, 70);
    check(r.run().hp == 70 && !r.finished(), "胜利后 hp=70 且未结束");

    const size_t before = r.run().deck.size();
    r.ApplyCardReward("strike");
    check(r.run().deck.size() == before + 1, "选牌进牌组");

    r.ApplyRelicReward("ember");
    check(r.run().relics.size() == 2, "获得遗物");

    r.RestHeal(1000);
    check(r.run().hp == r.run().max_hp, "回血不超过上限");
    check(r.RestRemoveCard("strike"), "删牌成功");

    // 奖励只能出本角色卡池里、还没加入牌组的牌。
    const auto choices = r.RollCardChoices(10);
    check(std::find(choices.begin(), choices.end(), "heavy_blow") !=
              choices.end(),
          "专属卡 heavy_blow 可通过奖励解锁");
    check(std::find(choices.begin(), choices.end(), "poison_needle") ==
              choices.end(),
          "奖励不出现其他角色的 poison_needle");
    check(std::find(choices.begin(), choices.end(), "iron_wall") !=
              choices.end(),
          "奖励仍可出现未拥有的 iron_wall");
  }

  // 5. 存档 / 读档
  {
    RunManager r(db);
    r.StartNewRun("ironwall", 7, &err);
    r.EnterNode(2, &err);
    const int cur = r.run().current_node;
    const int fl = r.run().floor;
    const size_t deck = r.run().deck.size();
    check(r.Save("run_save_test.json"), "存档成功");

    RunManager r2(db);
    check(r2.Load("run_save_test.json"), "读档成功");
    check(r2.run().seed == 7 && r2.run().character == "ironwall",
          "读档 seed/角色一致");
    check(r2.run().current_node == cur && r2.run().floor == fl,
          "读档进度一致");
    check(r2.run().deck.size() == deck, "读档牌组一致");
  }

  // 6. 按敌人类型的初始手牌堆数量
  {
    RunManager r(db);
    r.StartNewRun("ironwall", 11, &err);
    r.EnterNode(1, &err);
    r.EnterNode(3, &err);
    r.EnterNode(5, &err);
    const BattleConfig elite = r.MakeBattleConfig();
    check(elite.players[0].deck.size() == 40,
          "大头地精战斗：起手 5 + 手牌堆 35");
  }
  {
    RunManager r(db);
    r.StartNewRun("ironwall", 11, &err);
    r.EnterNode(2, &err);
    r.EnterNode(4, &err);
    r.EnterNode(6, &err);
    r.EnterNode(8, &err);
    const BattleConfig elite = r.MakeBattleConfig();
    check(elite.players[0].deck.size() == 40,
          "颚虫战斗：起手 5 + 手牌堆 35");
  }
  {
    RunManager r(db);
    r.StartNewRun("ironwall", 11, &err);
    r.EnterNode(1, &err);
    r.EnterNode(3, &err);
    r.EnterNode(5, &err);
    r.EnterNode(7, &err);
    r.EnterNode(9, &err);
    r.EnterNode(11, &err);
    const BattleConfig boss = r.MakeBattleConfig();
    check(boss.players[0].deck.size() == 55,
          "首领战斗：起手 5 + 手牌堆 50");
  }

  // 7. 随机地图模式
  {
    RunManager r(db);
    check(r.StartNewRun("ironwall", 999, &err, true), "随机地图开新局");
    check(r.run().map_id == "random", "map_id 是 random");
    check(r.map().rows() == 7, "随机地图 7 行");

    // 同 seed 同地图（确定性）。
    RunManager r2(db);
    r2.StartNewRun("ironwall", 999, &err, true);
    bool same_map = r.map().nodes().size() == r2.map().nodes().size();
    for (size_t i = 0; same_map && i < r.map().nodes().size(); ++i) {
      const MapNode& a = r.map().nodes()[i];
      const MapNode& b = r2.map().nodes()[i];
      if (a.id != b.id || a.row != b.row || a.type != b.type ||
          a.next != b.next) same_map = false;
    }
    check(same_map, "同 seed 随机地图一致");

    // 随机地图存档读档（map_id=random 用 seed 重建）。
    r.EnterNode(r.ReachableNodes().front(), &err);
    check(r.Save("run_save_test.json"), "随机地图存档");
    RunManager r3(db);
    check(r3.Load("run_save_test.json"), "随机地图读档");
    check(r3.run().map_id == "random" && r3.map().rows() == 7,
          "读档重建随机地图");
  }

  // 8. 遗物装备 / 卸下
  {
    RunManager r(db);
    r.StartNewRun("ironwall", 5, &err);
    check(r.IsRelicEquipped("iron_heart"), "初始遗物默认装备");

    check(r.UnequipRelic("iron_heart"), "卸下成功");
    check(!r.IsRelicEquipped("iron_heart"), "卸下后未装备");
    BattleConfig cfg = r.MakeBattleConfig();
    check(cfg.players[0].relics.empty(), "战斗配置不带已卸下遗物");

    check(r.EquipRelic("iron_heart"), "重新装备成功");
    cfg = r.MakeBattleConfig();
    check(!cfg.players[0].relics.empty() &&
              cfg.players[0].relics[0] == "iron_heart",
          "战斗配置带已装备遗物");

    check(!r.EquipRelic("ember"), "不能装备未拥有的遗物");
    check(!r.UnequipRelic("ember"), "不能卸下未装备的遗物");

    r.UnequipRelic("iron_heart");
    check(r.Save("run_save_test.json"), "装备状态存档");
    RunManager r2(db);
    check(r2.Load("run_save_test.json"), "装备状态读档");
    check(!r2.IsRelicEquipped("iron_heart"), "读档后装备状态保留");
  }

  std::printf("\n结果: %d 项失败\n", failed);
  return failed == 0 ? 0 : 1;
}
