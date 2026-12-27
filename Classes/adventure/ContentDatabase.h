// =============================================================================
// 文件：Classes/adventure/ContentDatabase.h
// 模块：adventure（内容注册表）
// 所有者：C
// 消费者：C 的 RunManager、D 的 RoomManager
//
// 职责：加载 enemies.json + encounters.json，按 id 查定义。
// 为什么叫"注册表"：它只做"数据加载 + 按 id 查"，不做业务逻辑。
// Enemy.h 里明确写了"EnemyDef 由 C 的加载器创建，A 只读"，这里就是那个加载器。
//
// 生命周期：EnemyDef 用 std::map 存，map 节点不因插入而移动，
// 所以返回的指针稳定，能安全地放进 EnemySetup.def 供整场战斗使用。
// =============================================================================
#pragma once

#include <map>
#include <string>
#include <vector>

#include "battle/Enemy.h"   // EnemyDef / IntentRule / IntentCondition
#include "common/Types.h"   // EncounterId

namespace ccg {

// 一次遭遇（encounters.json 的一项）：这一场战斗里出现哪些敌人。
struct EncounterDef {
  std::string id;                       // "encounter_slime"
  std::string name;                     // "酸液史莱姆"
  std::vector<std::string> enemies;     // 敌人 def_id 列表，如 ["slime"]
  bool boss = false;                    // 是否首领战
  std::string tier = "battle";          // "battle" / "elite" / "boss"，随机抽遭遇用
};

class ContentDatabase {
 public:
  // 加载敌人定义 + 遭遇定义。任一步失败都返回 false 并写 error。
  bool Load(const std::string& enemies_path,
            const std::string& encounters_path, std::string* error);

  // 按 id 查敌人定义。查不到返回 nullptr。
  const EnemyDef* Enemy(const std::string& id) const;

  // 按 id 查遭遇。查不到返回 nullptr。
  const EncounterDef* Encounter(const EncounterId& id) const;

  // 返回指定难度（tier）下所有遭遇的 id，用于"节点没写死遭遇时随机抽"。
  std::vector<std::string> EncounterIds(const std::string& tier) const;

 private:
  std::map<std::string, EnemyDef> enemies_;
  std::map<std::string, EncounterDef> encounters_;
};

}  // namespace ccg
