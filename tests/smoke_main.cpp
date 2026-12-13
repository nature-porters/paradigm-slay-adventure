// =============================================================================
// 冒烟测试：验证四条最基础的规则。
//
// 为什么现在就能跑：
//   DamageCalc.h 和 Rng.h 是 header-only（实现直接写在头文件里），
//   不需要任何 .cpp 实现，所以装完编译器就能运行。
//
// 怎么跑：
//   powershell -ExecutionPolicy Bypass -File tools\run_smoke.ps1
// =============================================================================

#include <cstdio>

#include "battle/DamageCalc.h"
#include "common/Rng.h"

namespace {

int g_failed = 0;

// 简单的断言：失败时打印是哪一条，不中断后续检查。
void Check(bool condition, const char* name) {
  if (condition) {
    std::printf("[OK] %s\n", name);
  } else {
    std::printf("[X ] %s\n", name);
    ++g_failed;
  }
}

}  // namespace

int main() {
  using namespace ccg;

  // 1. 伤害公式：10 基础 + 2 力量 = 12，虚弱后 9，护盾 5 吸收 5，掉 4 血。
  {
    const DamageResult d = ResolveDamage(10, 2, true, 5);
    Check(d.final_damage == 9 && d.blocked == 5 && d.hp_loss == 4,
          "伤害公式（力量 -> 虚弱 -> 护盾）");
  }

  // 2. 护盾足够时完全不掉血。
  {
    const DamageResult d = ResolveDamage(6, 0, false, 10);
    Check(d.blocked == 6 && d.hp_loss == 0, "护盾吸收");
  }

  // 3. 中毒：伤害等于层数（穿盾），结算后层数 -1。
  {
    Check(PoisonTickDamage(5) == 5 && PoisonAfterTick(5) == 4 &&
              PoisonAfterTick(0) == 0,
          "中毒穿盾与衰减");
  }

  // 4. 随机数：同一个种子，两台机器必须产生同样的序列。
  {
    Rng a(42);
    Rng b(42);
    bool same = true;
    for (int i = 0; i < 16; ++i) {
      if (a.NextU32() != b.NextU32()) {
        same = false;
        break;
      }
    }
    Check(same, "随机数确定性（同种子同序列）");
  }

  std::printf("\n");
  if (g_failed == 0) {
    std::printf("4/4 测试通过\n");
    return 0;
  }
  std::printf("%d 项失败\n", g_failed);
  return 1;
}
