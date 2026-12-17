// =============================================================================
// 文件：Classes/ui/CharacterView.h
// 所有者：A
//
// 角色显示与动画。战斗场景、角色选择场景都可以复用它。
//
// 现在先用“一张立绘 + 缩放/位移/变色”做占位动画；
// 等美术给了帧序列，再把 PlayIdle/PlayAttack 换成 Animation/Animate 即可，
// 外部调用不变。
// =============================================================================
#pragma once

#include <string>

#include "cocos2d.h"

namespace ccg {

class CharacterView : public cocos2d::Node {
 public:
  static CharacterView* Create(const std::string& character_id);

  bool init(const std::string& character_id);

  // 切换角色（换立绘）。
  void SetCharacter(const std::string& character_id);

  // 四种基础动作，内部会先停掉上一个动作。
  void PlayIdle();
  void PlayAttack();
  void PlayHit();
  void PlayDeath();

  // 默认朝右；朝左时水平翻转。
  void SetFacingRight(bool right);

  const std::string& character_id() const { return character_id_; }

 private:
  std::string ResolvePortrait(const std::string& character_id) const;
  void StopActions();

  std::string character_id_;
  cocos2d::Sprite* sprite_ = nullptr;
  bool facing_right_ = true;
};

}  // namespace ccg
