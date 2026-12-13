// =============================================================================
// EventManager + RelicManager 冒烟测试（C 部分）。
//
// 编译（在仓库根目录执行）：
//   g++ -std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8
//       -I Classes -I third_party/nlohmann_json
//       tests\event_relic_smoke.cpp Classes\adventure\EventManager.cpp
//       Classes\adventure\RelicManager.cpp -o event_relic_smoke.exe
//
// 注意：下面的 CardFactory::CreateEffect 是【测试专用】桩，因为 B 还没实现
// 真正的效果工厂。它返回 nullptr，用来验证遗物触发的排序与 every_n 计数。
// =============================================================================
#include <cstdio>
#include <string>
#include <vector>

#include "adventure/EventManager.h"
#include "adventure/RelicManager.h"
#include "adventure/RunManager.h"  // RunState 完整定义

namespace ccg {

// 测试桩：B 的 CardFactory::CreateEffect 尚未实现。
std::unique_ptr<CardEffect> CardFactory::CreateEffect(const EffectDef& def) {
  (void)def;
  return nullptr;
}

// 测试桩：一个什么都不做的 BattleContext。
class MockContext : public BattleContext {
 public:
  void DealDamageToEnemy(int, int, int, int) override {}
  void DealDamageToPlayer(int, int, int, int) override {}
  void GainBlock(int, int) override {}
  void HealPlayer(int, int) override {}
  void ApplyStatusToEnemy(int, const StatusId&, int) override {}
  void ApplyStatusToPlayer(int, const StatusId&, int) override {}
  int ConsumeStatusFromEnemy(int, const StatusId&) override { return 0; }
  void DrawCards(int, int) override {}
  void GainEnergy(int, int) override {}
  int PlayerBlock(int) const override { return 0; }
  int PlayerStatus(int, const StatusId&) const override { return 0; }
};

}  // namespace ccg

int main() {
  using namespace ccg;
  int failed = 0;
  auto check = [&](bool c, const char* name) {
    if (c) std::printf("[OK] %s\n", name);
    else { std::printf("[X ] %s\n", name); ++failed; }
  };

  // ---- EventManager ----
  {
    RunState run;
    run.seed = 100;
    run.floor = 0;
    run.max_hp = 80;
    run.hp = 50;
    run.deck = {"strike", "defend"};
    run.relics = {"iron_heart"};

    EventManager ev;
    ev.SetRelicPool({"iron_heart", "ember", "thorn_ring", "night_lamp"});

    // 休息回血：30% 最大生命向上取整 = 24，50+24=74。
    {
      RunState r = run;
      check(ev.ResolveRest(&r, 0) == EventOutcome::kHealed, "休息回血");
      check(r.hp == 74, "回 30% = 24");
    }
    // 回血不超上限。
    {
      RunState r = run;
      r.hp = 79;
      ev.ResolveRest(&r, 0);
      check(r.hp == 80, "回血不超上限");
    }
    // 休息删牌：有牌返回 kRemovedCard。
    check(ev.ResolveRest(&run, 1) == EventOutcome::kRemovedCard, "休息选择删牌");
    {
      RunState r = run;
      r.deck.clear();
      check(ev.ResolveRest(&r, 1) == EventOutcome::kNothing, "无牌可删返回 kNothing");
    }
    // 宝箱：给一件未拥有的遗物。
    {
      RunState r = run;
      check(ev.ResolveTreasure(&r) == EventOutcome::kGainedRelic, "宝箱得遗物");
      check(r.relics.size() == 2 && r.relics[1] != "iron_heart", "给的是新遗物");
    }
    // 文本事件：扣血换遗物 / 回血 / 无事。
    {
      RunState r = run;
      ev.ResolveTextEvent(&r, 0, 0);
      check(r.hp == 40 && r.relics.size() == 2, "事件 0：扣 10 血换遗物");
    }
    {
      RunState r = run;
      ev.ResolveTextEvent(&r, 1, 0);
      check(r.hp == 65, "事件 1：回 15 血");
    }
    {
      RunState r = run;
      ev.ResolveTextEvent(&r, 2, 0);
      check(r.hp == 50 && r.relics.size() == 1, "事件 2：无事发生");
    }
  }

  // ---- RelicManager ----
  {
    RelicManager rm;
    std::string err;
    check(rm.LoadFromJson("Resources/data/relics.json", &err), "加载 relics.json");
    check(rm.AllIds().size() == 6, "6 个遗物");

    const RelicDef* thorn = rm.Get("thorn_ring");
    check(thorn != nullptr && thorn->every_n == 3, "thorn_ring every_n=3");

    const RelicDef* ih = rm.Get("iron_heart");
    check(ih != nullptr && ih->trigger == RelicTrigger::kBattleStart,
          "iron_heart 战斗开始触发");

    rm.Attach(0, {"thorn_ring"});
    check(rm.Has(0, "thorn_ring") && !rm.Has(0, "iron_heart"), "装备/查询遗物");

    // every_n：第 3 张牌触发一次并归零。
    MockContext ctx;
    rm.OnTrigger(RelicTrigger::kCardPlayed, ctx, 0);
    check(rm.Counter(0, "thorn_ring") == 1, "第 1 张牌 counter=1");
    rm.OnTrigger(RelicTrigger::kCardPlayed, ctx, 0);
    check(rm.Counter(0, "thorn_ring") == 2, "第 2 张牌 counter=2");
    rm.OnTrigger(RelicTrigger::kCardPlayed, ctx, 0);
    check(rm.Counter(0, "thorn_ring") == 0, "第 3 张牌触发并归零");
    rm.OnTrigger(RelicTrigger::kCardPlayed, ctx, 0);
    check(rm.Counter(0, "thorn_ring") == 1, "重新计数");
  }

  std::printf("\n结果: %d 项失败\n", failed);
  return failed == 0 ? 0 : 1;
}
