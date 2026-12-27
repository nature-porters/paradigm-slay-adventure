// =============================================================================
// 文件：Classes/ui/RelicBar.h
// 所有者：A
//
// 战斗画面中的遗物图标栏：只读 RelicSnapshot，显示当前装备的遗物图标。
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "cocos2d.h"
#include "battle/GameState.h"

namespace ccg {

class RelicBar : public cocos2d::Node {
 public:
  static RelicBar* Create(float icon_scale = 0.55f);
  bool init(float icon_scale);

  // 传入当前玩家的遗物快照；相同内容不会重复重建。
  void SetRelics(const std::vector<RelicSnapshot>& relics);

 private:
  float icon_scale_ = 0.55f;
  std::string signature_;
  std::vector<cocos2d::Node*> icons_;
};

}  // namespace ccg
