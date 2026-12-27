# AI 对话日志 — 2026-12-22

> 项目：`paradigm-slay-adventure`（《杀戮尖塔》课程项目，C 部分：冒险与地图 / 奖励 / 商店）
> 本次会话主要完成：① 休息节点「删牌」替换为「进入商店」，新增商店系统（3 卡 + 1 遗物，金币购买）；② 引入金币系统（开局 + 战斗掉落 + 存档）；③ 宝箱节点与「离 Boss 最近的精英」对调，平衡线路难度；④ 商店遗物补上效果注释。

---

## 一、背景与目标

上一版休息节点只有「回血 / 删牌」二选一。用户认为「删牌」有些多余，要求去掉，改成「进入商店」：每次进入商店随机刷新商品，从卡牌和遗物中抽取，共 **3 张卡 + 1 件遗物** 可供购买。

商店要「购买」就离不开货币，而项目此前完全没有金币概念。经与用户确认，采用 **「金币 + 战斗掉落」** 方案（最接近《杀戮尖塔》原版）：开局给金币、战斗胜利按节点掉落、商店扣金币购买。

随后用户又提了两个小需求：把宝箱节点和离 Boss 最近的精英节点对调（平衡线路难度）、给商店里的遗物补上效果注释。

---

## 二、商店系统（休息节点进入）

### 2.1 ShopManager（逻辑层，新增 `adventure/ShopManager.h/.cpp`）

照搬 `RewardManager` 的「外部注入候选池」模式，避免冒险模块反向依赖 `CardManager` / `RelicManager`：

- `SetCardPool / SetRelicPool`：开局由 `RunManager` 注入；
- `RollStock(run)`：卡牌洗牌取前 `kShopCardCount` 张（不重复），遗物排除已拥有后取 `kShopRelicCount` 件；
- `BuyCard / BuyRelic`：金币足够才扣钱并写回 `RunState`，失败返回 false（金币不足 / 空 id / 遗物已拥有）。

**随机性**沿用项目惯例：`Rng(run.seed + run.floor)`，同种子同节点商品一致，便于测试与演示。因为每个节点 floor 唯一，不同休息节点自然刷出不同商品。

### 2.2 RunManager 透传 + 金币字段

`RunManager` 加三个透传方法 `RollShopStock / BuyShopCard / BuyShopRelic`，并给 `RunState` 加 `gold` 字段：

- `StartNewRun`：`gold = kStartingGold`，同时给 `shop_` 注入卡池/遗物池；
- `ApplyBattleResult`：胜利时按节点类型掉金币（普通 / 精英 / Boss）；
- `Save / Load`：写入/读回 `gold`。

**顺手修了一个隐藏 bug**：`Load` 原来只恢复 `content_` 和 `map_`，从不恢复 `rewards_ / events_` 的候选池——意味着「继续游戏」后再打胜仗、开宝箱都会抽空。本次补上 Load 里的池子恢复（卡池按角色、遗物池重读 `relics.json`），商店池也一并恢复。

### 2.3 ShopScene + ShopView（UI）

- **`scenes/ShopScene`**：`init` 里 `RollShopStock()` 刷新商品；买卡/买遗物成功就从本地待售列表移除该商品并 `SaveRun + Refresh`；金币不足弹 `MessageBox`；「离开商店」`SaveRun + GoTo(kMap)`。
- **`ui/ShopView`**：金币 + 三张卡（复用 `CardView`，点卡面买）+ 一件遗物（`MenuItemImage` 图标可点，缺图退回文字按钮）+ 「离开商店」按钮，整体水平居中排一行。

### 2.4 常量集中

所有数值集中到 `Types.h`（`kStartingGold=100`、`kBattleGoldReward=10`、`kEliteGoldReward=25`、`kBossGoldReward=50`、`kShopCardCount=3`、`kShopRelicCount=1`、`kShopCardPrice=30`、`kShopRelicPrice=100`），要调平衡只改一处。

---

## 三、MapScene 接入

- `ShowRestChoice` 现在只有 **回血 / 进入商店** 两个选项，删掉 `ShowRestCardPicker`；
- 「进入商店」回调 `OpenShop()`：先 `SaveRun`（落盘进入休息节点的进度）再 `SceneManager::GoTo(kShop)`；
- 状态栏加一行 `Gold`，回地图即可看到当前金币。

> 说明：逻辑层的 `RestRemoveCard / RewardManager::RemoveCard / EventManager::ResolveRest(1)` 仍保留没删——`run_smoke` 和 `event_relic_smoke` 还在测它们，删了会破坏测试。仅 UI 层不再提供删牌入口。

---

## 四、金币系统数值

