// =============================================================================
// 文件：Classes/battle/Player.h
// 模块：battle（玩家状态）
// 所有者：A
// 消费者：A 的 BattleManager / TurnManager，B 的卡牌校验
//
// Player 只负责"这个人的血量、护盾、能量、状态"。
// 牌堆不在这里：它持有 DeckManager*，真正的抽/弃/洗由 B 实现。
// 这样 A 和 B 的边界很清楚——A 管数值，B 管牌。
// =============================================================================
#pragma once

#include <map>
#include <string>
#include <vector>

#include "battle/DamageCalc.h"
#include "battle/GameState.h"
#include "common/Types.h"

namespace ccg {

class DeckManager;    // B 的类，这里只用指针
struct CharacterDef;  // 角色定义，定义在 cards/Character.h

class Player {
 public:
  // 构造时按角色定义初始化血量/能量/是否保留护盾。
  // deck 由 BattleManager 创建后传进来，Player 不拥有它。
  Player(int id, const CharacterDef& def, DeckManager* deck);

  int id() const { return id_; }
  // 角色 id，UI 用来找立绘和机制说明。
  const std::string& character() const { return character_; }

  // ---- 生命 ----
  int hp() const { return hp_; }
  int max_hp() const { return max_hp_; }
  bool alive() const { return hp_ > 0; }
  // 开局/跨战斗继承血量；0 表示死亡，超过上限会被截断。
  void SetHp(int hp);

  // ---- 护盾 ----
  int block() const { return block_; }
  void GainBlock(int amount);  // 加盾，无上限
  // 回合开始清盾。铁壁（retain_block_）为 true 时什么都不做。
  // 返回值：是否真的清了（用于决定要不要发 kBlockCleared）。
  bool ClearBlock();

  // ---- 能量 ----
  int energy() const { return energy_; }
  int max_energy() const { return max_energy_; }
  void ResetEnergy();  // 回合开始回满
  // 扣能量。不足时返回 false 且**不扣**（这是 R3 的要求）。
  bool SpendEnergy(int amount);
  void GainEnergy(int amount);

  // ---- 伤害与治疗 ----
  // 受到伤害。bypass_block=true 时无视护盾（中毒走这条）。
  // 内部调用 DamageCalc::ResolveDamage，不允许自己写公式。
  DamageResult TakeDamage(int amount, bool bypass_block);
  // 回血，不超过 max_hp。
  void Heal(int amount);

  // ---- 状态 ----
  void AddStatus(const StatusId& id, int stacks);
  int Status(const StatusId& id) const;
  void SetStatus(const StatusId& id, int stacks);  // 直接设值（调试/初始化）
  // 回合结束衰减（中毒是先跳伤害再调它，见 TurnManager）。
  void DecayStatusesAtTurnEnd();

  // ---- 关联对象 ----
  DeckManager* deck() { return deck_; }
  const DeckManager* deck() const { return deck_; }

  // 遗物列表。效果由 C 的 RelicManager 结算，Player 只存 id 和计数。
  std::vector<RelicSnapshot>* relics() { return &relics_; }
  const std::vector<RelicSnapshot>& relics() const { return relics_; }

  bool retain_block() const { return retain_block_; }

  // 只读状态表。BattleManager 生成快照时需要遍历，不能通过它改值。
  const std::map<StatusId, int>& statuses() const { return statuses_; }

 private:
  int id_ = kNoPlayer;
  std::string character_;
  int hp_ = 1;
  int max_hp_ = 1;
  int block_ = 0;
  int energy_ = 0;
  int max_energy_ = kBaseEnergy;
  bool retain_block_ = false;  // 铁壁 = true
  std::map<StatusId, int> statuses_;
  DeckManager* deck_ = nullptr;  // 不拥有
  std::vector<RelicSnapshot> relics_;
};

}  // namespace ccg
