# 2026-12-21 · ui · 模式选择 / 联机大厅 / 结算图片按钮

- 使用者：A
- 工具：DeepSeek
- 目的：把“开始游戏”后的单人/联机模式选择、联机大厅、加入房间、结算场景的文字按钮换成图片，并接入结算图片。

## 提问

- 主菜单点“开始游戏”后，怎么先进入单人/联机模式选择，而不是直接进单人？
- Lobby/Join 里的 `MenuItemLabel` 怎么替换成 `MenuItemImage`？
- 结算场景的胜利/失败图片路径是什么，图片缺失时怎么办？
- 主菜单原来的临时 `Co-op` 文字按钮还要保留吗？

## 产出

- `Classes/scenes/ModeSelectScene.h/.cpp`：新增模式选择场景，Single Player / Co-op / Back 使用图片按钮。
- `Classes/scenes/SceneManager.h`：`SceneId` 增加 `kModeSelect`。
- `Classes/app/AppDelegate.cpp`：注册 `kModeSelect` 和 `kResult`；单机/联机战斗结束按胜负进结算。
- `Classes/scenes/MainMenuScene.cpp`：`OnSingle()` 改为进入 `kModeSelect`；删除临时 Co-op 文字按钮。
- `Classes/scenes/LobbyScene.h/.cpp`：创建房间、加入房间、选铁壁/毒刃、准备、开始、返回改为 `MenuItemImage`；移除 `ready_label_` 文字切换。
- `Classes/scenes/JoinScene.cpp`：加入房间/返回改为图片按钮。
- `Classes/scenes/ResultScene.h/.cpp`：新增结算场景，按 `result_victory.png` / `result_defeat.png` 显示，缺图时回退文字。
- `docs/24-素材命名与存放.md`：补模式选择、联机大厅、加入房间的按钮图片名和 `images/lobby/` 路径。

## 人工修改

- 对照 `Resources/images/menu`、`lobby`、`common` 确认实际文件名。
- 统一 `MenuItemImage` 缩放：模式选择 0.34，大厅/加入 0.28。
- 结算场景保留文字回退，避免图片没提交时白屏。
- 准备按钮去掉文字后，由上方状态栏显示 Ready / Not Ready。

## 我理解的关键点

- `MenuItemLabel` 和 `MenuItemImage` 不是同一类型，替换时头文件成员类型也要改。
- 图片按钮的点击区域是图片缩放后的尺寸，布局不能沿用文字按钮的坐标。
- 结算图片路径在 `Resources/images/result/`，缺失时要有文字兜底。
- 主菜单只保留“开始游戏”，模式选择放到下一层，避免入口重复。

## 验证

- `run_all_checks` 8 项全部通过，CTest 15 项通过。
- Cocos Win32 构建通过并启动。
- 模式选择、大厅、加入、结算按钮都能按图片显示；结算图片缺失时显示 `VICTORY` / `DEFEAT` 文字。
