# 2026-12-13 · 集成 · 真实牌堆端到端与 CMake 测试目标

- 使用者：A
- 工具：DeepSeek
- 目的：让 `battle_flow_test` 从测试替身切到 B 的真实牌堆，并在 VS 里能直接跑测试

## 提问

- 端到端测试原来用 `tests/stubs_cards.cpp`，B 的真实实现已经进仓库，怎么切换？
- VS 里 `Ctrl+Shift+B` 只编库，怎么让测试目标也能一键编译运行？
- 切换后报 `LNK1104`、`加载 cards.json 失败`、`C7525` 分别是什么原因？

## 产出

- `CMakeLists.txt`：新增 `battle_test`、`battle_flow_test` 目标，`enable_testing()`、`add_test`
- `tests/battle_flow_test.cpp`：改为加载 `Resources/data/cards.json`
- `tools/run_battle_flow_test.ps1`：源文件换成 B 的 4 个真实 `.cpp`，运行前 `Push-Location $root`

## 人工修改

- 把 `cards.LoadFromJson("", nullptr)` 改成带错误检查的真实路径
- 脚本里补 `Push-Location $root`，否则相对路径 `Resources/data/cards.json` 找不到
- 把 `CMAKE_CXX_STANDARD 17` 和 `/utf-8` 移到所有 `add_executable` 之前

## 我理解的关键点

- `CMAKE_CXX_STANDARD` 只对之后创建的目标生效，顺序错了测试目标就是 C++14
- 端到端测试跑真实牌堆时，工作目录必须是仓库根目录
- 静态库 `game_logic` 只编译不链接，能先暴露语法错，不会掩盖 `LNK2019`
