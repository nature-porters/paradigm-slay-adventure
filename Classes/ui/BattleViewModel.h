// =============================================================================
// 文件：Classes/ui/BattleViewModel.h
// 所有者：A
//
// 作用：把 GameState（战斗快照）转成界面直接能用的显示数据。
// 这个文件【不包含 cocos】，可以单独编译、单独测试。
//
// 为什么单独拆出来：
//   1. BattleScene 只负责画，不负责算"显示成什么文字"；
//   2. 联机时客机拿到的也是 GameState，单机和联机共用同一套转换；
//   3. 纯逻辑可以用 tests/battle_view_model_test.cpp 验证，不需要开 Cocos。
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "battle/GameState.h"

namespace ccg {

// 一名玩家在界面上的显示数据。
struct PlayerViewData {
  int player_id = kNoPlayer;
  std::string character;
  int hp = 0;
  int max_hp = 0;
  int block = 0;
  int energy = 0;
  int max_energy = 0;
  int draw_count = 0;
  int discard_count = 0;
  int exhaust_count = 0;
  bool alive = true;
  bool is_active = false;  // 现在是不是他的回合
  std::vector<RelicSnapshot> relics;
  std::vector<CardSnapshot> hand;
  std::vector<CardSnapshot> draw_pile;
  std::vector<CardSnapshot> discard_pile;
};

// 一个敌人在界面上的显示数据。
struct EnemyViewData {
  int enemy_id = kNoEnemy;
  std::string def_id;
  std::string name;
  int hp = 0;
  int max_hp = 0;
  int block = 0;
  IntentSnapshot intent;
};

// 整个战斗界面一帧需要的数据。
struct BattleViewData {
  int round = 0;
  Phase phase = Phase::kBattleStart;
  int active_player = kNoPlayer;
  BattleResult result = BattleResult::kNone;
  std::vector<PlayerViewData> players;
  std::vector<EnemyViewData> enemies;
};

// 从快照生成显示数据。纯函数，不修改 state。
BattleViewData BuildBattleView(const GameState& state);

// 意图转中文，例如 "攻击 7" / "攻击 7x2" / "防御 5" / "中毒 3"。
std::string FormatIntent(const IntentSnapshot& intent);

// 阶段转中文。
std::string FormatPhase(Phase phase);

// 结果转中文；未结束返回空串。
std::string FormatResult(BattleResult result);

}  // namespace ccg
