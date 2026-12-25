# 2026-12-26 · battle/ui · 22 张 UI 素材接入各界面

- 使用者：B
- 工具：DeepSeek
- 目的：把新处理的 22 张素材放到对应场景，并调整间距避免互相遮挡。

## 接入内容

- 模式选择：`title_mode_select.png` 替换“模式选择”文字标题。
- 联机大厅：`title_lobby.png` 替换“联机大厅”文字标题。
- 地图：
  - `bg_map.png` 替换地图背景。
  - `title_adventure_map.png` 替换“ADVENTURE MAP”文字标题。
  - 新增 `btn_character_status.png` 按钮，点击可显示/隐藏当前角色状态文字。
  - `btn_back.png` 替换右下角返回按钮。
- 战斗：
  - `btn_draw_pile.png`、`btn_discard_pile.png` 替换手牌堆/弃牌堆文字按钮，数量显示在按钮下方。
  - `icon_pause.png`、`icon_back.png` 替换右上角暂停/返回文字。
  - `btn_end_turn.png` 已使用新素材。
  - 牌堆蒙版挂到场景根节点 z=10000，盖住 z=9000 的暂停层，避免暂停/返回图标压住蒙版关闭按钮。
- 休息：
  - 使用 `bg_rest.png` 作为篝火背景。
  - `title_rest.png`、`title_rest_hint.png` 替换标题和提示。
  - `btn_rest_heal.png`、`btn_rest_shop.png` 替换两个选项，按高度统一到约 72 像素。
  - 弹层增加触摸拦截，防止点击穿透到地图节点。
- 商店：
  - `bg_shop.png` 替换纯色背景。
  - `title_shop.png` 替换“商店 SHOP”文字。
  - `panel_shelf.png` 作为四格货架，缩放 0.95。
  - 三张卡牌和遗物分别对齐四个货架格子的中心，避免压住格子边框。
  - `icon_gold_bag.png` 用于金币显示，`icon_coin.png` 用于商品价格。
  - `btn_leave.png` 替换“离开商店”文字按钮。
  - 遗物描述限制宽度 200 像素并居中换行，价格下移避免重叠。

## 验证

- 构建通过。
- `ctest` 20/20 通过。
- 自动点击验证：
  - 模式选择 → 地图 → 战斗，手牌堆/弃牌堆图片按钮能打开蒙版并正常关闭。
  - 地图“角色状态”按钮可切换状态文字。
  - 地图返回按钮可返回主菜单。
  - 战斗暂停图标可打开/关闭暂停面板，返回图标可触发返回。
  - 休息弹层可打开，回血和进入商店都能正常结算。
  - 商店场景可加载，离开按钮可返回地图。
- 临时日志和临时启动代码已全部移除。