| 项目 | 数值 |
|---|---|
| 开局金币 | 100 |
| 普通战斗掉落 | 10 |
| 精英战斗掉落 | 25 |
| Boss 掉落 | 50 |
| 商店卡牌单价 | 30 |
| 商店遗物单价 | 100 |

---

## 五、地图节点对调（平衡线路难度）

`chapter1.json` 里 Boss 是第 6 行的 `id:11`。离 Boss 最近的精英是第 4 行的 `id:7`（精英「颚虫」jaw_worm），宝箱是同行的 `id:8`，两者对调：

| 节点 | 原类型 | 现在 |
|---|---|---|
| `id:7`（从精英「大块头地精」进入） | elite jaw_worm | **treasure** |
| `id:8`（从休息进入） | treasure | **elite** jaw_worm |

**效果**：之前精英路线是「精英→再打一个精英」的双精英连战、休息路线白拿宝箱；现在精英路线打完精英能拿宝箱回血奖励，休息路线则要过一只精英，两条线都变成「一个精英 + 一个奖励/挑战」，难度拉平。边和校验未动，`map_smoke` 通过（0 失败）。

---

## 六、商店遗物效果注释

`ShopScene` 之前已把遗物 `text` 传进 `ShopRelicEntry`，但 `ShopView` 只画了图标 + 名字 + 价格，没画描述。本次在名字下方、价格上方补一行 18 号浅色效果文字（`relic->text`），描述为空时自动不显示。布局：图标 → 名称 → 效果注释 → 价格。

---

## 七、双目录同步与构建

仓库（`paradigm-slay-adventure`）与 Desktop 工程（`Slay-adventure`）两份代码保持同步：本次把改动文件复制到 Desktop，并在 `proj.win32` 增量构建成功（`Slay-adventure.exe` 正常链接）。

**关键发现：新增 .cpp 文件需要构建两遍。** Desktop 的 CMakeLists 用 `file(GLOB_RECURSE ... CONFIGURE_DEPENDS)` 收集场景/UI 源文件，新增 `ShopScene.cpp / ShopView.cpp` 时，第一次 `cmake --build` 会在构建中途重新生成 `.vcxproj`，但本次 MSBuild 仍按旧清单编译，导致 `LNK2001: ShopScene::init 无法解析`；再跑一次构建即可正常编译。以后新增源文件记得**构建两遍**。

---

## 八、文件变更清单

**C 名下（核心）**：

- `Classes/adventure/ShopManager.h/.cpp`（新增）— 商店刷新 + 购买结算
- `Classes/adventure/RunManager.h/.cpp` — 金币字段 + 商店透传 + 掉金币 + Load 恢复池子
- `Classes/scenes/ShopScene.h/.cpp`（新增）— 商店场景
- `Classes/ui/ShopView.h/.cpp`（新增）— 商店界面（含遗物效果注释）
- `Classes/scenes/MapScene.h/.cpp` — 休息「进入商店」+ 状态栏金币 + 删牌 UI 移除
- `Resources/data/maps/chapter1.json` — 宝箱 ↔ 精英对调
- `tests/shop_smoke.cpp`（新增）— ShopManager 冒烟测试
- `CMakeLists.txt` — 注册 `shop_smoke` 测试目标

**跨归属（需确认）**：

- `Classes/common/Types.h`（A）— 加金币/商店常量
- `Classes/scenes/SceneManager.h`（D）— 加 `SceneId::kShop`
- `Classes/app/AppDelegate.cpp`（D）— 注册 `kShop` 场景（仓库 + Desktop 扁平版）

---

## 九、待办事项

1. **删牌逻辑残留**：`RestRemoveCard / RemoveCard / ResolveRest(1)` 逻辑层仍保留（测试依赖），UI 已不提供入口，可择机与测试一并清理。
2. **商店价格统一价**：目前卡 30 / 遗物 100 写死，若想按卡牌费用/稀有度差异化定价，需给 `cards.json` 加字段并扩展 `ShopManager`。
3. **商店背景素材**：当前是纯色深底 + 文字标题「商店 SHOP」，可补一张 `images/shop/bg_shop.png` 等素材。
4. **随机刷新策略**：`RollStock` 用 `seed+floor` 确定性随机（同种子同节点一致）；若要「每次进入都真随机、不复现」，可换成真实随机源（如取时间做种子）。
5. **Boss 掉落金币意义有限**：Boss 胜利即通关、之后没有商店，`kBossGoldReward=50` 实际用不上，数值可后续调整或留给多章。
6. **仓库 exe 与 Desktop 双目录同步**：本次已同步并重编 Desktop；仓库若要最新可执行文件需再跑一次构建脚本。

---

*本日志由 AI 整理，记录了 12-22 会话中 AI 协助完成的主要工作、关键决策与问题排查过程。*
