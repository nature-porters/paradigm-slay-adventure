#pragma once

#include "cocos2d.h"

namespace ccg {
namespace ui_theme {

// 全局界面字体与字号：所有场景/控件统一用微软雅黑，避免中英文混用 Arial。
inline constexpr const char* kFont = "Microsoft YaHei";

// 统一文字颜色：正文、次要、强调、危险、成功。
inline const cocos2d::Color3B kText(235, 235, 245);
inline const cocos2d::Color3B kMuted(170, 178, 195);
inline const cocos2d::Color3B kAccent(230, 180, 80);
inline const cocos2d::Color3B kDanger(255, 110, 110);
inline const cocos2d::Color3B kSuccess(130, 215, 165);

// 统一字号层级：页面标题、区块标题、正文、小字、极小字。
inline constexpr int kTitleSize = 40;
inline constexpr int kHeadingSize = 30;
inline constexpr int kBodySize = 22;
inline constexpr int kSmallSize = 18;
inline constexpr int kTinySize = 14;

}  // namespace ui_theme
}  // namespace ccg
