# 2026-12-27 · events · 随机事件 UI 素材归档

- 使用者：B
- 工具：DeepSeek（归档与文档）、豆包（图像生成）
- 目的：把随机事件界面的标题、事件图画、选项按钮、离开按钮和结算卷轴素材放入项目目录。

## 事件清单

当前 `Resources/data/events.json` 共 10 个随机事件：

| id | 标题 |
| --- | --- |
| miner | 矿工的交易 |
| bonfire | 篝火余温 |
| wandering_merchant | 游商 |
| mysterious_altar | 神秘祭坛 |
| blacksmith | 铁匠铺 |
| abandoned_camp | 废弃营地 |
| ancient_fountain | 古老喷泉 |
| wandering_priest | 流浪牧师 |
| training_dummy | 训练假人 |
| merchant_caravan | 商队 |

## 归档结果

- 10 张标题图：`Resources/images/events/title_<id>.png`，900×225。
- 10 张事件图画：`Resources/images/events/<id>.png`，960×539。
- 2 张选项按钮：`btn_option.png`、`btn_option_hanging.png`，900×150。
- 1 张离开按钮：`btn_leave.png`，420×120。
- 1 张结算卷轴：`panel_result_scroll.png`，1000×750。
- 共 24 张，已同步到 Debug 运行目录的 `Resources/images/events/`。

## 当前状态

- 事件图画已按 `images/events/<event_id>.png` 命名，当前 `ShowChoiceOverlay` 会自动读取；事件标题、选项按钮、离开按钮和卷轴尚未接入代码。
- 24 张图目前都是不透明黑底，尚未做透明/边缘渐隐处理；后续接入灰色蒙版前需要处理：
  - 标题、事件图画、选项按钮、离开按钮：中心清晰、边缘渐隐为透明；
  - 结算卷轴：去掉黑底，保留完整卷轴边缘，整体明度偏低；
  - 选项/离开按钮和卷轴的文字由代码叠加，标题图本身带标题文字。

## 界面接入（2026-12-27）

- 事件素材处理：
  - 标题、事件图画、选项按钮、离开按钮：按圆角矩形软蒙版做边缘渐隐，中心保持清晰；
  - 结算卷轴：从四角泛洪去除黑底，裁剪到卷轴内容，保留完整边缘。
- `MapScene::ShowChoiceOverlay`：
  - 事件弹层使用灰色蒙版；
  - 事件标题优先加载 `images/events/title_<event_id>.png`，缺失时退回文字；
  - 事件图画使用 `images/events/<event_id>.png`；
  - 选项按钮使用 `btn_option.png` / `btn_option_hanging.png`，文字由 Label 叠加；
  - “离开”选项使用 `btn_leave.png`；
  - 事件弹层添加触摸拦截，防止点穿到地图。
- `MapScene::ShowEventResult`：
  - 选择选项后显示结算卷轴，灰色蒙版上只有卷轴；
  - 卷轴按最大 66%×82% 适配屏幕并压低明度；
  - 结算文字由 Label 叠加在卷轴上；
  - “继续”按钮关闭卷轴；如果选项获得遗物，继续后接续展示遗物获得界面。
- 事件选项按钮布局：按钮高度 84，选项区中心约在屏幕高度 21.2%，三行选项底部仍留有边距。
- 验证：
  - 构建通过，游戏可启动；
  - 事件弹层、选项点击、结算卷轴创建、继续关闭流程点击验证通过；
  - 游戏内截图确认事件标题、图画、选项按钮和灰色蒙版布局正常。
- 临时测试入口、日志和截图代码已删除；原始 `run_save.json` 已恢复。
- 未更新 Release 体验包。

## 验证

- 文件复制后确认 `Resources/images/events/` 共 24 个文件。
- 重新构建 Debug 版后确认运行目录 `Resources/images/events/` 共 24 个文件。
- 本次未修改事件 UI 代码，也未更新 Release 体验包。
