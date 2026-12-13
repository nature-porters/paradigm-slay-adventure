// =============================================================================
// 文件：Classes/common/Rng.h
// 模块：common（公共工具）
// 所有者：A（战斗系统）
// 消费者：A（洗牌、敌人选目标）、C（地图生成、奖励抽取）
//
// 为什么不用 std::rand()：
//   1. std::rand() 的实现依赖编译器/平台，同一份代码在两台机器上
//      可能给出不同序列，联机时会导致两边洗牌结果不一致。
//   2. std::rand() 的全局状态无法存档、无法回放、无法放进快照。
//
// 这个类只用 uint64_t 的加减乘，C++ 标准保证结果一致，
// 所以"同一个 seed + 同样的调用顺序 = 同样的结果"在任何机器上都成立。
//
// 使用约定（很重要）：
//   - 被拒绝的操作路径上，一个随机数都不能取。否则两台机器的
//     随机序列会错位，后面所有洗牌都不一样。
//   - 战斗开始时由主机生成 seed，随 GameState 下发。
// =============================================================================
#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace ccg {

class Rng {
 public:
  // 用 seed 初始化。默认 0 只是为了方便测试，正式代码必须传真实种子。
  explicit Rng(uint64_t seed = 0) { Reseed(seed); }

  // 重置成一条新的随机流。同一个 seed 一定得到同一条流。
  void Reseed(uint64_t seed) {
    state_ = 0;
    inc_ = (seed << 1u) | 1u;  // 必须是奇数，PCG 的要求
    NextU32();                 // 丢弃前两个输出，让状态充分混合
    state_ += seed;
    NextU32();
  }

  // 生成一个 32 位随机数（PCG32 算法）。
  //
  // 注意：返回值基于"推进前"的状态。这是 PCG 的标准写法，
  // 改成先推进再取会让序列和论文不一致，但本身仍可用——
  // 关键是全项目只能有一种写法，否则两台机器对不上。
  uint32_t NextU32() {
    const uint64_t old = state_;
    state_ = old * 6364136223846793005ULL + inc_;

    // 把高位异或到低位，再右移，得到 32 位
    const uint32_t xorshifted =
        static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
    // 取高 5 位作为旋转位数
    const uint32_t rot = static_cast<uint32_t>(old >> 59u);
    // 循环右移 rot 位
    return (xorshifted >> rot) | (xorshifted << ((~rot + 1u) & 31u));
  }

  // 返回闭区间 [lo, hi] 内的随机整数。
  //
  // 如果 lo >= hi 直接返回 lo，且**不消耗随机数**——
  // 这样"只有一个候选"的情况不会打乱序列。
  int Range(int lo, int hi) {
    if (hi <= lo) return lo;
    const uint32_t span = static_cast<uint32_t>(hi - lo + 1);
    return lo + static_cast<int>(NextU32() % span);
  }

  // Fisher-Yates 洗牌，从后往前交换。
  //
  // 用模板是因为抽牌堆、遗物列表、地图节点都要洗，
  // 写一次比复制三份可靠。
  template <typename T>
  void Shuffle(std::vector<T>& v) {
    for (std::size_t i = v.size(); i > 1; --i) {
      const std::size_t j =
          static_cast<std::size_t>(Range(0, static_cast<int>(i - 1)));
      std::swap(v[i - 1], v[j]);
    }
  }

  // 下面两个用于快照/存档：把 (state, inc) 存下来，
  // 下次恢复后能继续产生同样的序列（用于回放和调试）。
  uint64_t state() const { return state_; }
  uint64_t inc() const { return inc_; }
  void SetState(uint64_t state, uint64_t inc) {
    state_ = state;
    inc_ = inc;
  }

 private:
  uint64_t state_ = 0;  // 当前状态
  uint64_t inc_ = 1;    // 流标识，必须是奇数
};

}  // namespace ccg
