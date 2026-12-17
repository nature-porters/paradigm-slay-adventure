// =============================================================================
// 文件：Classes/ui/CardView.h
// 模块：ui（卡牌界面）
// 所有者：B
// 消费者：D 的 BattleScene（手牌区）、B 的 CardDemoScene（自测）
//
// 职责：把一张手牌画成卡面，并把"点击"变成回调。它不结算任何规则：
//   - 能不能打出由 CardManager::ValidatePlay / BattleManager 决定；
//   - CardView 只负责"显示成什么样"和"点了告诉场景"。
//
// 为什么要有 SetPlayable 而不是直接禁用点击：
//   验收要求"不可打出时置灰但**仍可点击**，点了要给拒绝提示"。
//   所以置灰只是视觉，on_tap 照常触发，由场景决定提示什么。
//
// 占位策略：卡面先用 DrawNode 画色块 + 文字，和 C 的 MapView 一个风格，
// 不依赖任何素材就能跑。素材到位后调 SetFrameTexture / SetArtTexture
// 换成 Sprite，其它代码不用动。
// =============================================================================
#pragma once

#include <functional>
#include <string>

#include "battle/GameState.h"   // CardSnapshot：UI 从快照里拿到的就是它
#include "cards/DeckManager.h"  // CardInstance：战斗内部用的实例
#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

class Card;  // 卡牌定义（名字/费用/描述/类型），Bind 时读，不拥有

class CardView : public cocos2d::Node {
 public:
  static CardView* create();
  bool init() override;

  // 绑定一张手牌。
  //   def 由 CardManager::GetPrototype(def_id) 提供，生命周期由卡池保证，
  //   CardView 只读，不持有。
  void Bind(const CardInstance& instance, const Card& def);

  // 便捷重载：直接用手牌快照绑定（D 的 BattleScene 只有 GameState，
  // 拿不到 CardInstance）。
  void Bind(const CardSnapshot& snapshot, const Card& def);

  // 选中：卡面上浮 + 金色描边。场景里做"点牌 → 再点敌人"时用。
  void SetSelected(bool selected);

  // 可打出/不可打出。不可打出时置灰，但点击回调照常触发。
  void SetPlayable(bool playable);

  // 打出动画：飞到屏幕中央再回调。动画期间由场景屏蔽重复点击。
  void PlayToCenter(const std::function<void()>& on_done);

  int instance_id() const { return instance_id_; }
  const CardDefId& def_id() const { return def_id_; }

  // 自测用：当前用的是哪张整卡面素材（空 = 色块卡面）。
  const std::string& full_card_texture() const { return full_path_; }

  // 自测用：整卡面素材是否真的解码成功（路径对但文件坏了也是 false）。
  bool full_card_texture_loaded() const { return full_art_loaded_; }

  // ---- 贴图接口（素材到位后调用；传空路径 = 继续用色块）----
  void SetFrameTexture(const std::string& path);  // 卡框：整张卡的底
  void SetArtTexture(const std::string& path);    // 卡图：上半部分的插画

  // 整张卡面贴图：素材本身就是"画好边框和文字的完整卡面"（3:4 整图）时用这个。
  // 设置后不再画费用圆/名称/描述，只保留"可打出描边"和"不可打出压暗"两层，
  // 因为那些信息已经画在图里了，再叠一层会重影。
  void SetFullCardTexture(const std::string& path);

  // 点击回调，参数是 instance_id。不可打出时也会触发。
  std::function<void(int)> on_tap;

  // 卡面显示尺寸：3:4，和素材 512x683 的比例一致。
  static constexpr float kWidth = 150.0f;
  static constexpr float kHeight = 200.0f;

 private:
  void Rebuild();  // 按当前数据与状态重画（选中/置灰都走这里）
  cocos2d::Color4F TypeColor() const;
  const char* TypeName() const;
  bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event);
  void onTouchEnded(cocos2d::Touch* touch, cocos2d::Event* event);

  // ---- 数据 ----
  int instance_id_ = kNoCard;
  CardDefId def_id_;
  std::string name_;
  std::string desc_;
  int cost_ = 0;
  CardType type_ = CardType::kSkill;
  bool exhaust_ = false;

  // ---- 状态 ----
  bool playable_ = true;
  bool selected_ = false;

  // ---- 贴图路径（空 = 用色块）----
  std::string frame_path_;
  std::string art_path_;
  std::string full_path_;
  bool full_art_loaded_ = false;

  // 所有可见内容挂在 content_ 上：动画只动 content_，自身位置不变，
  // 这样点击命中区域永远稳定。
  cocos2d::Node* content_ = nullptr;
  cocos2d::DrawNode* bg_ = nullptr;
  cocos2d::Sprite* frame_sprite_ = nullptr;
  cocos2d::Sprite* art_sprite_ = nullptr;
  cocos2d::Label* cost_label_ = nullptr;
  cocos2d::Label* name_label_ = nullptr;
  cocos2d::Label* desc_label_ = nullptr;
  cocos2d::Label* tag_label_ = nullptr;
  cocos2d::Label* type_label_ = nullptr;
};

}  // namespace ccg
