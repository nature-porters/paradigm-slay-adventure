# 2026-12-24 · cocos/ui · Cocos 构建、字体统一与设置页音量滑杆

- 记录时间：2026-12-24 16:20
- 使用者：A
- 工具：DeepSeek
- 目的：确认 Cocos Win32 构建，统一界面字体，修复设置页音量滑杆的显示和交互。

## 提问

- Cocos 3.17.2 的 Win32 构建为什么必须用 `-A Win32`？
- `Label::createWithSystemFont` 换自定义 TTF 字体应该怎么改？
- 设置页音量滑杆为什么拖动没反应，滑块为什么偏左？
- `LayerColor` 的锚点为什么会影响滑杆轨道位置？

## 产出

- `Classes/ui/UiTheme.h`
  - 统一 `kFontFile`、字号和颜色；
  - `CreateLabel` / `CreateBattleLabel` 使用 `Label::createWithTTF`。
- `Classes/scenes/MainMenuScene.cpp`
  - 设置页音乐/音效滑杆；
  - 音量百分比实时显示；
  - 修正滑杆轨道与滑块坐标系。
- `Classes/audio/AudioManager.h/.cpp`
  - `AudioEngine` 替换 `SimpleAudioEngine`；
  - 音量滑杆实时调用 `SetMusicVolume` / `SetSfxVolume`；
  - `UserDefault` 持久化。
- `Classes/app/AppDelegate.cpp`
  - 注册进程私有字体，供 `EditBox` 使用；
  - 启动时加载数据库并进入主菜单。
- `CMakeLists.txt`
  - 复制 OpenAL/MP3/OGG 运行时 DLL；
  - 游戏目标强制 C++17。
- `Resources/fonts/LXGWWenKai-Regular.ttf`、`LXGWWenKai-Medium.ttf`
  - 接入霞鹜文楷字体。

## 人工修改

- 统一使用 `Label::createWithTTF`，不再依赖系统字体。
- 设置页滑杆改为显式 `LayerColor` 锚点/位置，避免轨道偏左。
- 音效/音乐音量用 `AudioEngine::setVolume` 实时生效。
- 音频依赖 DLL 由 CMake POST_BUILD 自动复制，避免启动 `0xC0000135`。

## 我理解的关键点

- `createWithSystemFont` 只能使用系统安装字体；自定义 TTF 必须走 `createWithTTF`。
- Cocos 的 `LayerColor` 默认忽略锚点，滑杆轨道和滑块必须统一使用 `0..320` 的局部坐标。
- 音频音量接口在 Windows 的 `SimpleAudioEngine` 上是空实现，必须用 `AudioEngine`。
- 构建链分两条：逻辑测试不需要 Cocos；游戏目标需要 `COCOS2DX_ROOT` 且用 Win32。

## 验证

- `cmake --build build_cocos --config Debug --target paradigm-slay-adventure`：exit 0。
- 设置页音乐/音效滑杆可拖动，百分比同步更新。
- 游戏窗口 `Paradigm Slay Adventure` 可正常启动。
- 交付包中的字体、DLL 和资源同步完成。
