// =============================================================================
// 文件：Classes/ui/RelicView.h
// 模块：ui（遗物展示）
// 所有者：C
// 消费者：C 的 MapScene（宝箱 / 事件获得遗物时展示）
//
// 职责：展示一件遗物——图标 + 名称 + 描述 + 继续按钮。
// 图标按 "images/icons/icon_relic_<id>.png" 加载（与 relics.json 的 id 一一对应），
// 素材缺失时退回色块占位，保证界面仍可用。
//
// 本组件只负责渲染，不依赖 RelicManager；name/text 由调用方解析好传入。
// =============================================================================
#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

class RelicView : public cocos2d::Node {
 public:
  static RelicView* create();
  virtual bool init() override;

  // 展示一件遗物。relic_id 用于解析图标，name/text 是显示用的名称与描述。
  void Show(const RelicDefId& relic_id, const std::string& name,
            const std::string& text);

  // 点「继续」后回调（由宿主场景关闭弹层 / 刷新地图）。
  std::function<void()> on_continue;

 private:
  // 遗物 id -> 图标素材路径。约定 images/icons/icon_relic_<id>.png。
  static std::string IconPathFor(const RelicDefId& relic_id);

  void Clear();

  cocos2d::Node* root_ = nullptr;
};

}  // namespace ccg
