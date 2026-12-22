# 2026-12-21 · save/audio/battle · 存档、音乐音效与战斗反馈

- 使用者：A
- 工具：DeepSeek、Python（音频合成）
- 目的：完善存档/读档，加入菜单/战斗音乐和战斗音效，并给战斗加受击飘字、震屏和出牌数反馈。

## 提问

- “继续游戏”后奖励三选一/宝箱为什么是空的？
- 读档后地图、HP、牌组、遗物怎么校验？
- Cocos 3.17 的 `SimpleAudioEngine` 怎么播放循环 BGM 和音效？
- 战斗怎么在不改数值的前提下更有反馈感？

## 产出

- `Classes/adventure/RunManager.cpp`
  - 存档增加 `version` 字段；
  - `Load` 校验角色、修正 HP 范围；
  - 读档后恢复 `RewardManager` 的卡池/遗物池和 `EventManager` 的遗物池。
- `tests/save_load_test.cpp`
  - 覆盖进度/HP/牌组/遗物恢复；
  - 覆盖读档后奖励卡池、遗物池非空；
  - 覆盖损坏档和不存在档。
- `Classes/audio/AudioManager.h/.cpp`
  - 菜单/战斗 BGM 循环；
  - 出牌、命中、护盾、胜利、失败音效；
  - 音乐/音效开关写入 `UserDefault`。
- `Resources/audio/bgm/menu.wav`、`battle.wav`
- `Resources/audio/sfx/card.wav`、`hit.wav`、`block.wav`、`victory.wav`、`defeat.wav`
- 场景接入：
  - 主菜单/模式选择/角色选择/地图/奖励/大厅/加入 → 菜单音乐；
  - 战斗 → 战斗音乐 + 事件音效；
  - 结算 → 停止音乐；
  - 设置 → 音乐/音效开关。
- `Classes/scenes/BattleScene.cpp`
  - 受击飘字；
  - 受击震屏；
  - 本回合出牌数；
  - 胜利/失败音效。
- `docs/08-素材清单与来源.md`：登记音频为本地合成。

## 人工修改

- 音频用 Python `wave` 本地合成，避免第三方版权问题。
- 战斗反馈只做表现层，不改伤害/能量/卡牌数值，避免影响现有测试。
- 存档测试用真实 `characters.json` / `cards.json`，不依赖测试桩。
- 音乐/音效开关用 `UserDefault` 持久化。

## 我理解的关键点

- 读档不只是恢复 `RunState`，还要恢复内容池；否则继续游戏后奖励会是空的。
- 音频资源缺失时应静默跳过，不能因为缺文件崩溃。
- 战斗反馈优先做“看得见、听得到”的受击/出牌/胜负，不轻易改数值平衡。
- `SimpleAudioEngine` 的 BGM 需要循环参数，切场景时要避免重复从头播放。

## 验证

- `run_all_checks`：8/8 通过。
- CTest：16/16 通过（新增 `save_load_test`）。
- `cmake --build build_cocos --config Debug --target paradigm-slay-adventure`：exit 0。
- 启动游戏正常，窗口标题 `Paradigm Slay Adventure`。
