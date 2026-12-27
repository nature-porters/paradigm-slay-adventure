// =============================================================================
// 文件：Classes/battle/Intent.cpp
// 负责人：A
//
// 这是 Intent.h 里两个函数的实现：
//   Describe()     把意图变成给玩家看的中文
//   operator==     判断两个意图是否相同（用来决定要不要刷新界面）
//
// 为什么这么写：
//   Describe 只是拼字符串，不碰任何游戏状态，所以可以随便调用；
//   operator== 必须比较所有会影响显示的字段，否则"意图变了但界面没更新"。
// =============================================================================
#include "battle/Intent.h"

#include <string>

namespace ccg {

std::string Intent::Describe() const {
  std::string out;

  if (kind == "attack" || kind == "attack_defend") {
    out = "攻击 " + std::to_string(damage);
    if (hits > 1) {
      out += "×" + std::to_string(hits);
    }
    if (kind == "attack_defend" && block > 0) {
      out += " + 防御 " + std::to_string(block);
    }
  } else if (kind == "defend") {
    out = "防御 +" + std::to_string(block);
  } else if (kind == "buff") {
    out = "强化自身";
  } else if (kind == "debuff") {
    out = "施加 " + std::to_string(stacks) + " 层";
    out += status.empty() ? "负面状态" : status;
  } else {
    out = "未知行动";
  }

  // 有中文名就附在后面，例如"攻击 7（酸液喷射）"
  if (!label.empty()) {
    out += "（" + label + "）";
  }
  return out;
}

bool Intent::operator==(const Intent& other) const {
  return kind == other.kind && damage == other.damage && hits == other.hits &&
         block == other.block && status == other.status &&
         stacks == other.stacks && target_player == other.target_player &&
         label == other.label;
}

}  // namespace ccg
