// =============================================================================
// 文件：Classes/adventure/RelicManager.h
// 模块：adventure（遗物）
// 所有者：C
// 消费者：A 的 BattleManager（通过 IRelicService 接口调用）
//
// 遗物的两个部分：
//   1. 定义（RelicDef）：从 relics.json 读，描述"什么时候、做什么"；
//   2. 运行时（RelicInstance）：某个玩家拥有哪件遗物、计数器到几了。
//
// 为什么 A 只认 IRelicService 接口：
//   战斗模块不应该知道"荆棘之环"是什么。A 只负责在固定时点喊一声
//   "现在该触发 kCardPlayed 了"，C 决定哪些遗物生效。
//
// 同一时机的结算顺序（写死）：
//   按 priority 降序；priority 相同按装备顺序（数组下标）升序。
//   这个规则必须和 docs/09-规则裁决.md 一致。
// =============================================================================
#pragma once

#include <map>
#include <string>
#include <vector>

#include "cards/CardFactory.h"  // 复用 EffectDef，遗物和卡牌共享效果原语
#include "common/Interfaces.h"
#include "common/Types.h"

namespace ccg {

// 一件遗物的定义。
struct RelicDef {
  std::string id;    // "thorn_ring"
  std::string name;  // "荆棘之环"
  std::string text;  // 展示描述

  Rarity rarity = Rarity::kCommon;  // 稀有度：商店定价/奖励加权用

  RelicTrigger trigger = RelicTrigger::kBattleStart;

  // 0 表示每次都触发；N 表示每累计 N 次触发一次（例如每 3 张牌）。
  int every_n = 0;

  // 同一时机多个遗物的排序权重，大的先结算。
  int priority = 0;

  std::string target;  // "self" / "single_enemy" / "all_enemies"
  std::vector<EffectDef> effects;
};

// 某玩家拥有的一件遗物（运行时）。
struct RelicInstance {
  RelicDefId def_id;
  int counter = 0;  // every_n 的计数器
};

class RelicManager : public IRelicService {
 public:
  // 从 relics.json 加载全部定义。
  bool LoadFromJson(const std::string& path, std::string* error);

  // 给某玩家装上这批遗物（开局时调用）。
  void Attach(int player_id, const std::vector<RelicDefId>& relics);

  // IRelicService 的实现：A 在固定时点调用。
  // 内部会：
  //   1. 找出该玩家所有 trigger 匹配的遗物；
  //   2. 按 priority 降序、槽位升序排序；
  //   3. 处理 every_n 计数；
  //   4. 逐条执行 effects（通过 BattleContext）。
  void OnTrigger(RelicTrigger trigger, BattleContext& ctx,
                 int player_id) override;

  bool Has(int player_id, const RelicDefId& id) const;
  int Counter(int player_id, const RelicDefId& id) const;

  // 按 id 查定义，UI 显示用。
  const RelicDef* Get(const RelicDefId& id) const;

  // 全部遗物 id，奖励抽取用。
  std::vector<RelicDefId> AllIds() const;

 private:
  std::vector<RelicDef> defs_;  // 全部定义（只读）
  // player_id -> 该玩家的遗物列表（顺序 = 装备顺序，用于同 priority 排序）
  std::map<int, std::vector<RelicInstance>> players_;
};

}  // namespace ccg
