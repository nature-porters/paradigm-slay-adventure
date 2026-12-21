// =============================================================================
// 文件：tests/save_load_test.cpp
// 用途：验证存档/读档能恢复进度，并恢复奖励池。
// =============================================================================
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>

#include "adventure/RunManager.h"
#include "cards/Character.h"

int main() {
  std::string error;

  ccg::CharacterDatabase characters;
  if (!characters.LoadFromJson("Resources/data/characters.json", &error)) {
    std::printf("[X ] 加载 characters.json 失败: %s\n", error.c_str());
    return 1;
  }

  ccg::RunManager run(characters);
  if (!run.StartNewRun("poisonblade", 123, &error)) {
    std::printf("[X ] StartNewRun 失败: %s\n", error.c_str());
    return 1;
  }

  const auto reachable = run.ReachableNodes();
  if (!reachable.empty()) {
    if (!run.EnterNode(reachable[0], &error)) {
      std::printf("[X ] EnterNode 失败: %s\n", error.c_str());
      return 1;
    }
  }

  run.ApplyBattleResult(ccg::BattleResult::kVictory, 42);
  run.ApplyCardReward("strike");
  run.ApplyRelicReward("ember");

  const std::string path = "run_save_test2.json";
  if (!run.Save(path)) {
    std::printf("[X ] 存档失败\n");
    return 1;
  }

  ccg::RunManager loaded(characters);
  if (!loaded.Load(path)) {
    std::printf("[X ] 读档失败\n");
    return 1;
  }

  if (loaded.run().seed != 123 || loaded.run().character != "poisonblade") {
    std::printf("[X ] seed/角色不一致\n");
    return 1;
  }
  if (loaded.run().hp != 42) {
    std::printf("[X ] HP 不一致: %d\n", loaded.run().hp);
    return 1;
  }
  if (loaded.run().current_node != run.run().current_node ||
      loaded.run().floor != run.run().floor) {
    std::printf("[X ] 地图进度不一致\n");
    return 1;
  }
  if (loaded.run().deck.size() != run.run().deck.size()) {
    std::printf("[X ] 牌组数量不一致\n");
    return 1;
  }
  if (loaded.run().relics.size() != run.run().relics.size()) {
    std::printf("[X ] 遗物数量不一致\n");
    return 1;
  }

  // 读档后奖励池必须恢复，否则继续游戏时奖励三选一/宝箱会为空。
  if (loaded.RollCardChoices(3).empty()) {
    std::printf("[X ] 读档后奖励卡池为空\n");
    return 1;
  }
  if (loaded.RollRelicChoices(3).empty()) {
    std::printf("[X ] 读档后遗物池为空\n");
    return 1;
  }

  // 读档后还能继续走地图。
  const auto next = loaded.ReachableNodes();
  if (!next.empty()) {
    if (!loaded.EnterNode(next[0], &error)) {
      std::printf("[X ] 读档后 EnterNode 失败: %s\n", error.c_str());
      return 1;
    }
  }

  // 损坏档和不存在档必须返回 false。
  {
    std::ofstream bad("run_save_bad.json");
    bad << "{ not json";
  }
  ccg::RunManager broken(characters);
  if (broken.Load("run_save_bad.json")) {
    std::printf("[X ] 损坏档不应读成功\n");
    return 1;
  }
  if (broken.Load("run_save_missing.json")) {
    std::printf("[X ] 不存在的档不应读成功\n");
    return 1;
  }

  std::remove(path.c_str());
  std::remove("run_save_bad.json");

  std::printf("[OK] 存档/读档与奖励池恢复\n");
  return 0;
}
