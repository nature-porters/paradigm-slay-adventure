# 2026-12-14 · cocos · Cocos 空工程搭建与编译验证

- 使用者：D（黎锦珊）
- 工具：ChatGPT
- 目的：完成 Cocos2d-x 3.17.2 空工程搭建，使项目能够在 Windows 环境下编译并独立启动。
- 记录说明：根据实际开发对话及操作过程整理，提问部分为关键需求摘要。

## 提问

- 如何在 Windows 环境下安装并配置 Visual Studio 2022、Git 和 Cocos2d-x 3.17.2？
- 如何将已有 GitHub 项目同步到 Windows 本地？
- 如何验证 Cocos2d-x 引擎能够正常编译和运行？
- 如何在现有项目中添加最小 AppDelegate 和程序入口，实现空场景启动？
- 如何修改 CMakeLists.txt，使项目支持 Cocos2d-x，同时保留原有不依赖引擎的逻辑层测试？
- 如何在 Visual Studio 2022 中配置 x86-Debug 编译环境？
- 如何通过 Visual Studio 2022 的 Git 功能完成暂存、提交及推送？

## 产出

- `Classes/app/AppDelegate.h`：声明应用程序生命周期相关接口。
- `Classes/app/AppDelegate.cpp`：初始化 Cocos2d-x 引擎、创建游戏窗口并启动空场景。
- `Classes/app/main.cpp`：Windows 应用程序入口。
- `CMakeLists.txt`：新增 Cocos2d-x 游戏构建目标，配置引擎依赖、资源复制及动态链接库复制。
- `CMakeSettings.json`：本地 Visual Studio 2022 编译配置，不提交至远程仓库。
- `paradigm-slay-adventure.exe`：能够独立启动空场景的 Windows 可执行程序。

## 人工修改

- 实际安装 Visual Studio 2022、C++ 桌面开发组件及 Git。
- 下载并解压 Cocos2d-x 3.17.2 至 D 盘指定目录。
- 完成 GitHub 身份验证及 develop 分支同步。
- 编译运行 Cocos2d-x 官方 HelloCpp 示例，验证引擎环境。
- 按照项目现有目录结构创建 app 文件夹及相关源文件。
- 根据实际 CMake 报错调整编译配置，移除重复的 -A Win32 参数。
- 分别验证 x86-Debug 游戏程序及 x64-Debug 原有测试程序。
- 检查生成目录中的 exe、DLL 和 Resources 文件夹，并双击 exe 验证独立启动。
- 通过 Visual Studio 2022 检查代码差异，选择性暂存四个项目文件，避免提交包含本地绝对路径的配置文件。

## 我理解的关键点

- AppDelegate 负责应用程序初始化及生命周期管理，Director 负责场景运行。
- 空场景能够正常显示黑色窗口，说明引擎初始化及基本渲染流程能够正常运行。
- COCOS2DX_ROOT 用于指定本地引擎路径，不需要将整个 Cocos2d-x 引擎上传至 GitHub。
- Cocos2d-x 游戏入口文件需要与原有逻辑层静态库分离，避免原有测试程序产生额外的引擎依赖。
- 当前 Cocos2d-x 构建采用 x86 配置，原有逻辑测试仍可使用 x64 配置。
- 可执行程序运行时需要对应的 DLL，资源文件也需要复制到相应目录。
- Git 暂存、提交和推送是三个不同的操作，只有推送成功后，远程仓库才会收到本地提交。

## 测试结果

- Cocos2d-x 官方 HelloCpp 示例：运行成功。
- 项目 CMake 配置：生成成功。
- 项目 Windows exe：编译成功。
- Visual Studio 2022 启动空场景：成功。
- 文件资源管理器双击 exe 启动空场景：成功。
- 原有 smoke 测试：4/4 通过，退出代码为 0。
- 网络协议回归测试：14 项通过，0 项失败。
- Git 提交：f66c1d96。
- 远程 develop 分支：推送成功。

## 当前限制

- 当前仅完成 Cocos2d-x 空工程及启动入口，尚未实现正式游戏界面。
- 主菜单、房间场景、战斗场景及网络与 UI 的绑定将在后续任务中完成。
- 当前游戏入口仅支持 Windows，尚未验证其他平台的游戏构建。
- 尚未在其他组员电脑上验证独立构建及运行情况。
- smoke 测试存在控制台中文显示乱码，但测试本身正常通过。