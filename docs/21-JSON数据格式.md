# 21 · JSON 数据格式定义

> 这份文档是 `Resources/data/*.json` 的**唯一格式说明**，B/C 的加载器按它实现。
> 字段名必须和 `Classes/` 里的结构体成员**完全一致**，否则加载器要写映射表。

---

## 1. 文件与加载顺序

| 文件 | 内容 | 加载顺序 | 负责人 |
| --- | --- | --- | --- |
| `statuses.json` | 状态定义 | 1 | A（先内置，后迁 JSON） |
| `cards.json` | 卡牌定义 | 2 | B |
| `characters.json` | 角色定义 | 3 | B |
| `relics.json` | 遗物定义 | 4 | C |
| `enemies.json` | 敌人定义 | 5 | C |
| `encounters.json` | 遭遇（敌人组合） | 6 | C |
| `events.json` | 事件定义 | 7 | C |
| `maps/chapter1.json` | 章节地图 | 8 | C |

**为什么有顺序**：角色引用卡牌和遗物，遭遇引用敌人，地图引用遭遇。
被引用的先加载，校验时才能检查"引用是否存在"。

---

## 2. 通用约定

| 项 | 约定 |
| --- | --- |
| 编码 | UTF-8 **无 BOM** |
| 注释 | JSON 不支持注释，说明写在本文件 |
| id | 小写字母 + 下划线，全局唯一，例如 `heavy_blow` |
| 数字 | 全部整数，不用小数 |
| 未知字段 | 加载器忽略（便于以后加字段） |
| 缺必填字段 | 报错，指出"文件 + 第几条 + 字段名" |
| 空数组 | 合法；但 `enemies` 的 `rules` 不能为空 |
| 字符串 | 中文直接写，不要转义 |

---

## 3. `statuses.json`

对应 `battle/StatusEffect.h` 的 `StatusDef`。

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | string | 是 | `poison` / `strength` / `weak` / `barricade` |
| `name` | string | 是 | 中文名 |
| `debuff` | bool | 否 | 默认 true，UI 用红色 |
| `bypass_block` | bool | 否 | 中毒为 true（穿盾） |
| `decays_at_turn_end` | bool | 否 | 回合结束层数 -1 |
| `max_stacks` | int | 否 | -1 表示无上限 |

```json
[
  { "id": "poison", "name": "中毒", "debuff": true,
    "bypass_block": true, "decays_at_turn_end": true, "max_stacks": -1 }
]
```

---

## 4. `cards.json`

对应 `cards/CardFactory.h` 的 `CardDef` 与 `EffectDef`。

### 4.1 卡牌字段

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | string | 是 | 唯一 |
| `name` | string | 是 | 中文名 |
| `text` | string | 否 | 描述；空则用效果拼 |
| `type` | string | 是 | `attack` / `skill` / `power` / `status` / `curse` |
| `target` | string | 是 | `none` / `self` / `single_enemy` / `all_enemies` / `single_ally` / `all_allies` |
| `rarity` | string | 否 | `common` / `uncommon` / `rare`，默认 `common`，用于奖励/商店权重和价格 |
| `cost` | int | 是 | 0–3 |
| `exhaust` | bool | 否 | 打出后进消耗堆 |
| `unplayable` | bool | 否 | 状态牌/诅咒，不能主动打出 |
| `effects` | array | 是 | 至少 1 条，按顺序结算 |

### 4.2 效果字段

| 字段 | 类型 | 适用 kind | 说明 |
| --- | --- | --- | --- |
| `kind` | string | 全部 | `damage` / `block` / `apply_status` / `draw` / `gain_energy` / `heal` / `consume_status` |
| `amount` | int | damage/block/draw/gain_energy/heal | 数值 |
| `times` | int | damage | 段数，默认 1 |
| `target` | string | 全部 | 目标类型，通常与卡牌一致 |
| `status` | string | apply_status/consume_status | 状态 id |
| `stacks` | int | apply_status | 层数 |
| `per_stack` | int | consume_status | 每层伤害 |

```json
{
  "id": "venom_strike", "name": "毒击", "type": "attack",
  "target": "single_enemy", "cost": 1,
  "text": "造成 4 点伤害，施加 2 层中毒。",
  "effects": [
    { "kind": "damage", "amount": 4, "times": 1, "target": "single_enemy" },
    { "kind": "apply_status", "status": "poison", "stacks": 2,
      "target": "single_enemy" }
  ]
}
```

