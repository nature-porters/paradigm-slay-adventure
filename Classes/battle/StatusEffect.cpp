// =============================================================================
// 文件：Classes/battle/StatusEffect.cpp
// 模块：battle（状态系统）
// 所有者：A
//
// 状态的叠加、上限、衰减规则都在这里。
//
// 设计来源：
//   《杀戮尖塔》的"中毒/力量/虚弱"分类思路（玩法参考，未复制代码）。
//   状态规则做成数据表（StatusDef）而不是散落的 if，见 docs/18-参考与致谢.md。
// =============================================================================
#include "battle/StatusEffect.h"

#include <map>
#include <string>

namespace ccg {
namespace {

// 内置状态表。第一版先写死在代码里；第二周接 JSON 后改为从 statuses.json 读。
// 用函数内 static，保证只初始化一次，且不需要在头文件暴露全局变量。
std::map<StatusId, StatusDef>& StatusTable() {
  static std::map<StatusId, StatusDef> table = [] {
    std::map<StatusId, StatusDef> t;

    StatusDef poison;
    poison.id = "poison";
    poison.name = "中毒";
    poison.debuff = true;
    poison.bypass_block = true;       // 中毒穿盾
    poison.decays_at_turn_end = true; // 跳伤后 -1
    poison.max_stacks = -1;
    t[poison.id] = poison;

    StatusDef strength;
    strength.id = "strength";
    strength.name = "力量";
    strength.debuff = false;
    strength.bypass_block = false;
    strength.decays_at_turn_end = false;  // 力量永久
    strength.max_stacks = -1;
    t[strength.id] = strength;

    StatusDef weak;
    weak.id = "weak";
    weak.name = "虚弱";
    weak.debuff = true;
    weak.bypass_block = false;
    weak.decays_at_turn_end = true;  // 每回合 -1
    weak.max_stacks = -1;
    t[weak.id] = weak;

    StatusDef barricade;
    barricade.id = "barricade";
    barricade.name = "壁垒";
    barricade.debuff = false;
    barricade.bypass_block = false;
    barricade.decays_at_turn_end = false;
    barricade.max_stacks = 1;
    t[barricade.id] = barricade;

    return t;
  }();
  return table;
}

}  // namespace

// TODO(A, 第二周): 接 JSON 库后按 statuses.json 填表。
// 现在返回 true 并注册内置状态，保证战斗逻辑可以先跑起来。
bool StatusEffect::LoadFromJson(const std::string& path, std::string* error) {
  (void)path;  // 第一版不使用路径
  (void)error;
  StatusTable();  // 触发一次初始化
  return true;
}

const StatusDef* StatusEffect::Find(const StatusId& id) {
  const auto& table = StatusTable();
  const auto it = table.find(id);
  return it == table.end() ? nullptr : &it->second;
}

void StatusEffect::Apply(std::map<StatusId, int>* statuses, const StatusId& id,
                         int stacks) {
  if (statuses == nullptr || stacks <= 0) {
    return;
  }

  int next = stacks;
  const auto it = statuses->find(id);
  if (it != statuses->end()) {
    next += it->second;
  }

  // 有上限的状态（例如壁垒最多 1 层）在这里夹住。
  const StatusDef* def = Find(id);
  if (def != nullptr && def->max_stacks >= 0 && next > def->max_stacks) {
    next = def->max_stacks;
  }

  (*statuses)[id] = next;
}

void StatusEffect::Decay(std::map<StatusId, int>* statuses) {
  if (statuses == nullptr) {
    return;
  }

  for (auto it = statuses->begin(); it != statuses->end();) {
    const StatusDef* def = Find(it->first);
    if (def == nullptr || !def->decays_at_turn_end) {
      ++it;
      continue;
    }

    --it->second;
    if (it->second <= 0) {
      it = statuses->erase(it);
    } else {
      ++it;
    }
  }
}

int StatusEffect::PoisonStacks(const std::map<StatusId, int>& statuses) {
  const auto it = statuses.find("poison");
  return it == statuses.end() ? 0 : it->second;
}

}  // namespace ccg
