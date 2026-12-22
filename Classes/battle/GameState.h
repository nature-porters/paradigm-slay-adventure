// =============================================================================
// 文件：Classes/battle/GameState.h
// 模块：battle（战斗状态快照）
// 所有者：A
// 消费者：D（序列化成 JSON 发给客机）、D 的 BattleScene（渲染）
//
// 这是什么：
//   战斗状态的"只读照片"。每次成功结算后，BattleManager 重新生成一份，
//   交给 UI 刷新、交给网络层下发。
//
// 为什么不用 BattleManager 内部的对象直接给 UI：
//   1. UI 只需要值，不需要 Player/Enemy 的方法；
//   2. 联机时必须能整体序列化，内部对象里有指针和容器，不能直接传；
//   3. 快照是值语义，客机收到后整体覆盖，天然不会出现"半更新"状态。
//
// 重要：这个文件里全部是 struct，没有方法（除了极少数构造用的默认值），
// 方便 D 用 nlohmann/json 直接映射字段。
// =============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

// 手牌里的一张牌。只带"展示和校验需要的最小信息"，
// 卡牌的名字/描述/效果由客户端用 def_id 去本地卡池查。
struct CardSnapshot {
  int instance_id = kNoCard;  // 战斗内唯一，出牌时用它
  std::string def_id;         // "strike" / "detonate"
  int cost = 0;               // 当前实际费用（已含本场的加减费）
};

// 一个状态的层数。例如 {"poison", 5}。
struct StatusSnapshot {
  std::string id;
  int stacks = 0;
};

// 一件遗物。counter 用于 every_n（每 N 次触发一次）的计数，
// 必须进快照，否则客机显示不出"还差几次"。
struct RelicSnapshot {
  std::string def_id;
  int counter = 0;
};

// 敌人下一步要做什么。玩家在操作前就能看到，
// 这是验收项 R6 的展示数据。
struct IntentSnapshot {
  std::string kind;        // "attack" / "attack_defend" / "defend" / "buff" / "debuff"
  int damage = 0;          // 单段伤害
  int hits = 1;            // 段数
  int block = 0;           // 会给自己加多少护盾
  std::string status;      // 会施加的状态
  int stacks = 0;          // 状态层数
  int target_player = kNoPlayer;  // 打谁；-1 表示由引擎选
  std::string label;       // 中文名，例如"酸液喷射"
};

// 一名玩家的完整状态。
struct PlayerSnapshot {
  int player_id = kNoPlayer;
  std::string character;  // 角色 id，UI 用它找立绘和机制说明
  int hp = 0;
  int max_hp = 0;
  int block = 0;
  int energy = 0;
  int max_energy = 0;

  std::vector<CardSnapshot> hand;  // 手牌内容

  // 牌堆数量，兼容旧界面和网络协议。
  int draw_count = 0;
  int discard_count = 0;
  int exhaust_count = 0;

  // 抽牌堆/弃牌堆内容，用于点击“手牌堆/弃牌堆”按钮时展示卡牌素材。
  std::vector<CardSnapshot> draw_pile;
  std::vector<CardSnapshot> discard_pile;

  std::vector<RelicSnapshot> relics;
  std::vector<StatusSnapshot> statuses;

  bool alive = true;
  bool ready = false;      // 大厅里的准备状态
  bool connected = true;   // 联机断线标记，断线者跳过回合
};

// 一个敌人的状态。
struct EnemySnapshot {
  int enemy_id = kNoEnemy;
  std::string def_id;
  std::string name;  // 中文名，UI 直接显示
  int hp = 0;
  int max_hp = 0;
  int block = 0;
  IntentSnapshot intent;
  std::vector<StatusSnapshot> statuses;
};

// 整场战斗的快照。seq 是版本号：
//   - 每次成功结算 +1；
//   - 客户端提交操作时带上自己看到的 seq，服务端比对，
//     防止"基于旧状态连点两张牌"导致重复结算。
struct GameState {
  uint32_t seq = 0;
  int round = 0;                       // 第几轮，从 1 开始
  Phase phase = Phase::kBattleStart;
  int active_player = kNoPlayer;       // 当前该谁行动（敌人回合时为 -1）
  std::vector<PlayerSnapshot> players; // 按 player_id 升序
  std::vector<EnemySnapshot> enemies;  // 按 enemy_id 升序
  BattleResult result = BattleResult::kNone;
};

}  // namespace ccg
