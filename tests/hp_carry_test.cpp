// =============================================================================
// 文件：tests/hp_carry_test.cpp
// 用途：验证战斗结束后 HP 能带到下一场战斗。
//
// 覆盖：
//   1. RunManager::MakeBattleConfig() 带 run_.hp；
//   2. BattleManager::StartBattle() 使用 PlayerSetup.hp，而不是回满。
// =============================================================================
#include <cassert>
#include <cstdio>
#include <string>

#include "adventure/RunManager.h"
#include "battle/BattleManager.h"
#include "cards/CardManager.h"
#include "cards/Character.h"

int main() {
  std::string error;

  ccg::CharacterDatabase characters;
  if (!characters.LoadFromJson("Resources/data/characters.json", &error)) {
    std::printf("[X ] 加载 characters.json 失败: %s\n", error.c_str());
    return 1;
  }

  ccg::RunManager run(characters);
  if (!run.StartNewRun("ironwall", 7, &error)) {
    std::printf("[X ] StartNewRun 失败: %s\n", error.c_str());
    return 1;
  }

  const ccg::BattleConfig first = run.MakeBattleConfig();
  if (first.players.empty()) {
    std::printf("[X ] 第一场战斗没有玩家\n");
    return 1;
  }
  assert(first.players[0].hp == run.run().hp);

  // 模拟打完一场，剩 37 血。
  run.ApplyBattleResult(ccg::BattleResult::kVictory, 37);

  const ccg::BattleConfig second = run.MakeBattleConfig();
  if (second.players.empty()) {
    std::printf("[X ] 第二场战斗没有玩家\n");
    return 1;
  }
  assert(second.players[0].hp == 37);

  ccg::CardManager cards;
  if (!cards.LoadFromJson("Resources/data/cards.json", &error)) {
    std::printf("[X ] 加载 cards.json 失败: %s\n", error.c_str());
    return 1;
  }

  ccg::BattleManager battle;
  battle.StartBattle(second, &cards, nullptr, nullptr);

  if (battle.state().players.empty()) {
    std::printf("[X ] 战斗开始后没有玩家快照\n");
    return 1;
  }
  if (battle.state().players[0].hp != 37) {
    std::printf("[X ] 下一场 HP 应为 37，实际为 %d\n",
                battle.state().players[0].hp);
    return 1;
  }

  std::printf("[OK] 战斗结束后 HP 带到下一场\n");
  return 0;
}
