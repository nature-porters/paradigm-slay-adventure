// =============================================================================
// 文件：Classes/battle/BattleLog.cpp
// 模块：battle（战斗日志）
// 所有者：A
//
// 把事件列表导成多行文本，供战斗界面右侧日志面板和答辩演示使用。
//
// 为什么不在日志里重新组织语言：
//   事件里的 text 是在结算时写好的（那一刻最清楚上下文），
//   日志只负责按 seq 顺序拼接，避免两处措辞不一致。
// =============================================================================
#include "battle/BattleLog.h"

#include <string>

namespace ccg {

std::string BattleLog::ToText() const {
  std::string out;
  for (const BattleEvent& event : events_) {
    out += "[";
    out += std::to_string(event.seq);
    out += "] R";
    out += std::to_string(event.round);
    out += " ";
    out += event.text;
    out += "\n";
  }
  return out;
}

}  // namespace ccg
