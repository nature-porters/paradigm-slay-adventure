# 17 · 接入 Cocos2d-x：从能编译到能运行

> 前提：`tools\check_sources.ps1` 已经能输出 `[OK]`。
> 目标：先让 Cocos 模板跑起来，再把我们的代码合进去，最后写一个能调用逻辑的场景。
>
> **分四步，每步都能单独验证。不要跳步。**

---

## 0. 先理解"链接"是哪两件事

| 层面 | 做什么 | 失败表现 |
| --- | --- | --- |
| **编译/链接** | 把我们的 `.cpp` 加进 Cocos 工程，和引擎一起编译成 exe | `LNK2019 无法解析的外部符号` |
| **代码调用** | 场景里 `#include` 我们的头文件，调用 `IBattleDriver` | 头文件找不到 / 运行没反应 |

两层都通了，才算"接上"。

---

## 1. 第一步：先让 Cocos 模板跑起来

**这一步不要碰我们的代码**，目的是确认 VS + Cocos 工具链没问题。

1. 下载 Cocos2d-x 3.17.2，解压到 `D:\cocos2d-x-3.17.2`（路径不能有中文/空格）。
2. 复制模板到工作目录：

```powershell
xcopy D:\cocos2d-x-3.17.2\templates\cpp-template-default D:\game-cocos /E /I
```

3. 双击 `D:\game-cocos\proj.win32\*.sln` 打开。
4. VS 可能提示 **"是否重定向项目"**，点 **确定**（把 v142 升到 v143）。
5. 右键项目 → **设为启动项目**，按 `F5`。

**成功标准**：弹出一个窗口，显示 "Hello World" 和一个关闭按钮。

> 如果这一步就失败，先别往下走。常见原因：
> - 没装 Windows 10 SDK → VS 安装器里补上；
> - 平台选成了 x86 → 顶部工具栏改成 **x64**；
> - 路径有中文 → 换到 `D:\game-cocos`。

---

## 2. 第二步：把我们的代码合并进去

```powershell
# 把我们写的 Classes 复制进 Cocos 工程（保留模板自带的 AppDelegate 等）
xcopy D:\paradigm-slay-adventure\Classes D:\game-cocos\Classes /E /I /Y

# 资源也合并
xcopy D:\paradigm-slay-adventure\Resources D:\game-cocos\Resources /E /I /Y
```

合并后目录大概是这样：

```
D:\game-cocos\
├─ Classes\
│  ├─ AppDelegate.cpp        ← 模板自带，不动
│  ├─ HelloWorldScene.cpp    ← 模板自带，下一步改它
│  ├─ battle\  cards\  adventure\  network\  common\
│  └─ ...
├─ Resources\
│  ├─ data\ images\ ...      ← 我们的
│  └─ res\ ...               ← 模板自带的
└─ proj.win32\
   └─ game-cocos.sln
```

---

## 3. 第三步：把 `.cpp` 加进 VS 工程

模板工程只认识它自己的两个 `.cpp`，我们新加的文件必须手动加进去，否则不会编译。

1. 在 VS 的"解决方案资源管理器"里，右键项目名 → **添加 → 现有项**。
2. 定位到 `D:\game-cocos\Classes`。
3. 搜索框输入 `*.cpp`，全选，点 **添加**。
4. 再检查一遍 `Classes\battle`、`cards`、`adventure`、`network`、`common` 下的文件是否都进来了。

> 加了新文件以后要重新做这一步。VS 不会自动扫描目录。

**验证**：按 `Ctrl+Shift+B` 生成。如果报找不到头文件：

项目属性 → **C/C++ → 常规 → 附加包含目录**，确认有 `..\Classes`。
我们的头文件是 `#include "battle/Intent.h"` 这种写法，包含目录必须是 `Classes` 这一层。

---

## 4. 第四步：写一个最小场景，证明代码真的被调用

先别写完整战斗界面。改 `HelloWorldScene.cpp`，让它显示我们 `Intent::Describe()` 的结果——
这能同时证明"编译链接成功"和"代码能跑"。

```cpp
// HelloWorldScene.cpp 顶部加
#include "battle/Intent.h"

// 在 HelloWorld::init() 里，原来的 label 创建之后加：
ccg::Intent intent;
intent.kind = "attack";
intent.damage = 8;
intent.hits = 2;
intent.label = "酸液喷射";

auto* label = cocos2d::Label::createWithSystemFont(
    intent.Describe(), "Arial", 32);
label->setPosition(visibleSize.width / 2, visibleSize.height / 2 + 60);
this->addChild(label);
```

运行后窗口里应该出现：

```
攻击 8×2（酸液喷射）
```

**看到这行字，说明：**

- 我们的 `.cpp` 被编译进了 exe；
- 头文件路径正确；
- 逻辑代码和 Cocos 场景在同一个进程里跑起来了。

---

## 5. 第五步：写 BattleScene（逻辑写完后再做）

等 `BattleManager` 能跑通一场战斗，再把 `HelloWorldScene` 换成真正的战斗界面。

场景只做两件事：

```cpp
// 1. 每帧把 GameState 画出来
void BattleScene::update(float) {
  const ccg::GameState& s = driver_->state();
  hp_label_->setString(std::to_string(s.players[0].hp));
}

// 2. 把点击变成请求
void BattleScene::onEndTurn(cocos2d::Ref*) {
  driver_->SubmitEndTurn();
}
```

完整的 `BattleScene` 骨架见 `15-第一周任务书.md` 第 3.3 节。

**单机和联机共用这个场景**：

```cpp
// 单机
LocalBattleDriver driver;
driver.Start(config, relics, observer);
auto* scene = BattleScene::create(&driver);

// 联机
RoomManager room;
room.CreateRoom("昵称", &err);
auto* scene = BattleScene::create(&room);   // RoomManager 也实现 IBattleDriver
```

`BattleScene` 里没有一行 `if (单机)`，差异全在驱动实现里。

---

## 6. 常见报错

| 报错 | 原因 | 解决 |
| --- | --- | --- |
| `MSB8020 找不到 v142 生成工具` | 模板是旧工具集 | 右键项目 → 重定目标 → 选 v143 |
| `C1083 无法打开包括文件 "battle/Intent.h"` | 包含目录没加 `Classes` | 项目属性 → C/C++ → 附加包含目录 → `..\Classes` |
| `LNK2019 无法解析的外部符号` | `.cpp` 没加进工程，或函数没实现 | 添加现有项；确认对应函数已写 |
| 运行时闪退，控制台看不到日志 | 资源路径不对 | 用相对路径，资源放 `Resources\` 下 |
| 中文显示成方块 | 字体不支持中文 | 用 `Label::createWithTTF` 加载中文字体 |
| `F5` 后提示"不是有效 Win32 程序" | 平台选错 | 顶部改成 x64，重新生成 |

---

## 7. 时间安排建议

| 时间 | 做什么 | 谁 |
| --- | --- | --- |
| 第 1 周 | 只写逻辑，不碰 Cocos | 全员 |
| 第 2 周末 | 跑通 Cocos 模板（第 1 步） | D |
| 第 3 周初 | 合并 Classes、加现有项、显示 Intent（第 2–4 步） | D |
| 第 3 周中 | 写 BattleScene，接 `LocalBattleDriver` | D + A |
| 第 3 周末 | 接 `RoomManager`，联机跑通 | D + B |

**不要在第一周就接 Cocos。** 逻辑没跑通时接引擎，报错会混在一起，分不清是哪边的问题。
