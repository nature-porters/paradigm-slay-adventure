// =============================================================================
// ShopManager 冒烟测试（C 部分）。
//
// 编译（在仓库根目录执行）：
//   g++ -std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8
//       -I Classes -I third_party/nlohmann_json
//       tests\shop_smoke.cpp Classes\adventure\ShopManager.cpp -o shop_smoke.exe
// 运行：
//   .\shop_smoke.exe
// =============================================================================
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "adventure/RunManager.h"  // RunState 完整定义
#include "adventure/ShopManager.h"

int main() {
  using namespace ccg;
  int failed = 0;
  auto check = [&](bool c, const char* name) {
    if (c) std::printf("[OK] %s\n", name);
    else { std::printf("[X ] %s\n", name); ++failed; }
  };

  RunState run;
  run.seed = 100;
  run.floor = 3;
  run.gold = kStartingGold;
  run.deck = {"strike"};
  run.relics = {"iron_heart"};

  ShopManager shop;
  shop.SetCardPool({"a", "b", "c", "d", "e", "f"});
  shop.SetRelicPool({"iron_heart", "ember", "thorn_ring", "night_lamp"});

  // 1. RollStock：3 张卡 + 1 件遗物，遗物排除已拥有；同 seed+floor 一致。
  {
    const auto s1 = shop.RollStock(run);
    const auto s2 = shop.RollStock(run);
    check(s1.cards.size() == 3, "商店刷 3 张卡");
    std::set<CardDefId> cs(s1.cards.begin(), s1.cards.end());
    check(cs.size() == 3, "商店卡牌不重复");
    check(!s1.relic.empty() && s1.relic != "iron_heart", "商店刷 1 件新遗物");
    check(s1.cards == s2.cards && s1.relic == s2.relic, "同 seed+floor 商品一致");
  }

  // 2. 池子不足：卡池只有 2 张返回 2 张；遗物池空则无遗物。
  {
    ShopManager small;
    small.SetCardPool({"a", "b"});
    small.SetRelicPool({});
    const auto s = small.RollStock(run);
    check(s.cards.size() == 2, "卡池不足返回全部 2 张");
    check(s.relic.empty(), "遗物池空则无遗物");
  }

  // 3. 买卡：扣钱 + 加牌；金币不足拒绝。
  {
    RunState r = run;
    check(shop.BuyCard(&r, "a"), "买卡成功");
    check(r.gold == kStartingGold - kShopCardPrice, "买卡扣钱");
    check(r.deck.size() == 2 && r.deck.back() == "a", "卡进牌组");
    r.gold = 0;
    check(!shop.BuyCard(&r, "b"), "金币不足买卡被拒");
    check(r.deck.size() == 2, "拒绝后牌组不变");
  }

  // 4. 买遗物：扣钱 + 加遗物；重复 / 金币不足拒绝。
  {
    RunState r = run;
    check(shop.BuyRelic(&r, "ember"), "买遗物成功");
    check(r.gold == kStartingGold - kShopRelicPrice, "买遗物扣钱");
    check(r.relics.size() == 2 && r.relics.back() == "ember", "遗物进背包");
    r.gold = kShopRelicPrice;
    check(!shop.BuyRelic(&r, "iron_heart"), "已拥有遗物被拒");
    r.gold = 0;
    check(!shop.BuyRelic(&r, "thorn_ring"), "金币不足买遗物被拒");
  }

  // 5. 稀有度定价 + 加权抽取。
  {
    ShopManager rshop;
    rshop.SetCardPool({"c1", "c2", "u1", "r1"});
    rshop.SetCardRarity({{"c1", Rarity::kCommon}, {"c2", Rarity::kCommon},
                         {"u1", Rarity::kUncommon}, {"r1", Rarity::kRare}});
    check(rshop.CardPrice("c1") == kShopCardPriceCommon, "普通卡价 30");
    check(rshop.CardPrice("u1") == kShopCardPriceUncommon, "罕见卡价 45");
    check(rshop.CardPrice("r1") == kShopCardPriceRare, "稀有卡价 60");

    RunState r = run;
    r.gold = kShopCardPriceRare;  // 60
    check(rshop.BuyCard(&r, "r1"), "够钱买稀有卡");
    check(r.gold == 0, "稀有卡扣 60");
    r.gold = kShopCardPriceCommon;  // 30
    check(!rshop.BuyCard(&r, "r1"), "金币不足买稀有卡被拒");

    // 加权：普通卡比稀有卡更常出现在商品里。
    int common_count = 0;
    int rare_count = 0;
    for (int seed = 1; seed <= 200; ++seed) {
      RunState rr;
      rr.seed = seed;
      rr.floor = 1;
      const auto s = rshop.RollStock(rr);
      for (const auto& id : s.cards) {
        if (id == "r1") ++rare_count;
        else ++common_count;
      }
    }
    check(common_count > rare_count, "普通卡出现次数多于稀有卡");
  }

  std::printf("\n结果: %d 项失败\n", failed);
  return failed == 0 ? 0 : 1;
}
