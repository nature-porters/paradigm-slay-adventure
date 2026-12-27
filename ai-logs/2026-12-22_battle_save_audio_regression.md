# 2026-12-22 · battle/save/audio · 战斗 HP 继承、存档与音量回归

- 记录时间：2026-12-22 21:40
- 使用者：A
- 工具：DeepSeek、Python（音频/数据检查）
- 目的：回归跨战斗 HP 继承、存档恢复和音频/战斗反馈，确认单人流程稳定。

## 提问

- 为什么每场战斗开始时 HP 会回满？`PlayerSetup` 里怎么传当前 HP？
- 读档后奖励三选一和宝箱为什么是空的？
- 菜单/战斗音乐和音效怎么统一管理，音量怎么持久化？
- 无效出牌为什么没有提示，怎么保证拒绝操作不改能量和手牌？

## 产出

- `Classes/battle/BattleManager.h/.cpp`
  - `PlayerSetup.hp` 传入当前 HP；`StartBattle` 按 `PlayerSetup.hp` 初始化玩家；
  - `ValidatePlay` 校验回合、手牌归属、能量和目标；
  - `Emit` 事件和 `PublishState` 快照分离。
- `Classes/battle/Player.h/.cpp`
  - `SetHp` 夹取到 `[0, max_hp]`；
  - `TakeDamage` 支持 `bypass_block`，中毒走穿盾路径。
- `Classes/adventure/RunManager.cpp`
  - `MakeBattleConfig` 传当前 HP；
  - `Load` 恢复奖励/遗物/事件/商店池；
  - 存档路径支持中文用户目录。
- `Classes/audio/AudioManager.h/.cpp`
  - 菜单/战斗 BGM、出牌/命中/护盾/胜负音效；
  - 音乐/音效音量与开关写入 `UserDefault`。
- `Classes/scenes/BattleScene.cpp`
  - 受击飘字、震屏、战斗结束音效；
  - 无效操作红色提示。
- `tests/hp_carry_test.cpp`、`tests/save_load_test.cpp`、`tests/battle_flow_test.cpp`
  - 覆盖 HP 继承、存档往返、奖励池恢复和战斗端到端。

## 人工修改

- 存档测试使用真实 `characters.json` / `cards.json`，不依赖测试桩。
- 音频资源缺失时静默跳过，不让游戏因缺文件崩溃。
- 战斗反馈只做表现层，不改伤害/能量/卡牌数值。
- 单机与联机都通过 `IBattleDriver` 提交操作，场景不直接改状态。

## 我理解的关键点

- 读档不只是恢复 `RunState`，还要重建奖励/事件/商店池，否则继续游戏后会抽空。
- 跨战斗 HP 由 `RunState.hp → PlayerSetup.hp → BattleManager` 传递，不能每场用 `max_hp` 覆盖。
- 无效操作必须先校验再结算；拒绝前后能量、手牌、`seq` 都不变。
- 音频是全局资源，用单例统一管理，切场景时避免重复从头播放。

## 验证

- `run_all_checks`：8/8 通过。
- CTest：当时 16 项通过（后续扩展到 20 项）。
- `cmake --build build_cocos --config Debug --target paradigm-slay-adventure`：exit 0。
- 启动游戏正常，窗口标题 `Paradigm Slay Adventure`。
