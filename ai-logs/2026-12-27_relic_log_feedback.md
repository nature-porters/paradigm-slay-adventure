# 2026-12-27 · battle/relic/log · 遗物效果、无效反馈、战斗日志与角色牌组

- 记录时间：2026-12-27 18:30
- 使用者：A
- 工具：DeepSeek
- 目的：检查遗物是否真正生效，补无效操作反馈和战斗日志，调整角色初始牌组差异。

## 提问

- 铁之心、战利品袋等遗物装备后为什么没有效果？
- 战斗开始遗物的 +1 能量为什么被首次回能覆盖？
- 无效出牌没有提示，怎么让玩家看到拒绝原因？
- 战斗日志怎么在单机和联机里都能查看？
- 两个角色的策略差异怎么在初始牌组和机制上体现？

## 产出

- `Classes/battle/BattleManager.h/.cpp`
  - 修复 `kBattleStart` 遗物被 `ResetEnergy` 覆盖：每个玩家第一次回合抽牌后、`kTurnStart` 前触发；
  - 修复 `kBattleEnd` 遗物回血后快照未刷新：刷新内部 `BuildSnapshot`，不提前触发联机结算；
  - 战斗结束/开始遗物触发顺序与 `docs/09` 对齐。
- `Classes/battle/LocalBattleDriver.h/.cpp`
  - 保存 `PlayCardResult.message` 到 `last_error_`；
  - 提供 `log()` 读取完整 `BattleLog`。
- `Classes/scenes/BattleScene.h/.cpp`
  - 无效出牌/结束回合显示红色飘字；
  - 右上角图片日志按钮；
  - 日志面板显示最近 18 条事件；
  - 联机战斗复用同一套日志入口。
- `Classes/ui/RelicBar.h/.cpp`
  - 战斗画面顶部显示当前玩家已装备的遗物图标；
  - 图标缩放 0.80。
- `Classes/ui/BattleViewModel.h/.cpp`
  - `PlayerViewData` 增加遗物列表。
- `Resources/data/characters.json`
  - 铁壁初始牌组 5 打击 + 2 防御；
  - 毒刃初始牌组 6 打击 + 1 防御；
  - 两个角色策略区分，专属卡仍通过奖励解锁。
- `Resources/images/battle/icon_log.png`
  - 日志图片按钮，由 `生成日志风格图片.png` 改名。
- `tests/battle_flow_test.cpp`
  - 增加 6 个遗物的实际效果回归：铁之心、余烬、疾行靴、荆棘之环、守夜灯、战利品袋。
- `docs/09`、`docs/26`、`docs/27`、`README.md`
  - 同步遗物触发、日志、无效反馈和角色牌组说明。

## 人工修改

- 用真实 `relics.json` 和 `BattleManager` 验证 6 个遗物，而不是只测“触发次数”。
- 修复铁之心被首次回能覆盖、战利品袋回血快照未更新两个真实 bug。
- 日志按钮改用图片，并保留单机/联机共用 `BattleScene` 的路径。
- 角色初始牌组改为按防御/进攻区分，仍保持 10 张、专属卡奖励解锁。

## 我理解的关键点

- 遗物“触发”不等于“有效果”；必须在真实战斗状态上验证。
- 战斗开始遗物要在首次回能之后触发，否则能量类效果会被覆盖。
- 战斗结束遗物修改 HP 后，必须刷新快照，但不要提前触发联机结算。
- 无效操作要同时满足“零副作用”和“玩家能看到反馈”。
- 日志要按事件发生顺序展示，单机和联机都应可查看。

## 验证

- `run_all_checks`：8/8 通过。
- CTest：20/20 通过。
- JSON 内容校验：0 错误。
- `battle_flow_test`：6 个遗物效果全部通过。
- Cocos Win32 Debug 构建通过，游戏启动正常。
- 交付包已同步。
