# paradigm-slay-adventure

《程序设计范式》期末课程项目：参考《杀戮尖塔》的卡组构筑冒险游戏。
C++17 + Cocos2d-x 3.17.2，支持单机一章与双人局域网合作战斗。

## 1. 项目成员

| 姓名 | 学号 | 分工 |
|---|---|---|
| 郭颖 | 2552323 | 战斗核心与集成 |
| 田旭莹 | 2553271 | 卡牌与遗物系统 |
| 陈诗颐 | 2551689 | 冒险流程与界面 |
| 黎锦珊 | 2551686 | 网络与场景 |

## 2. 开发环境

- Windows 10 / Windows 11
- Visual Studio 2022（使用 C++ 的桌面开发）
- CMake 3.16+
- Cocos2d-x 3.17.2（第三周接入）
- Git

## 3. 目录结构

```
Classes/
  common/    Types、Rng、接口
  battle/    战斗、回合、敌人 AI、日志
  cards/     卡牌、牌堆、卡池、角色
  adventure/ 地图、奖励、遗物、事件、整章流程
  network/   消息、协议、房间、网络管理
  scenes/    Cocos 场景（第三周）
  ui/        Cocos 控件（第三周）
Resources/
  data/      卡牌、角色、敌人、遗物、遭遇、地图 JSON
  images/ cards/ characters/ enemies/ maps/ fonts/ audio/
docs/        00–23 设计与计划文档
tests/       单元测试与端到端测试
tools/       编译检查、内容校验、一键测试脚本
third_party/ nlohmann/json 3.11.3
```

## 4. 编译与测试

### 4.1 只编译逻辑层（不需要 Cocos）

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

### 4.2 一键检查

```powershell
powershell -ExecutionPolicy Bypass -File tools\run_all_checks.ps1
```

覆盖：源码编码、头文件编译、源文件编译、冒烟测试、战斗单测、端到端战斗、全部单元测试、JSON 内容校验。

### 4.3 在 Visual Studio 里跑

1. 文件 → 打开 → 文件夹 → 选择仓库根目录；
2. 等 CMake 生成完成；
3. 启动项选 `battle_flow_test.exe` 或 `run_smoke.exe`；
4. `Ctrl+F5` 运行。

## 5. 游戏操作

待 Cocos 界面完成后补：开始游戏、出牌、结束回合、选择路线、创建/加入房间。

## 6. 资源与第三方

- nlohmann/json 3.11.3，MIT，`third_party/nlohmann_json/json.hpp`
- 美术与音频来源见 `docs/08-素材清单与来源.md`
- 参考项目与致谢见 `docs/18-参考与致谢.md`

## 7. 文档索引

- 需求与接口：`docs/00`、`docs/01`
- 模块设计：`docs/02`–`docs/05`
- 规则与测试：`docs/09`、`docs/10`
- 排期与计划：`docs/07`、`docs/15`、`docs/23`
- 验收：`docs/06`、`docs/22`
- AI 记录：`docs/12`、`ai-logs/`

## 8. AI 使用说明

AI 参与的模块、对话记录与人工修改见 `docs/12-AI使用记录.md` 和 `ai-logs/`。