---

## 5. `characters.json`

对应 `cards/Character.h` 的 `CharacterDef`。

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | string | 是 | `ironwall` / `poisonblade` |
| `name` | string | 是 | 中文名 |
| `mechanic_text` | string | 是 | 答辩念的一句话 |
| `max_hp` | int | 是 | 初始最大生命 |
| `max_energy` | int | 是 | 每回合能量 |
| `retain_block` | bool | 否 | 铁壁为 true |
| `starting_deck` | string[] | 是 | **必须 10 张**，可重复 |
| `starting_relics` | string[] | 否 | 引用 relics.json |
| `card_pool` | string[] | 是 | 战后三选一的卡池 |

```json
{
  "id": "ironwall", "name": "铁壁",
  "mechanic_text": "护盾在回合开始时不消失，可以跨回合累积。",
  "max_hp": 80, "max_energy": 3, "retain_block": true,
  "starting_deck": ["strike","strike","strike","strike","strike",
                    "defend","defend","quick_draw","bandage","adrenaline"],
  "starting_relics": ["iron_heart"],
  "card_pool": ["heavy_blow","iron_wall","brace","iron_slam","twin_strike"]
}
```

---

## 6. `enemies.json`

对应 `battle/Enemy.h` 的 `EnemyDef`。

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | string | 是 | 唯一 |
| `name` | string | 是 | 中文名 |
| `max_hp` | int | 是 | > 0 |
| `rules` | array | 是 | 有序，**最后一条必须是 `always`** |

### 6.1 条件 `when`

| `kind` | `value` 含义 |
| --- | --- |
| `always` | 忽略 value |
| `hp_below_pct` | 自身血量百分比 < value（0–100） |
| `round_at_least` | 当前轮数 >= value |
| `enemy_count_at_most` | 存活敌人 <= value |

### 6.2 意图 `intent`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `kind` | string | `attack` / `attack_defend` / `defend` / `buff` / `debuff` |
| `damage` | int | 单段伤害 |
| `hits` | int | 段数，默认 1 |
| `block` | int | 自己加盾 |
| `status` | string | 施加的状态 |
| `stacks` | int | 状态层数 |
| `target_player` | int | -1 表示由引擎选（血量最低） |
| `label` | string | 中文名 |

```json
{
  "id": "slime", "name": "酸液史莱姆", "max_hp": 28,
  "rules": [
    { "when": { "kind": "hp_below_pct", "value": 50 },
      "intent": { "kind": "attack_defend", "damage": 5, "hits": 1,
                  "block": 5, "label": "硬化撞击" } },
    { "when": { "kind": "always" },
      "intent": { "kind": "attack", "damage": 7, "hits": 1,
                  "label": "酸液喷射" } }
  ]
}
```

---

## 7. `relics.json`

对应 `adventure/RelicManager.h` 的 `RelicDef`。

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | string | 是 | 唯一 |
| `name` | string | 是 | 中文名 |
| `text` | string | 是 | 描述 |
| `rarity` | string | 否 | `common` / `rare` / `boss`，默认 `common`，用于奖励/商店权重和价格 |
| `trigger` | string | 是 | `battle_start` / `turn_start` / `card_played` / `turn_end` / `battle_end` / `damage_taken` / `enemy_killed` |
| `every_n` | int | 否 | 0 = 每次；N = 每 N 次 |
| `priority` | int | 否 | 同机时大者先 |
| `target` | string | 否 | 默认 `self` |
| `effects` | array | 是 | 同卡牌效果格式 |

```json
{
  "id": "thorn_ring", "name": "荆棘之环",
  "text": "每打出第 3 张牌，获得 3 点护盾。",
  "trigger": "card_played", "every_n": 3, "priority": 0,
  "target": "self",
  "effects": [{ "kind": "block", "amount": 3, "target": "self" }]
}
```

---

## 8. `encounters.json`

对应 `core::EncounterDef`（C 加载）。

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | string | 是 | 唯一 |
| `name` | string | 是 | 中文名 |
| `enemies` | string[] | 是 | 引用 enemies.json，至少 1 个 |
| `boss` | bool | 否 | 是否首领战 |
| `tier` | string | 否 | `battle` / `elite` / `boss`，随机抽遭遇用，默认 `battle` |

