#pragma once

#include "cocos2d.h"

namespace ccg {
namespace ui_theme {

// 全局界面字体与字号：所有场景/控件统一用同一套字体。
// 当前使用 Resources/fonts 里的霞鹜文楷；换字体时只改这里。
inline constexpr const char* kFont = "LXGW WenKai";
inline constexpr const char* kFontFile = "fonts/LXGWWenKai-Medium.ttf";
inline constexpr const char* kBattleFontFile = "fonts/LXGWWenKai-Medium.ttf";

// 用 TTF 字体创建标签，保留 createWithSystemFont 的调用方式，
// 这样各场景只需要替换函数名，不用改文字和字号。
inline cocos2d::Label* CreateLabel(const std::string& text,
                                   const std::string& /*font*/,
                                   float font_size) {
  return cocos2d::Label::createWithTTF(text, kFontFile, font_size);
}

inline cocos2d::Label* CreateLabel(const std::string& text,
                                   const std::string& /*font*/,
                                   float font_size,
                                   const cocos2d::Size& dimensions,
                                   cocos2d::TextHAlignment h_alignment,
                                   cocos2d::TextVAlignment v_alignment) {
  auto* label = cocos2d::Label::createWithTTF(text, kFontFile, font_size);
  if (label != nullptr) {
    label->setDimensions(dimensions.width, dimensions.height);
    label->setHorizontalAlignment(h_alignment);
    label->setVerticalAlignment(v_alignment);
  }
  return label;
}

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

inline cocos2d::Label* CreateBattleLabel(const std::string& text,
                                         const std::string& /*font*/,
                                         float font_size) {
  return cocos2d::Label::createWithTTF(text, kBattleFontFile, font_size);
}

inline cocos2d::Label* CreateBattleLabel(const std::string& text,
                                         const std::string& /*font*/,
                                         float font_size,
                                         const cocos2d::Size& dimensions,
                                         cocos2d::TextHAlignment h_alignment,
                                         cocos2d::TextVAlignment v_alignment) {
  auto* label =
      cocos2d::Label::createWithTTF(text, kBattleFontFile, font_size);
  if (label != nullptr) {
    label->setDimensions(dimensions.width, dimensions.height);
    label->setHorizontalAlignment(h_alignment);
    label->setVerticalAlignment(v_alignment);
  }
  return label;
}

}  // namespace ui_theme
}  // namespace ccg
