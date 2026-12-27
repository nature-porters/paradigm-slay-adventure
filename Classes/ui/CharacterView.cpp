// =============================================================================
// 文件：Classes/ui/CharacterView.cpp
// 所有者：A
// =============================================================================
#include "ui/CharacterView.h"

#include <new>
#include <string>

namespace ccg {
namespace {

constexpr float kIdleScale = 1.02f;
constexpr float kIdleDuration = 0.9f;

}  // namespace

CharacterView* CharacterView::Create(const std::string& character_id) {
  auto* view = new (std::nothrow) CharacterView();
  if (view != nullptr && view->init(character_id)) {
    view->autorelease();
    return view;
  }
  CC_SAFE_DELETE(view);
  return nullptr;
}

bool CharacterView::init(const std::string& character_id) {
  if (!Node::init()) {
    return false;
  }
  SetCharacter(character_id);
  return true;
}

void CharacterView::SetCharacter(const std::string& character_id) {
  character_id_ = character_id;

  if (sprite_ != nullptr) {
    sprite_->removeFromParent();
    sprite_ = nullptr;
  }

  sprite_ = cocos2d::Sprite::create(ResolvePortrait(character_id));
  if (sprite_ == nullptr) {
    // 连占位图都没有时，用一个色块，保证不崩。
    sprite_ = cocos2d::Sprite::create();
    auto* color = cocos2d::LayerColor::create(
        cocos2d::Color4B(80, 120, 200, 255), 120.0f, 180.0f);
    color->setPosition(cocos2d::Vec2(-60.0f, -90.0f));
    sprite_->addChild(color);
    sprite_->setContentSize(cocos2d::Size(120.0f, 180.0f));
  }

  sprite_->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));
  addChild(sprite_);

  setContentSize(sprite_->getContentSize());
  SetFacingRight(facing_right_);
  PlayIdle();
}

std::string CharacterView::ResolvePortrait(const std::string& character_id) const {
  // 沿用项目现有命名：characters/portrait_<id>.png
  // 也兼容 characters/<id>.png 和 characters/<id>/portrait.png。
  const std::string candidates[] = {
      "characters/portrait_" + character_id + ".png",
      "characters/" + character_id + ".png",
      "characters/" + character_id + "/portrait.png",
      "characters/portrait_player.png",
  };

  auto* file_utils = cocos2d::FileUtils::getInstance();
  for (const auto& path : candidates) {
    if (file_utils->isFileExist(path)) {
      return path;
    }
  }
  return candidates[3];
}

void CharacterView::SetFacingRight(bool right) {
  facing_right_ = right;
  setScaleX(right ? 1.0f : -1.0f);
}

void CharacterView::StopActions() {
  if (sprite_ != nullptr) {
    sprite_->stopAllActions();
    sprite_->setPosition(cocos2d::Vec2::ZERO);
    sprite_->setColor(cocos2d::Color3B(255, 255, 255));
    sprite_->setOpacity(255);
    sprite_->setRotation(0.0f);
  }
}

void CharacterView::PlayIdle() {
  if (sprite_ == nullptr) {
    return;
  }
  StopActions();

  auto* breathe = cocos2d::Sequence::create(
      cocos2d::ScaleTo::create(kIdleDuration, 1.0f, kIdleScale),
      cocos2d::ScaleTo::create(kIdleDuration, 1.0f, 1.0f),
      nullptr);
  sprite_->runAction(cocos2d::RepeatForever::create(breathe));
}

void CharacterView::PlayAttack() {
  if (sprite_ == nullptr) {
    return;
  }
  StopActions();

  const float dir = facing_right_ ? 1.0f : -1.0f;
  auto* lunge = cocos2d::Sequence::create(
      cocos2d::MoveBy::create(0.08f, cocos2d::Vec2(24.0f * dir, 0.0f)),
      cocos2d::MoveBy::create(0.12f, cocos2d::Vec2(-24.0f * dir, 0.0f)),
      cocos2d::CallFunc::create([this]() { PlayIdle(); }),
      nullptr);
  sprite_->runAction(lunge);
}

void CharacterView::PlayHit() {
  if (sprite_ == nullptr) {
    return;
  }
  StopActions();

  auto* flash = cocos2d::Sequence::create(
      cocos2d::TintTo::create(0.06f, 255, 80, 80),
      cocos2d::TintTo::create(0.10f, 255, 255, 255),
      nullptr);

  auto* shake = cocos2d::Sequence::create(
      cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(6.0f, 0.0f)),
      cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(-12.0f, 0.0f)),
      cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(6.0f, 0.0f)),
      nullptr);

  sprite_->runAction(cocos2d::Sequence::create(
      cocos2d::Spawn::create(flash, shake, nullptr),
      cocos2d::CallFunc::create([this]() { PlayIdle(); }),
      nullptr));
}

void CharacterView::PlayDeath() {
  if (sprite_ == nullptr) {
    return;
  }
  StopActions();

  sprite_->runAction(cocos2d::Spawn::create(
      cocos2d::FadeOut::create(0.45f),
      cocos2d::RotateBy::create(0.45f, 18.0f),
      nullptr));
}

}  // namespace ccg
