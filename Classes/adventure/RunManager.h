// =============================================================================
// 文件：Classes/adventure/RunManager.h
// 模块：adventure（单机一局的流程）
// 所有者：C
// 消费者：D 的 CharacterSelectScene / MapScene / RewardScene / ResultScene
//
// 这是计划文档里缺的一块：没有它，单机只是"一场接一场战斗"，
// 没有进度、没有分支、没有结算。
//
// 一局冒险（Run）的生命周期：
//   StartNewRun -> 循环（选节点 -> 战斗/休息/宝箱 -> 奖励）-> Boss -> 结算
//
// RunState 是这一局的全部可存档状态，必须能整体序列化。
// =============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "adventure/ContentDatabase.h"
#include "adventure/EventManager.h"
#include "adventure/MapManager.h"
#include "adventure/RewardManager.h"
#include "adventure/ShopManager.h"
#include "battle/BattleManager.h"
#include "common/Types.h"

namespace ccg {

class CharacterDatabase;  // 角色定义，定义在 cards/Character.h

// 一局冒险的完整状态。存档 = 这个结构体的 JSON。
struct RunState {
  uint64_t seed = 0;
  CharacterId character;
  int hp = 1;
  int max_hp = 1;
  int max_energy = kBaseEnergy;
  int gold = 0;  // 金币：商店购买卡牌/遗物用

  std::vector<CardDefId> deck;     // 战后选牌会追加到这里
  std::vector<RelicDefId> relics;  // 已获得的遗物（背包，含已装备与未装备）
  std::vector<RelicDefId> equipped_relics;  // 已装备的遗物（战斗生效，relics 的子集）

  std::string map_id;
  int current_node = 0;
  std::vector<int> visited;  // 走过的节点，地图界面用来置灰
  int floor = 0;             // 已推进的层数

  bool finished = false;
  bool victory = false;
};

class RunManager {
 public:
  // 角色数据库由外部持有，生命周期长于本对象。
  explicit RunManager(const CharacterDatabase& characters);

  // 开新局：按角色初始牌组/遗物/血量初始化，落在地图起点。
  // random_map = true 时用 seed 生成随机地图（而非读 chapter1.json）。
  bool StartNewRun(const CharacterId& character, uint64_t seed,
                   std::string* error, bool random_map = false);

  // 当前节点能去的下一批节点。空表示已到终点。
  std::vector<int> ReachableNodes() const;

  // 进入一个节点：校验是否可达，推进 floor，标记 visited。
  // 失败时 error 说明原因（不可达/已结束/不存在）。
  bool EnterNode(int node_id, std::string* error);

  // 撤销最近一次 EnterNode，回到上一个节点。
  // 用于「未完成节点就退回」的情况：战斗中途返回、休息删牌时取消等。
  // 已经结束（finished）或从未进过节点时不做任何事。
  void AbortNode();

  NodeType current_node_type() const;

  // 把当前节点拼成一场单机战斗（玩家 0 + 该节点的敌人）。
  BattleConfig MakeBattleConfig() const;

  // 战斗结束后回写：
  //   胜利 -> 更新 hp，标记节点已清；
  //   失败 -> finished = true, victory = false。
  void ApplyBattleResult(BattleResult result, int remaining_hp);

  // 战后奖励
  void ApplyCardReward(const CardDefId& card);   // 加入牌组
  void ApplyRelicReward(const RelicDefId& relic);  // 加入遗物

  // 遗物装备 / 卸下（背包界面用）。
  // 只能装备「已拥有」的遗物；卸下后该遗物不再在战斗里触发。
  bool EquipRelic(const RelicDefId& relic);
  bool UnequipRelic(const RelicDefId& relic);
  bool IsRelicEquipped(const RelicDefId& relic) const;

  // 抽战后奖励候选（供 RewardScene 展示三选一）：
  //   count 张候选牌 / 件候选遗物。只抽取、不改状态；玩家选定后再调
  //   ApplyCardReward / ApplyRelicReward 写回。随机源 = seed + floor（同种子同层一致）。
  std::vector<CardDefId> RollCardChoices(int count);
  std::vector<RelicDefId> RollRelicChoices(int count);

  // 休息节点：回血或删牌二选一
  void RestHeal(int amount);
  bool RestRemoveCard(const CardDefId& card);

  // 商店（休息节点进入）：刷新商品 + 购买。随机源 = seed + floor。
  ShopStock RollShopStock();
  bool BuyShopCard(const CardDefId& card);
  bool BuyShopRelic(const RelicDefId& relic);

  // 非战斗节点（委托给 EventManager）：休息 / 宝箱 / 文本事件。
  //   ResolveRest: choice 0=回血(30%最大生命)，1=选择删牌（返回后再调 RestRemoveCard）；
  //   ResolveTreasure: 随机获得一件未拥有的遗物。
  EventOutcome ResolveRest(int choice);
  EventOutcome ResolveTreasure();

  // ---- 数据驱动事件（当前节点是 kEvent 时用）----
  //   当前节点的 EventDef（按节点 event 字段查 events.json）。非事件节点返回 nullptr。
  const EventDef* CurrentEvent() const;
  //   当前事件里满足显示条件的选项下标（升序）。
  std::vector<int> CurrentEventOptions() const;
  //   结算当前事件的第 option_index 个选项，写回 RunState，返回结果（含文本/遗物/卡牌）。
  EventResult ApplyCurrentEvent(int option_index);

  // 旧接口（兼容联机 CoopRunManager）：event_id 当作 events.json 数组下标，
  // choice 当作选项下标。返回结算文本，越界返回空串。
  std::string ResolveEvent(int event_id, int choice);

  bool finished() const { return run_.finished; }
  bool victory() const { return run_.victory; }
  const RunState& run() const { return run_; }
  const MapManager& map() const { return map_; }

  // 存档：把 RunState 写成 JSON；读档反过来。
  bool Save(const std::string& path) const;
  bool Load(const std::string& path);

 private:
  const CharacterDatabase& characters_;  // 不拥有
  RunState run_;
  MapManager map_;
  RewardManager rewards_;
  EventManager events_;
  ShopManager shop_;

  // 内容注册表：enemies.json + encounters.json，MakeBattleConfig 用来拼敌人。
  ContentDatabase content_;
};

}  // namespace ccg