```json
{ "id": "encounter_slime", "name": "史莱姆", "enemies": ["slime"], "boss": false }
```

---

## 9. `maps/chapter1.json`

对应 `adventure/MapNode.h` 与 `MapManager`。

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | string | 是 | 地图 id |
| `name` | string | 是 | 章节名 |
| `rows` | int | 是 | 行数 |
| `start_node` | int | 是 | 起点节点 id |
| `nodes` | array | 是 | 节点列表 |

节点字段：

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | int | 是 | 图内唯一 |
| `row` | int | 是 | 0 开始 |
| `type` | string | 是 | `battle` / `elite` / `rest` / `treasure` / `event` / `boss` |
| `encounter` | string | 战斗/精英/首领必填 | 引用 encounters.json |
| `event` | string | 事件节点必填 | 引用 events.json |
| `next` | int[] | 是 | 只能指向 row + 1 的节点；终点为空数组 |

```json
{
  "id": "chapter1", "name": "余烬回廊", "rows": 7, "start_node": 0,
  "nodes": [
    { "id": 0, "row": 0, "type": "battle", "encounter": "encounter_slime",
      "next": [1, 2] }
  ]
}
```

---

## 10. `events.json`

对应 `adventure/EventManager.h` 的 `EventDef` / `EventOption`。

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `id` | string | 是 | 唯一 |
| `title` | string | 是 | 事件标题 |
| `body` | string | 否 | 正文描述 |
| `options` | array | 是 | 至少 1 个选项 |

选项字段：

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `text` | string | 是 | 按钮文字 |
| `condition` | object | 否 | 显示条件，缺省 `always` |
| `effects` | array | 否 | 选择后依次结算 |
| `result` | string | 否 | 结算后展示文本 |

条件 `condition.kind`：`always` / `hp_above` / `hp_below` / `gold_above` / `gold_below` / `has_relic`（配 `relic`）/ `has_card`（配 `card`），阈值用 `value`。

效果 `effects[].kind`：`heal` / `lose_hp` / `gain_gold` / `lose_gold` / `gain_relic` / `gain_card`（配 `card`）/ `remove_card`（配 `card`）/ `gain_max_hp`，数值用 `amount`。

```json
{
  "id": "miner", "title": "矿工的交易",
  "body": "一个浑身煤灰的矿工拦住你……",
  "options": [
    { "text": "付出 10 点生命，换一件遗物",
      "condition": { "kind": "hp_above", "value": 10 },
      "effects": [ { "kind": "lose_hp", "amount": 10 }, { "kind": "gain_relic" } ],
      "result": "你付出 10 点生命，从矿工手里换得一件遗物。" },
    { "text": "离开", "result": "你摇了摇头，从矿工身边走过。" }
  ]
}
```

---

## 11. 校验清单（加载器必须检查）

- [ ] 所有 id 在各自文件内唯一
- [ ] `characters.starting_deck` 恰好 10 张，且每张都在 cards 里
- [ ] `characters.card_pool` 每张都在 cards 里
- [ ] `characters.starting_relics` 每件都在 relics 里
- [ ] `enemies.rules` 非空，最后一条 `when.kind == "always"`
- [ ] `encounters.enemies` 每个都在 enemies 里
- [ ] `maps.nodes[].next` 只指向 `row + 1` 的节点
- [ ] 地图无孤立节点、无回边、Boss 可达
- [ ] 效果引用的 `status` 在 statuses 里
- [ ] 卡牌 `cost >= 0`，`effects` 非空

---

## 12. 与 C++ 结构体对照

| JSON 文件 | C++ 结构体 | 头文件 |
| --- | --- | --- |
| statuses | `StatusDef` | `battle/StatusEffect.h` |
| cards | `CardDef` / `EffectDef` | `cards/CardFactory.h` |
| characters | `CharacterDef` | `cards/Character.h` |
| enemies | `EnemyDef` / `IntentRule` / `Intent` | `battle/Enemy.h` |
| relics | `RelicDef` | `adventure/RelicManager.h` |
| encounters | `EncounterDef` | `common/Types.h`（或 C 自己的结构） |
| events | `EventDef` / `EventOption` | `adventure/EventManager.h` |
| maps | `MapNode` | `adventure/MapNode.h` |

> 首版 JSON 已放在 `Resources/data/`，可以直接拿来写加载器；
> 数值由 D 在第三周统一调平衡。
