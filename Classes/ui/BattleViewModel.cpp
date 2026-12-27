// =============================================================================
// 文件：Classes/ui/BattleViewModel.cpp
// 所有者：A
// =============================================================================
#include "ui/BattleViewModel.h"

#include <string>
#include <utility>

namespace ccg {

BattleViewData BuildBattleView(const GameState& state) {
  BattleViewData view;
  view.round = state.round;
  view.phase = state.phase;
  view.active_player = state.active_player;
  view.result = state.result;

  view.players.reserve(state.players.size());
  for (const auto& player : state.players) {
    PlayerViewData data;
    data.player_id = player.player_id;
    data.character = player.character;
    data.hp = player.hp;
    data.max_hp = player.max_hp;
    data.block = player.block;
    data.energy = player.energy;
    data.max_energy = player.max_energy;
    data.draw_count = player.draw_count;
    data.discard_count = player.discard_count;
    data.exhaust_count = player.exhaust_count;
    data.alive = player.alive;
    data.is_active = (state.active_player == player.player_id);
    data.relics = player.relics;
    data.hand = player.hand;
    data.draw_pile = player.draw_pile;
    data.discard_pile = player.discard_pile;
    view.players.push_back(std::move(data));
  }

  view.enemies.reserve(state.enemies.size());
  for (const auto& enemy : state.enemies) {
    EnemyViewData data;
    data.enemy_id = enemy.enemy_id;
    data.def_id = enemy.def_id;
    data.name = enemy.name;
    data.hp = enemy.hp;
    data.max_hp = enemy.max_hp;
    data.block = enemy.block;
    data.intent = enemy.intent;
    view.enemies.push_back(std::move(data));
  }

  return view;
}

std::string FormatIntent(const IntentSnapshot& intent) {
  std::string text = intent.label;

  if (text.empty()) {
    if (intent.kind == "attack") {
      text = "攻击";
    } else if (intent.kind == "attack_defend") {
      text = "攻击并防御";
    } else if (intent.kind == "defend") {
      text = "防御";
    } else if (intent.kind == "buff") {
      text = "强化";
    } else if (intent.kind == "debuff") {
      text = "削弱";
    } else {
      text = "未知";
    }
  }

  if (intent.damage > 0) {
    text += " " + std::to_string(intent.damage);
    if (intent.hits > 1) {
      text += "x" + std::to_string(intent.hits);
    }
  }
  if (intent.block > 0) {
    text += " 护盾 " + std::to_string(intent.block);
  }
  if (!intent.status.empty() && intent.stacks > 0) {
    text += " " + intent.status + " " + std::to_string(intent.stacks);
  }
  return text;
}

std::string FormatPhase(Phase phase) {
  switch (phase) {
    case Phase::kBattleStart:
      return "战斗开始";
    case Phase::kPlayerTurn:
      return "玩家回合";
    case Phase::kEnemyTurn:
      return "敌人回合";
    case Phase::kBattleEnd:
      return "战斗结束";
  }
  return "";
}

std::string FormatResult(BattleResult result) {
  switch (result) {
    case BattleResult::kNone:
      return "";
    case BattleResult::kVictory:
      return "胜利";
    case BattleResult::kDefeat:
      return "失败";
  }
  return "";
}

}  // namespace ccg
