# ⚔️ Paradigm Slay Adventure

> 一个用 C++17 + Cocos2d-x 3.17.2 写成的卡组构筑 Roguelike：  
> 单人爬塔，双人局域网联机，14 张卡、2 个角色、5 个敌人、6 个遗物、12 个节点，一局从选角色打到 Boss。

**开发状态：✅ 已完成（2026-12-27）**  
`run_all_checks` 8/8 通过 · CTest 20/20 通过 · Cocos Win32 构建通过

---

## 🎮 这个游戏有什么

- 🃏 **卡组构筑**：抽牌、出牌、弃牌、消耗、洗牌、奖励三选一；
- 🛡️ **两个角色**：铁壁（护盾跨回合、初始牌组偏防御）、毒刃（中毒 + 引爆、初始牌组偏进攻）；
- 👹 **5 种敌人**：史莱姆、邪教徒、矿工、熔炉哨兵、熔炉守卫；
- 🗺️ **一章 12 节点地图**：战斗、精英、休息、宝箱、事件、商店、Boss；单机和联机都支持固定/随机地图、随机事件节点和随机战斗遭遇；
- 🎒 **背包遗物**：地图背包中可装备/卸下已拥有遗物，战斗只带已装备遗物；
- 🎴 **卡牌与遗物稀有度**：common / uncommon / rare / boss，奖励和商店按权重抽取，商店价格按稀有度分档；
- 🏪 **商店与金币**：买卡、买遗物、金币结算；
- 🌐 **局域网双人联机**：创建/加入房间、准备、同步战斗、联机奖励、联机冒险；
- 💾 **存档/继续**：HP、牌组、遗物、金币、地图节点全部恢复；
- 🎵 **音乐音效**：菜单/战斗 BGM，出牌/命中/护盾/胜负音效，音量可调；
- 🧿 **战斗遗物显示**：战斗画面顶部显示当前玩家已装备的遗物图标；
- 📜 **战斗日志**：右上角图片按钮查看最近 18 条事件，按发生顺序显示；联机战斗同样可用；
- ✍️ **统一字体**：全游戏使用霞鹜文楷 Medium，界面风格统一。

---

## 🧭 核心流程

### 单人

```text
主菜单 → 开始游戏 → 单人模式 → 选角色 → 地图
  → 战斗/商店/休息/宝箱/事件 → 奖励 → 回地图
  → Boss → 结算
```

### 联机

```text
主菜单 → 开始游戏 → 联机模式 → 创建/加入局域网房间
  → 选角色 → 准备 → 房主开始 → 战斗
  → 联机奖励 → 继续推进
```

---

## 🚀 快速开始

### 环境

- Windows 10 / 11
- Visual Studio 2022（C++ 桌面开发）
- CMake 3.16+
- Cocos2d-x 3.17.2
- nlohmann/json 3.11.3（已随仓库提供）
- LXGW WenKai 字体（已随 `Resources/fonts/` 提供）

### 路径约定

- 以下路径除特别说明外，均相对于仓库根目录；
- `<仓库目录>`、`<Cocos2d-x 根目录>` 请替换成本机实际路径；
- 不要假设工程在固定盘符或固定路径；

### 构建 Cocos

```powershell
# 先进入仓库根目录（路径按本机修改）
cd <仓库目录>
$env:COCOS2DX_ROOT = "C:/path/to/cocos2d-x-3.17.2"
cmake -S . -B build_cocos -G "Visual Studio 17 2022" -A Win32 ^
  -DCOCOS2DX_ROOT="$env:COCOS2DX_ROOT"
cmake --build build_cocos --config Debug --target paradigm-slay-adventure
```

构建完成后运行生成的 `paradigm-slay-adventure.exe`；具体输出目录由 CMake/Visual Studio 生成器决定，本文不写死路径。

> 注意：Cocos 3.17.2 的 Win32 构建必须用 `-A Win32`，不要用 x64。

### 构建 Release 并启动

```powershell
cmake --build build_cocos --config Release --target paradigm-slay-adventure
```

构建完成后运行生成的 Release 版 `paradigm-slay-adventure.exe`；输出目录同样由生成器决定，本文不写死路径。

> 可执行文件旁的 `Resources/` 和 DLL 是运行必需文件，提交或换机时需要一起复制。

### 使用 Release 提交包

如果使用 GitHub Release 附件：

```text
ParadigmSlayAdventure_Win32_Release.zip
```

解压后直接运行根目录的：

```text
paradigm-slay-adventure.exe
```

运行时必须保留同目录的 `Resources/` 和 DLL；具体输出目录由构建环境决定，不在 README 中写死。

注意：

