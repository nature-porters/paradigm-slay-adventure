# 2026-12-20 · result · 胜利/失败结算界面

- 使用者：B
- 工具：DeepSeek（代码与素材处理脚本）、豆包（图像素材生成）
- 目的：按角色和胜负显示对应的结算背景，并把返回按钮放到右下角。

## 提问

- 如何根据当前选择的角色（铁壁/毒刃）和胜负（胜利/失败）选择不同的结算背景？
- 如何从单机和联机状态中获取当前角色？
- 结算界面的按钮怎样统一放在右下角并保持合适大小？

## 产出

- `Resources/images/result/result_victory_ironwall.png`
- `Resources/images/result/result_defeat_ironwall.png`
- `Resources/images/result/result_victory_poisonblade.png`
- `Resources/images/result/result_defeat_poisonblade.png`
- `Resources/images/result/btn_back_menu_victory.png`（去背景裁边后 460×161）
- `Resources/images/result/btn_back_menu_defeat.png`（去背景裁边后 449×140）
- `Classes/scenes/ResultScene.h/.cpp`：
  - 新增 `SetCharacter`，单机和联机进入结算前设置角色
  - 按 `result_<victory|defeat>_<角色>.png` 选择背景并铺满窗口
  - 胜负标题显示 VICTORY / DEFEAT
  - 右下角返回按钮：胜利用金色按钮，失败用岩石按钮
  - 返回按钮点击后进入地图界面
- `Classes/app/AppDelegate.cpp`：
  - 单机结算前设置当前角色
  - 联机结算在关闭房间前保存本地玩家角色
- `docs/08-素材清单与来源.md`：登记 RESULT 素材

## 人工修改

- B 使用豆包生成四张角色结算背景和两张返回按钮。
- 使用 Python（Pillow）去除按钮深色背景、清理透明杂点并裁边。
- 结算背景保留 1920×1080。

## 我理解的关键点

- 角色信息在联机房间关闭后会被清空，所以必须在 CloseRoom 之前读取并保存到 ResultScene。
- 结算背景按“胜负 + 角色”组合选文件，避免四张图张冠李戴。
- 按钮统一按目标宽度缩放，再根据按钮尺寸计算右下角位置，才能让不同大小的图片都贴边对齐。

## 验证

- 重新构建通过。
- 临时启动到毒刃胜利结算：日志路径为 `images/result/result_victory_poisonblade.png`。
- 临时启动到铁壁失败结算：日志路径为 `images/result/result_defeat_ironwall.png`。
- 点击右下角返回按钮后进程存活、无断言。
- 恢复主菜单启动后，`ctest` 7/7 通过。
