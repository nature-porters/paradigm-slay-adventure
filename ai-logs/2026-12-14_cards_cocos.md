# 2026-12-14 · cards · 卡牌系统接入 Cocos

- 使用者：B
- 工具：DeepSeek
- 目的：把第一周期的逻辑层真正接进 Cocos2d-x，补上缺失的 `CardView`，并做一个能看见卡牌的自测场景

## 提问

- VS 2026 + CMake 4.3 下怎么把 cocos2d-x 3.17.2 配成能跑的 Windows 工程？
- `game_logic` 静态库为什么编不过，报 `C1083 无法打开包括文件 cocos2d.h`？
- exe 目标为什么报 `C7525 内联变量至少需要 /std:c++17`，逻辑库却没事？
- `FileUtils::isFileExist` 说文件存在，`CardManager::LoadFromJson` 却失败，为什么？
- `captureScreen` 调用成功但文件没落盘，是怎么回事？

## 产出

- `Classes/ui/CardView.h/.cpp`（新增）：卡面显示、费用/名称/描述/类型色、选中上浮、
  不可打出置灰但仍可点、`PlayToCenter` 打出动画、`SetFrameTexture`/`SetArtTexture` 贴图接口。
- `Classes/ui/CardDemoScene.h/.cpp`（新增）：卡牌自测场景，演示加载 `cards.json`/
  `characters.json`、起手抽 5 张、点牌出牌、能量不足拒绝、结束回合弃牌重抽。
- `CMakeLists.txt`：
  - `ui/` 从 `game_logic` 摘出（它 `#include "cocos2d.h"`），单独编进 exe；
  - exe 链接 `game_logic`，把四个模块的逻辑层都带进可执行文件；
  - exe 目标显式 `CXX_STANDARD 17`；
  - exe 的调试工作目录设为仓库根，便于 `FileUtils` 找 `Resources/`。
- `Classes/app/AppDelegate.cpp`：临时把启动场景换成 `CardDemoScene`，原空场景代码
  以注释形式保留（**这是 D 的文件，D 的 BattleScene 就绪后要换回去**）。

## 人工修改

- 待 B 复核：卡面尺寸 116×164、配色、类型色、按钮文案是否符合预期。
- 待 B 决策：自测场景保留还是删（建议留到 BattleScene 接完）。
- 待 B 与 D 协调：`AppDelegate` 里那一行入口什么时候换回 `BattleScene`。

## 我理解的关键点

- **逻辑层不许 include 引擎头**：`cards/` `battle/` `adventure/` `network/` 要能编进
  不依赖 Cocos 的 `game_logic`；只有 `ui/` 和 `app/` 碰 `cocos2d.h`。
- **C++ 标准会被压回 11**：cocos 的 `CocosBuildSet` 会改当前作用域的 `CMAKE_CXX_STANDARD`，
  而 `common/Types.h` 用了 C++17 的 `inline constexpr`，所以 exe 目标必须显式写 17。
- **资源路径有两套语义**：`FileUtils::isFileExist` 会自动补 `Resources/` 前缀，
  `std::ifstream` 不会。跨层传路径时先用 `fullPathForFilename` 解析成绝对路径再交给加载器，
  否则会出现"文件存在但加载失败"。
- **`captureScreen` 写到 `getWritablePath()`**（Windows 下是 `%LOCALAPPDATA%\应用名\`），
  目录不存在就静默失败，必须先 `createDirectory`。

## 验证结果

- 构建：`cmake --build out\build\win32-Debug --config Debug` 全部目标通过。
- 测试：`ctest` 7/7 通过（smoke / battle_test / battle_flow_test / 4 个网络测试）。
- 运行（Win32 Debug，x64 逻辑库不受影响）：
  - 启动日志：`card_defs=14 characters=2`，起手 `hand=5 draw=5`，`card_views=5`；
  - 点第 1 张：`hand=4 discard=1 energy=2`（打击，1 费）；
  - 再点：`hand=3 discard=2 energy=1`；
  - 结束回合：`hand=5 draw=0 discard=5 energy=3`（弃 2 张手牌后从抽牌堆抽满 5 张）。
- **未验证**：画面观感（颜色/间距/中文是否清晰）。需要人眼看窗口确认。
