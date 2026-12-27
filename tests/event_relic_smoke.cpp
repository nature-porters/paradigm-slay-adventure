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
    // 数据驱动事件：加载 events.json，验证条件 / 效果。
    std::string ev_err;
    check(ev.LoadFromJson("Resources/data/events.json", &ev_err), "加载 events.json");
    check(ev.events().size() == 10, "10 个事件");

    // PickRandom：同 seed + floor 结果一致（确定性随机）。
    {
      RunState r = run;
      r.seed = 12345;
      r.floor = 3;
      const EventDef* a = ev.PickRandom(r);
      const EventDef* b = ev.PickRandom(r);
      check(a != nullptr && a == b, "PickRandom 同 seed+floor 一致");
    }

    const EventDef* miner = ev.Get("miner");
    check(miner != nullptr && miner->title == "矿工的交易", "查到矿工事件");

    // 条件：hp=50 >= 10，矿工的两个选项都满足。
    {
      std::vector<int> opts = ev.EligibleOptions(run, *miner);
      check(opts.size() == 2, "矿工两个选项都可选");
      RunState r = run;
      EventResult res = ev.Resolve(&r, *miner, 0);
      check(r.hp == 40 && r.relics.size() == 2 && !res.relic_id.empty(),
            "矿工：扣 10 血得遗物");
    }
    // 条件：游商「花 50 金币买遗物」在金币不足时不可选。
    {
      const EventDef* merchant = ev.Get("wandering_merchant");
      check(merchant != nullptr, "查到游商事件");
      RunState poor = run;  // gold = 0
      check(ev.EligibleOptions(poor, *merchant).size() == 1,
            "金币不足时游商只有「离开」可选");
      RunState rich = run;
      rich.gold = 100;
      check(ev.EligibleOptions(rich, *merchant).size() == 3,
            "金币充足时游商三选项都可选");
      EventResult res = ev.Resolve(&rich, *merchant, 0);
      check(rich.gold == 50 && rich.relics.size() == 2 && !res.relic_id.empty(),
            "游商：花 50 金币得遗物");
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
