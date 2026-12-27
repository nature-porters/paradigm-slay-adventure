# 2026-12-20 · cards · 英雄卡牌与选角色界面

- 使用者：B
- 工具：DeepSeek（代码与素材处理脚本）、豆包（图像素材生成）
- 目的：把英雄正面/卡背、选角色背景、标题和返回按钮接入选角色场景，并实现鼠标悬停翻面。

## 提问

- 鼠标移到英雄卡牌区域时，如何翻到卡背、移出时翻回正面？
- 卡牌正反面图片比例一致（1024×1365，3:4）时，怎样用缩放动画实现翻面？
- 标题和返回按钮素材是深色不透明背景，怎样叠加到场景背景上？
- 现有选角色场景的文字和立绘如何替换成卡牌界面，同时保留选择角色和返回功能？

## 产出

- `Resources/characters/hero_ironwall.png`、`hero_poisonblade.png`：英雄卡正面
- `Resources/characters/hero_back_ironwall.png`、`hero_back_poisonblade.png`：英雄卡背面
- `Resources/images/select/bg_character_select.png`：选角色整体背景
- `Resources/images/select/title_select_hero.png`：标题素材（已去除深色背景并裁边）
- `Resources/images/select/btn_select.png`：选择按钮（已去除深色背景并裁边）
- `Resources/images/common/btn_back.png`：返回按钮（已去除深色背景并裁边）
- `Classes/scenes/CharacterSelectScene.h/.cpp`：
  - 背景、标题、两张英雄卡牌和返回按钮
  - `EventListenerMouse::onMouseMove` 检测鼠标进入/离开卡牌区域
  - `FlipCard()` 用 `ScaleTo` 先压扁再恢复，在中间切换正反面贴图
  - 保留 `Select` 按钮选择角色并进入地图
- `docs/08-素材清单与来源.md`：登记新增素材与来源
- `docs/12-AI使用记录.md`：新增本次台账行

## 人工修改

- B 使用豆包生成英雄卡正面/卡背、选角色背景、标题和返回按钮素材。
- 使用 Python（Pillow）对标题和返回按钮做深色背景抠除、透明杂点清理和裁边。
- 卡牌素材保留 1024×1365，显示时缩放到 260×347。
- 卡背上的属性/技能文字由素材本身呈现；如果后续需要代码叠加，可再调整。

## 我理解的关键点

- 卡牌翻面不需要 3D：把节点横向缩放到 0，切换正反面可见性，再缩放回 1 即可。
- `EventListenerMouse` 在桌面端收到鼠标移动事件，用设计坐标与卡牌中心做矩形命中判断。
- 标题/按钮的深色背景要用「从边缘向内泛洪填充」去除，避免把画面内部的深色细节一起抠掉。
- 卡牌节点不设锚点和内容尺寸，让子精灵以节点位置为中心，缩放动画才会绕中心翻转。

## 验证

- 重新构建通过。
- 自动模拟：主菜单进入选角色 → 鼠标进入第一张卡 → 翻到卡背；移出 → 翻回正面；进入第二张卡 → 翻到卡背。
- 点击 `Select` 能正常开始游戏，进程存活、无断言。
- `ctest` 7/7 通过。
