# 2026-12-14 · cards · 接入 SpireShadow 图像素材

- 使用者：B
- 工具：DeepSeek
- 目的：把 `SpireShadow-Demo-assets-png.zip`（34 张 PNG，195 MB）处理成游戏可用素材并接进 Cocos

## 提问

- 4K 背景、2048² 立绘、单张 7 MB 的卡图，怎么处理才能进 git 又不糊？
- 卡图是 1776×2368 的整图（94% 不透明），和 `CardView` 的 116×164 怎么对应？
- 素材文件名是拼音、和 `cards.json` 的 id 对不上，怎么映射？
- 图片明明放进 `Resources` 了，为什么游戏里看不到？

## 产出

- 尺寸处理（Pillow）：背景 1920×1080、卡面 512×683、立绘 512×512、
  按钮裁掉透明边后 512 宽、UI 图集减半；**195 MB → 19.7 MB**
- 目录（按 `docs/23` 的布局）：
  `Resources/cards/art/`（13）、`characters/`（1）、`enemies/`（5）、
  `ui/{menu,battle,common,map}/`
- `CardView`：新增 `SetFullCardTexture()` 整张卡面模式（铺满、隐藏自绘文字、
  不可打出压暗、选中描边），以及 `full_card_texture_loaded()` 自测查询
- `CardDemoScene`：背景换成 `battle_bg`，5 张卡用素材卡面
- `CMakeLists.txt`：补 `copy_directory` 整目录同步资源

## 人工修改

- 待 B 确认：5 张卡的映射是否合理（打击/防御/重击/连击/铁拳）
- 待 B 确认：其余 9 张卡是否用近似图凑，还是继续色块
- 待 B/D 登记：素材来源与授权必须写进 `docs/08`，否则违反 `docs/00` 第 8 节硬规则

## 我理解的关键点

- 引擎的 `cocos_copy_target_res` 在**配置阶段**用 `GLOB_RECURSE` 固定文件清单，
  之后新增的图片不会进拷贝命令 → 表现是"放进 Resources 了但游戏里没有"；
  用 `copy_directory` 每次生成覆盖一遍更稳。
- 整卡面素材（3:4、94% 不透明）要整张铺满并隐藏自绘文字，不能当插画塞进卡框。
- 卡面在 116×164 下，图里烘焙的文字会小到看不清 → 要么放大卡牌，要么只用插画部分。

## 验证

- 构建通过，`ctest` 7/7。
- 运行日志：`bg=loaded`，5 张卡 `art=...[loaded]`。
- 未验证：观感（颜色、卡面文字可读性）——需要人眼看窗口。
