// =============================================================================
// ContentDatabase 冒烟测试（C 部分）：验证 enemies.json / encounters.json 的解析。
//
// 编译（在仓库根目录执行）：
//   g++ -std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8
//       -I Classes -I third_party/nlohmann_json
//       tests\content_smoke.cpp Classes\adventure\ContentDatabase.cpp -o content_smoke.exe
// =============================================================================
#include <cstdio>
#include <string>

#include "adventure/ContentDatabase.h"

int main() {
  using namespace ccg;
  int failed = 0;
  auto check = [&](bool c, const char* name) {
    if (c) std::printf("[OK] %s\n", name);
    else { std::printf("[X ] %s\n", name); ++failed; }
  };

  ContentDatabase db;
  std::string err;
  check(db.Load("Resources/data/enemies.json", "Resources/data/encounters.json",
                &err),
        "加载敌人 + 遭遇");

  // 敌人：slime
  {
    const EnemyDef* slime = db.Enemy("slime");
    check(slime != nullptr, "查到 slime");
    if (slime != nullptr) {
      check(slime->max_hp == 28, "slime 血量 28");
      check(slime->rules.size() == 2, "slime 有 2 条意图规则");
      if (slime->rules.size() == 2) {
        const IntentRule& r0 = slime->rules[0];
        check(r0.condition.kind == IntentCondition::Kind::kHpBelowPct &&
                  r0.condition.value == 50,
              "规则 0：血量 <50% 触发");
        check(r0.intent.kind == "attack_defend" && r0.intent.damage == 5 &&
                  r0.intent.hits == 1 && r0.intent.block == 5,
              "规则 0：攻击5×1 + 护盾5");
        const IntentRule& r1 = slime->rules[1];
        check(r1.condition.kind == IntentCondition::Kind::kAlways,
              "规则 1：always 兜底");
        check(r1.intent.kind == "attack" && r1.intent.damage == 7,
              "规则 1：攻击 7");
      }
    }
  }

  // 敌人：cultist（debuff 状态类意图）
  {
    const EnemyDef* cultist = db.Enemy("cultist");
    check(cultist != nullptr, "查到 cultist");
    if (cultist != nullptr && cultist->rules.size() == 2) {
      const Intent& debuff = cultist->rules[1].intent;
      check(debuff.kind == "debuff" && debuff.status == "poison" &&
                debuff.stacks == 2,
            "cultist 规则 1：施加 2 层中毒");
    }
  }

  // 敌人：round_at_least 条件
  {
    const EnemyDef* jaw_worm = db.Enemy("jaw_worm");
    check(jaw_worm != nullptr, "查到 jaw_worm");
    if (jaw_worm != nullptr && !jaw_worm->rules.empty()) {
      check(jaw_worm->rules[0].condition.kind ==
                IntentCondition::Kind::kRoundAtLeast &&
                jaw_worm->rules[0].condition.value == 3,
            "jaw_worm 规则 0：第 3 轮起触发");
    }
  }

  // 查询不存在的敌人
  check(db.Enemy("nonexistent") == nullptr, "查不到的敌人返回 nullptr");

  // 遭遇
  {
    const EncounterDef* e1 = db.Encounter("encounter_slime");
    check(e1 != nullptr && e1->enemies.size() == 1 && e1->enemies[0] == "slime" &&
              !e1->boss,
          "encounter_slime -> 1 个 slime，非 boss");
    const EncounterDef* e2 = db.Encounter("encounter_slimes");
    check(e2 != nullptr && e2->enemies.size() == 2, "encounter_slimes -> 2 个敌人");
    const EncounterDef* e3 = db.Encounter("encounter_slime_boss");
    check(e3 != nullptr && e3->boss && e3->enemies[0] == "slime_boss",
          "encounter_slime_boss 是 boss 战");
    check(db.Encounter("nonexistent") == nullptr, "查不到的遭遇返回 nullptr");
  }

  std::printf("\n结果: %d 项失败\n", failed);
  return failed == 0 ? 0 : 1;
}