- 源码仓库不包含 `build_cocos/`，它已被 `.gitignore` 忽略；
- 构建产物目录由 CMake/Visual Studio 生成器决定，不需要提交到源码仓库；
- GitHub Release 里的 zip 已经包含 `Resources/` 和运行 DLL，不能只复制 exe；
- `Source code (zip)` 是 GitHub 自动生成的源码包，不是可执行程序包。

### 只跑逻辑层

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

### 一键检查

```powershell
powershell -ExecutionPolicy Bypass -File tools\run_all_checks.ps1
```

### 跑 CTest

```powershell
powershell -ExecutionPolicy Bypass -File tools\run_ctest.ps1
```

---

## 🌐 联机准备步骤

1. 两台电脑连接到**同一个局域网**（同一 Wi-Fi 或同一路由器），关闭 VPN/代理。
2. Windows 防火墙允许 `paradigm-slay-adventure.exe` 通过专用网络；首次启动弹窗时选择“允许访问”。
3. 两台电脑启动**同一版本**的游戏。
4. 房主：开始游戏 → 联机模式 → 创建房间 → 选择角色 → 准备。
5. 客机：开始游戏 → 联机模式 → 加入房间 → 搜索局域网房间，或输入房主 IP 和端口 → 选择角色 → 准备。
6. 双方都准备后，由房主点击开始；战斗结束后可继续联机冒险或返回大厅。
7. 如果搜索不到房间：确认两台电脑在同一网段、房主 IP 正确、防火墙已放行，再尝试 IP 直连。

---

## 🕹️ 操作

| 场景 | 操作 |
|---|---|
| 主菜单 | 开始游戏 / 继续游戏 / 设置 / 退出 |
| 模式选择 | 单人模式 / 联机模式 / 返回 |
| 角色选择 | 点击角色卡牌，选择铁壁或毒刃；可切换“地图：固定/随机” |
| 地图 | 点击可达节点进入战斗、商店、休息、宝箱或事件；事件/随机节点使用随机图标 |
| 战斗 | 点手牌，再点敌人或自己结算；点“结束回合” |
| 暂停 | 战斗内暂停 / 重新开始 / 返回地图 |
| 设置 | 拖动音乐、音效滑杆调节音量 |

---

## 🧪 测试与验收

最终结果：

```text
run_all_checks：8/8 通过
CTest：20/20 通过
Cocos Win32：构建通过并启动
```

20 项 CTest：

```text
smoke / battle_test / battle_flow_test
network_protocol_test / game_state_codec_test / room_manager_test / network_tcp_test
json_smoke_test / map_smoke / reward_smoke / event_relic_smoke / shop_smoke
content_smoke / run_smoke / network_battle_test / hp_carry_test / save_load_test
battle_event_codec_test / coop_run_test / coop_run_state_codec_test
```

更完整的验收记录见 [`docs/26-最终验收与交付.md`](docs/26-最终验收与交付.md)。

---

## 📁 项目结构

```text
Classes/
  common/     Types、Rng、接口
  battle/     战斗、回合、敌人 AI、日志
  cards/      卡牌、牌堆、卡池、角色
  adventure/  地图、奖励、遗物、事件、商店、整章流程
  network/    消息、协议、房间、局域网发现、网络管理
  scenes/     Cocos 场景：主菜单、模式选择、角色选择、地图、战斗、奖励、商店、结算
  ui/         Cocos 控件、HUD、卡牌视图、地图视图、主题
  audio/      音频管理
Resources/
  data/       卡牌、角色、敌人、遗物、遭遇、地图 JSON
  images/     按界面分类的 UI 图片
  cards/      卡图
  characters/ 角色立绘
  enemies/    敌人立绘
  maps/       地图背景与节点
  fonts/      霞鹜文楷字体
  audio/      BGM 与音效
docs/         00–27 设计、验收与交付文档
tests/        20 项单元/集成测试
tools/        编译检查、内容校验、一键测试脚本
third_party/  nlohmann/json
```

---

## 🧑‍🤝‍🧑 团队

| 姓名 | 学号 | 方向 |
|---|---|---|
| 郭颖 | 2552323 | 战斗系统与集成 |
| 田旭莹 | 2553271 | 卡牌系统与界面美术 |
| 陈诗颐 | 2551689 | 冒险、地图与界面 |
| 黎锦珊 | 2551686 | 网络与联机 |

### 工作内容

