// =============================================================================
// RewardManager 冒烟测试（C 部分）。
//
// 编译（在仓库根目录执行）：
//   g++ -std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8
//       -I Classes -I third_party/nlohmann_json
//       tests\reward_smoke.cpp Classes\adventure\RewardManager.cpp -o reward_smoke.exe
// 运行：
//   .\reward_smoke.exe
// =============================================================================
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "adventure/RewardManager.h"
#include "adventure/RunManager.h"  // RunState 完整定义

int main() {
  using namespace ccg;
  int failed = 0;
  auto check = [&](bool c, const char* name) {
    if (c) std::printf("[OK] %s\n", name);
    else { std::printf("[X ] %s\n", name); ++failed; }
  };

  // 构造一个确定性的 RunState。
  RunState run;
  run.seed = 100;
  run.floor = 2;
  run.deck = {"strike", "defend"};
  run.relics = {"iron_heart"};

  RewardManager rewards;
  rewards.SetCardPool({"a", "b", "c", "d", "e"});
  rewards.SetRelicPool({"iron_heart", "ember", "thorn_ring", "night_lamp"});

  // 1. 抽 3 张候选牌：数量对、不重复、确定性。
  {
    const auto c1 = rewards.RollCardChoices(run, 3);
    const auto c2 = rewards.RollCardChoices(run, 3);
    check(c1.size() == 3, "抽 3 张候选牌");
    std::set<CardDefId> s(c1.begin(), c1.end());
    check(s.size() == 3, "候选牌不重复");
    check(c1 == c2, "同 seed+floor 抽牌结果一致");
  }

  // 2. 请求数量超过池子时返回全部。
  {
    const auto all = rewards.RollCardChoices(run, 99);
    check(all.size() == 5, "池子不足时返回全部 5 张");
  }

  // 3. 遗物抽取排除已拥有的 iron_heart。
  {
    const auto r1 = rewards.RollRelicChoices(run, 3);
    check(r1.size() == 3, "抽 3 件候选遗物");
    for (const auto& r : r1) {
      if (r == "iron_heart") { check(false, "遗物候选不含已拥有的"); }
    }
    check(true, "遗物候选排除已拥有（不出现 iron_heart）");
    // 池子 4 件，已拥有 1 件，最多只能抽 3 件。
    check(rewards.RollRelicChoices(run, 99).size() == 3, "遗物池扣掉已拥有后为 3");
  }

  // 4. ApplyCardChoice 写回牌组。
  {
    RunState r = run;
    const size_t before = r.deck.size();
    check(rewards.ApplyCardChoice(&r, "a"), "选牌成功");
    check(r.deck.size() == before + 1 && r.deck.back() == "a", "牌已进牌组");
    check(!rewards.ApplyCardChoice(&r, ""), "空牌 id 被拒绝");
  }

  // 5. ApplyRelicChoice 写回遗物 + 拒绝重复。
  {
    RunState r = run;
    check(rewards.ApplyRelicChoice(&r, "ember"), "获得遗物成功");
    check(!rewards.ApplyRelicChoice(&r, "iron_heart"), "重复遗物被拒绝");
    check(!rewards.ApplyRelicChoice(&r, "ember"), "已获得过的遗物被拒绝");
  }

  // 6. RemoveCard 删牌。
  {
    RunState r = run;  // deck = {"strike", "defend"}
    check(rewards.RemoveCard(&r, "strike"), "删牌成功");
    check(r.deck.size() == 1 && r.deck[0] == "defend", "删的是第一张 strike");
    check(!rewards.RemoveCard(&r, "strike"), "删不存在的牌返回 false");
  }

  std::printf("\n结果: %d 项失败\n", failed);
  return failed == 0 ? 0 : 1;
}
