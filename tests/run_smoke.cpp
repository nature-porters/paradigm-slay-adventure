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
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "adventure/RunManager.h"
#include "cards/Character.h"

#include <json.hpp>

namespace ccg {

bool CharacterDatabase::LoadFromJson(const std::string& path,
                                     std::string* error) {
  std::ifstream in(path);
  if (!in.is_open()) {
    if (error) *error = "无法打开角色文件: " + path;
    return false;
  }
  nlohmann::json j;
  try {
    in >> j;
  } catch (const std::exception&) {
    if (error) *error = "角色 JSON 解析失败";
    return false;
  }
  characters_.clear();
  for (const auto& item : j) {
    CharacterDef def;
    def.id = item.value("id", "");
    def.name = item.value("name", "");
    def.mechanic_text = item.value("mechanic_text", "");
    def.max_hp = item.value("max_hp", 70);
    def.max_energy = item.value("max_energy", kBaseEnergy);
    def.retain_block = item.value("retain_block", false);
    def.starting_deck =
        item.value("starting_deck", std::vector<CardDefId>{});
    def.starting_relics =
        item.value("starting_relics", std::vector<RelicDefId>{});
    def.card_pool = item.value("card_pool", std::vector<CardDefId>{});
    characters_.push_back(def);
  }
  return true;
}

const CharacterDef* CharacterDatabase::Get(const CharacterId& id) const {
  for (const auto& c : characters_) {
    if (c.id == id) return &c;
  }
  return nullptr;
}

}  // namespace ccg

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
    check(cfg.players[0].deck.size() == 10, "战斗配置带 10 张牌");
    check(cfg.players[0].retain_block, "铁壁 retain_block=true");
    check(cfg.enemies.size() == 1 && cfg.enemies[0].def_id == "cultist",
          "encounter_cultist -> 1 个 cultist");
    check(!cfg.enemies.empty() && cfg.enemies[0].def != nullptr &&
              cfg.enemies[0].def->id == "cultist",
          "敌人带 EnemyDef 指针（内容注册表）");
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

  std::printf("\n结果: %d 项失败\n", failed);
  return failed == 0 ? 0 : 1;
}