- **A（郭颖，2552323）**：负责战斗核心与战斗界面，包括 `BattleManager`、`TurnManager`、`DamageCalc`、`EnemyAI`、状态/护盾/能量/意图/日志、`BattleScene`、`BattleHud`、`BattleViewModel`、战斗日志、遗物栏和战斗反馈；负责战斗开始/结束遗物的触发与结算修复；负责单机存档/读档，包括中文路径、奖励池恢复、继续游戏、已结束存档提示；负责音频系统，包括菜单/战斗 BGM、战斗音效、音量滑杆和 AudioEngine 接入；负责 Cocos 构建、资源路径、统一字体、测试接入与最终交付收尾。
- **B（田旭莹，2553271）**：负责 `Classes/cards/` 卡牌与牌组模块，包括 14 张卡牌、2 名角色、牌堆抽/弃/洗/消耗规则、`CardView` 卡面控件和卡牌自测场景；负责 14 张卡面、2 张角色立绘以及选角/奖励/结算/战斗/地图/休息/商店等界面的素材生成、去背、裁剪与接入；完成初始牌组改为通用基础卡并按角色策略区分、专属卡战后解锁、每关手牌堆数量按敌人类型配置、牌堆查看蒙版、角色状态侧栏、主菜单与模式选择/联机大厅按钮布局等体验优化；完成相关测试、文档、接口登记与 Release 体验包打包。
- **C（陈诗颐，2551689）**：负责冒险层核心逻辑，包括 `MapManager` 地图生成与校验、`RunManager` 单机流程、`RewardManager` 战后奖励、`EventManager` 数据驱动事件、`RelicManager` 遗物、`ContentDatabase` 内容注册表、`ShopManager` 商店与金币系统；负责地图/奖励/商店/遗物界面与交互动画；负责随机地图、随机事件、随机遭遇、稀有度定价与加权抽取、背包遗物装备/卸下；负责 Cocos2d-x 环境配置、双目录同步、逻辑层冒烟测试与 CTest 接入；参与协作联机的随机地图/随机事件接入、联机测试与整局游戏测试的 bug 查找定位。
- **D（黎锦珊，2551686）**：负责 TCP 消息收发、UDP 局域网房间发现和 IP 直连，实现建房、加入、选角、准备及断线处理；将战斗系统接入双人模式，由房主统一校验操作、执行结算并同步战斗状态与动画事件；实现双人共享地图、独立选牌、跨战斗进度继承、随机地图/随机事件同步和非战斗节点同步，串联从联机大厅到首领结算的完整流程；负责联机界面和战斗暂停层，参与 Cocos 场景集成、联机测试及 Windows 发布包验证。

详细工作见 [`docs/27-全体成员详细工作.md`](docs/27-全体成员详细工作.md)。

---

## 📚 文档

- 需求与接口：[`docs/00-需求与范围.md`](docs/00-需求与范围.md)、[`docs/01-接口契约.md`](docs/01-接口契约.md)
- 模块设计：[`docs/02`](docs/02-A-战斗系统.md)–[`docs/05`](docs/05-D-网络与场景.md)
- 规则与测试：[`docs/09`](docs/09-规则裁决.md)、[`docs/10`](docs/10-测试计划.md)
- 素材与来源：[`docs/08`](docs/08-素材清单与来源.md)、[`docs/24`](docs/24-素材命名与存放.md)
- 排期与计划：[`docs/07`](docs/07-排期与协作.md)、[`docs/23`](docs/23-第二周计划.md)、[`docs/25`](docs/25-第三周任务.md)
- 最终验收：[`docs/26`](docs/26-最终验收与交付.md)
- 成员工作：[`docs/27`](docs/27-全体成员详细工作.md)
- AI 使用记录：[`docs/12`](docs/12-AI使用记录.md)、[`ai-logs/`](ai-logs/)

---

## ⚠️ 已知限制

- 联机仅支持局域网，不再使用中继服务器；
- 卡牌固定 14 张，不再新增；
- 存档只针对单人模式，联机使用房间同步；
- 没有断线重连；断线只做提示和返回主菜单；
- 输入框 `EditBox` 通过启动时注册的进程私有字体使用霞鹜文楷，注册失败会回退系统字体。

---

## 🙏 参考与致谢

- [Cocos2d-x 3.17.2](https://www.cocos.com/)：游戏引擎；
- [nlohmann/json](https://github.com/nlohmann/json)：JSON 解析，MIT；
- [LXGW WenKai](https://github.com/lxgw/LxgwWenKai)：界面字体，SIL OFL 1.1；
- 课程项目中的美术素材由团队使用 AI 工具辅助生成、去背与整理；
- 音频由团队本地合成；
- 感谢所有参与设计、编码、测试和验收的同学。

---

<p align="center">
  <b>⚔️ 祝你在尖塔里爬得开心，别忘了存档。</b>
</p>
