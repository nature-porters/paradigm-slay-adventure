# 2026-12-26 · battle/ui · 新增 22 张 UI 素材去背与归档

- 使用者：B
- 工具：DeepSeek（批量处理脚本）、豆包（图像生成）
- 目的：把桌面上 22 张新 UI 素材处理成透明 PNG，并放到游戏对应目录。

## 处理方式

- 背景图：统一缩放到 1920×1080。
- 标题类：按亮度提取文字主体，膨胀 2px 保留深色描边，清理底部背景碎点。
- 按钮/图标/货架：从边缘对深色背景做 flood fill，按钮只保留最大连通块，图标/货架保留主体连通块。
- 所有 UI 素材保留原画布尺寸，只去除背景，方便直接替换原有文字/按钮。
- 替换旧文件前已备份到 `slay-cocos/backup_2026-12-26/`。

## 产出

- 地图：`maps/bg_map.png`、`maps/title_adventure_map.png`、`maps/btn_character_status.png`、`maps/btn_back.png`
- 模式选择：`images/menu/title_mode_select.png`
- 联机大厅：`images/lobby/title_lobby.png`
- 战斗：`images/battle/btn_draw_pile.png`、`btn_discard_pile.png`、`icon_pause.png`、`icon_back.png`、`btn_end_turn.png`
- 休息：`images/rest/title_rest.png`、`title_rest_hint.png`、`btn_rest_heal.png`、`btn_rest_shop.png`、`bg_rest.png`
- 商店：`images/shop/bg_shop.png`、`title_shop.png`、`icon_gold_bag.png`、`icon_coin.png`、`panel_shelf.png`、`btn_leave.png`

## 验证

- 22 个目标文件均已写入 `D:\slay\Resources`。
- 所有 UI 素材四角透明，按钮/图标无大块背景残留。
- 背景图为 1920×1080。
- 旧 `maps/bg_map.png`、`images/battle/btn_end_turn.png` 已备份。
- 当前代码已自动使用：`maps/bg_map.png`、`images/battle/btn_end_turn.png`；其余素材待接入场景代码。

## 处理脚本

- `C:\Users\dx\Documents\deepseek-harness\default-workspace\slay-cocos\process_new_ui_assets.py`
