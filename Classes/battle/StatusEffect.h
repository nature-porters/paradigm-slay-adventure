// =============================================================================
// 文件：Classes/battle/StatusEffect.h
// 模块：battle（状态系统）
// 所有者：A
// 消费者：A 的 BattleManager / Player / Enemy，B 的卡牌效果
//
// 状态 = 挂在角色身上的持续效果，例如中毒、力量、虚弱。
//
// 为什么需要一张"定义表"（StatusDef）：
//   状态的规则差异很大：中毒穿盾、力量不衰减、虚弱每回合减 1。
//   如果把这些 if 写死在结算代码里，加一种状态就要改主循环。
//   做成数据后，规则从 JSON 读，代码只处理通用的叠加/衰减。
// =============================================================================
#pragma once

#include <map>
#include <string>

#include "common/Types.h"

namespace ccg {

// 一种状态的定义（静态配置，从 statuses.json 读）。
struct StatusDef {
  std::string id;    // "poison"
  std::string name;  // "中毒"

  bool debuff = true;  // 是否是负面状态（UI 用红色显示）

  // 结算时是否无视护盾。中毒为 true：
  // 掉血直接扣 hp，不经过 block。
  bool bypass_block = false;

  // 是否在角色回合结束时层数 -1。
  // 中毒、虚弱为 true；力量为 false（永久）。
  bool decays_at_turn_end = false;

  // 层数上限，-1 表示无上限。
  int max_stacks = -1;
};

// 状态相关的工具函数集合。
//
// 为什么用静态类而不是一堆自由函数：
//   这些函数都需要访问"定义表"，做成类的静态成员可以把表藏在 .cpp 里，
//   头文件不用暴露全局变量。
class StatusEffect {
 public:
  // 从 JSON 加载所有状态定义。启动时调用一次。
  // 返回 false 时 error 里写清"哪个文件、哪个字段"。
  static bool LoadFromJson(const std::string& path, std::string* error);

  // 按 id 查定义。查不到返回 nullptr（不要返回默认对象，
  // 否则打错字的状态会静默变成"无效果"）。
  static const StatusDef* Find(const StatusId& id);

  // 施加状态：层数相加，并夹到 max_stacks。
  //   statuses : 角色身上的状态表（Player/Enemy 内部就是它）
  //   stacks   : 本次施加的层数（必须 > 0）
  static void Apply(std::map<StatusId, int>* statuses, const StatusId& id,
                    int stacks);

  // 回合结束衰减：对每个 decays_at_turn_end 的状态 -1，到 0 就删除。
  // 注意：中毒是"先跳伤害，再调这个函数"，顺序不能反。
  static void Decay(std::map<StatusId, int>* statuses);

  // 读中毒层数，没有则返回 0。给"引爆"类卡牌用。
  static int PoisonStacks(const std::map<StatusId, int>& statuses);
};

}  // namespace ccg
