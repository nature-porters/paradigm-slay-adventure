# ⚔️ Paradigm Slay Adventure

> 一个用 C++17 + Cocos2d-x 3.17.2 写成的卡组构筑 Roguelike：  
> 单人爬塔，双人局域网联机，14 张卡、2 个角色、5 个敌人、6 个遗物、12 个节点，一局从选角色打到 Boss。

**开发状态：✅ 已完成（2026-12-26）**  
`run_all_checks` 8/8 通过 · CTest 20/20 通过 · Cocos Win32 构建通过

---

## 🎮 这个游戏有什么

- 🃏 **卡组构筑**：抽牌、出牌、弃牌、消耗、洗牌、奖励三选一；
- 🛡️ **两个角色**：铁壁（护盾跨回合）、毒刃（中毒 + 引爆）；
- 👹 **5 种敌人**：史莱姆、邪教徒、矿工、熔炉哨兵、熔炉守卫；
- 🗺️ **一章 12 节点地图**：战斗、精英、休息、宝箱、事件、商店、Boss；
- 🏪 **商店与金币**：买卡、买遗物、金币结算；
- 🌐 **局域网双人联机**：创建/加入房间、准备、同步战斗、联机奖励、联机冒险；
- 💾 **存档/继续**：HP、牌组、遗物、金币、地图节点全部恢复；
- 🎵 **音乐音效**：菜单/战斗 BGM，出牌/命中/护盾/胜负音效，音量可调；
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

### 构建 Cocos

```powershell
cd D:\paradigm-slay-adventure
cmake -S . -B build_cocos -G "Visual Studio 17 2022" -A Win32 ^
  -DCOCOS2DX_ROOT=D:/cocos2d-x-3.17.2
cmake --build build_cocos --config Debug --target paradigm-slay-adventure
```

可执行文件：

```text
D:\paradigm-slay-adventure\build_cocos\bin\paradigm-slay-adventure\Debug\paradigm-slay-adventure.exe
```

> 注意：Cocos 3.17.2 的 Win32 构建必须用 `-A Win32`，不要用 x64。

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

## 🕹️ 操作

| 场景 | 操作 |
|---|---|
| 主菜单 | 开始游戏 / 继续游戏 / 设置 / 退出 |
| 模式选择 | 单人模式 / 联机模式 / 返回 |
| 角色选择 | 点击角色卡牌，选择铁壁或毒刃 |
| 地图 | 点击可达节点进入战斗、商店、休息、宝箱或事件 |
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
docs/         00–26 设计、计划、验收与交付文档
tests/        20 项单元/集成测试
tools/        编译检查、内容校验、一键测试脚本
third_party/  nlohmann/json
```

---

## 🧑‍🤝‍🧑 团队

| 姓名 | 学号 | 分工 |
|---|---|---|
| 郭颖 | 2552323 | 战斗核心、存档、音频、集成 |
| 田旭莹 | 2553271 | 卡牌、牌组、遗物 |
| 陈诗颐 | 2551689 | 冒险流程、地图、奖励、商店 |
| 黎锦珊 | 2551686 | 网络、联机、场景 |

---

## 📚 文档

- 需求与接口：[`docs/00-需求与范围.md`](docs/00-需求与范围.md)、[`docs/01-接口契约.md`](docs/01-接口契约.md)
- 模块设计：[`docs/02`](docs/02-A-战斗系统.md)–[`docs/05`](docs/05-D-网络与场景.md)
- 规则与测试：[`docs/09`](docs/09-规则裁决.md)、[`docs/10`](docs/10-测试计划.md)
- 素材与来源：[`docs/08`](docs/08-素材清单与来源.md)、[`docs/24`](docs/24-素材命名与存放.md)
- 排期与计划：[`docs/07`](docs/07-排期与协作.md)、[`docs/23`](docs/23-第二周计划.md)、[`docs/25`](docs/25-第三周任务.md)
- 最终验收：[`docs/26`](docs/26-最终验收与交付.md)
- AI 使用记录：[`docs/12`](docs/12-AI使用记录.md)、[`ai-logs/`](ai-logs/)

---

## ⚠️ 已知限制

- 联机仅支持局域网，不再使用中继服务器；
- 卡牌固定 14 张，不再新增；
- 存档只针对单人模式，联机使用房间同步；
- 字体为霞鹜文楷 Medium，OFL 许可文本仍需随包补入 `Resources/fonts/`；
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
