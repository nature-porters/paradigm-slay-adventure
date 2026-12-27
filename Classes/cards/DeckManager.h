// =============================================================================
// 文件：Classes/cards/DeckManager.h
// 模块：cards（牌堆）
// 所有者：B
// 消费者：A 的 Player / BattleManager
//
// 管理一名玩家的四个牌堆：
//   抽牌堆 draw    —— 下标 0 是下一张要抽的
//   手牌   hand    —— 玩家能打出的牌
//   弃牌堆 discard —— 打出的牌、回合结束弃掉的手牌
//   消耗堆 exhaust —— 带"消耗"属性的牌，本场不再回来
//
// 洗牌规则（验收项 R2）：
//   - 抽牌堆空、弃牌堆非空：把弃牌堆洗回抽牌堆；
//   - 两堆都空：本次抽牌立即停止，不报错；
//   - 手牌满 10 张：停止抽牌，多余的留在抽牌堆。
//
// 随机数：洗牌必须用外部传进来的 Rng，不能用 std::rand，
// 否则联机两端顺序不一致。
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

class CardManager;  // 查卡牌定义用
class Rng;          // 洗牌用

// 战斗中的一张具体牌。
// instance_id 在整场战斗内唯一；同一张定义可以有多个实例。
struct CardInstance {
  int instance_id = kNoCard;
  CardDefId def_id;
  int cost_delta = 0;  // 本场临时加减费，最终费用 = def.cost + cost_delta
};

class DeckManager {
 public:
  DeckManager() = default;

  // 初始化：按 def 列表创建实例并洗牌。
  //   deck  : 卡牌定义 id 列表（可以有重复，代表多张同名卡）
  //   cards : 卡池，用来校验 id 是否存在、查费用
  //   rng   : 洗牌用的随机源，必须由调用方持有并保证种子一致
  void Init(const std::vector<CardDefId>& deck, CardManager& cards, Rng& rng);

  // 抽 count 张。
  // 返回 false 表示"没抽满"（两堆皆空或手牌满），调用方据此发 kDrawFailed。
  bool Draw(int count);

  // 回合结束：把手牌全部移入弃牌堆。
  void DiscardHand();

  // 把指定实例从手牌移到弃牌堆。找不到返回 false。
  bool Discard(int instance_id);

  // 把指定实例从手牌移到消耗堆。找不到返回 false。
  bool Exhaust(int instance_id);

  // 从手牌移除（不进入任何堆）。用于"能力牌打出后消失"。
  bool RemoveFromHand(int instance_id);

  // 在手牌里查找。找到时把实例拷贝到 out（调用方只读）。
  bool FindInHand(int instance_id, CardInstance* out) const;

  const std::vector<CardInstance>& hand() const { return hand_; }
  // 抽牌堆/弃牌堆内容（只读），供战斗界面展示牌堆内容。
  const std::vector<CardInstance>& draw_pile() const { return draw_; }
  const std::vector<CardInstance>& discard_pile() const { return discard_; }
  int draw_count() const { return static_cast<int>(draw_.size()); }
  int discard_count() const { return static_cast<int>(discard_.size()); }
  int exhaust_count() const { return static_cast<int>(exhaust_.size()); }

  // 把弃牌堆洗进抽牌堆。抽牌堆为空时由 Draw 内部调用，
  // 也公开出来方便测试。
  void ShuffleDiscardIntoDraw();

 private:
  std::vector<CardInstance> draw_;
  std::vector<CardInstance> hand_;
  std::vector<CardInstance> discard_;
  std::vector<CardInstance> exhaust_;

  CardManager* cards_ = nullptr;  // 不拥有
  Rng* rng_ = nullptr;            // 不拥有
  int next_instance_id_ = 1;      // 从 1 开始，0 留给"无"
};

}  // namespace ccg
