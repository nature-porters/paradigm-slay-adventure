// =============================================================================
// 文件：Classes/common/Types.cpp
// 所有者：A
// 作用：把 RejectReason 转成给玩家看的中文。
// =============================================================================
#include "common/Types.h"

namespace ccg {

    const char* ToString(RejectReason reason) {
        switch (reason) {
        case RejectReason::kNone:            return "成功";
        case RejectReason::kNotYourTurn:     return "还没轮到你";
        case RejectReason::kNotYourCard:     return "这是队友的牌";
        case RejectReason::kCardNotInHand:   return "这张牌不在手牌";
        case RejectReason::kNotEnoughEnergy: return "能量不足";
        case RejectReason::kInvalidTarget:   return "请选择有效目标";
        case RejectReason::kCardUnplayable:  return "这张牌无法打出";
        case RejectReason::kBattleOver:      return "战斗已结束";
        case RejectReason::kStaleSeq:        return "状态已更新，请重试";
        case RejectReason::kUnknownCard:     return "未知卡牌";
        }
        return "未知错误";
    }

}  // namespace ccg