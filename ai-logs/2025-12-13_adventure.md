# 2025-12-13 · adventure · JSON 头文件路径

- 使用者：C
- 工具：DeepSeek
- 目的：修复冒险模块 4 个 cpp 的 `json.hpp` 找不到

## 提问

- `fatal error C1083: 无法打开包括文件: “json.hpp”`，但 `third_party/nlohmann_json/json.hpp` 明明存在，为什么找不到？
- 应该改 include 还是改 CMake 的包含路径？

## 产出

- `ContentDatabase.cpp`、`MapManager.cpp`、`RelicManager.cpp`、`RunManager.cpp`
- 统一改为 `#include <nlohmann_json/json.hpp>`

## 人工修改

- 保留 `third_party` 作为包含根目录，不改 CMake
- 改完跑 `check_sources.ps1`，4 个文件不再报 C1083

## 我理解的关键点

- `-I third_party` 意味着 `#include "nlohmann_json/json.hpp"` 才对，`#include "json.hpp"` 会去 `third_party/json.hpp` 找
- 第三方库放在 `third_party/` 下，团队代码不直接复制头文件
