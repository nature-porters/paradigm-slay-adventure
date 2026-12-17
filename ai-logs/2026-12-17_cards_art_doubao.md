# 2026-12-17 · cards · 卡面与角色立绘生成、处理及路径校验

- 使用者：B
- 工具：DeepSeek（代码、提示词与批量处理脚本）、豆包（图像素材生成）
- 目的：为项目实际的 14 张卡牌和 2 名角色制作风格统一的素材，并保证 JSON、C++ 调用与文件名一致

## 提问

- 现有 13 张 SpireShadow 卡图属于另一套卡牌，如何按本项目的 14 张卡重新设计画面？
- 如何统一卡面风格、3:4 比例、命名与透明通道格式？
- 铁壁、毒刃的角色立绘应该如何抠白底、裁边、缩放？
- `Resources` 中的素材命名与代码引用不一致时，如何按素材实际命名对齐？
- 如何确认所有图片都能解码、都能被当前代码找到？

## 产出

- 豆包生成并由 B 筛选的 14 张卡面：`Resources/cards/art/<卡牌id>.png`
  - 原图为 1344×1792；统一处理为 512×683、RGBA PNG
  - 覆盖通用 5 张、铁壁专属 5 张、毒刃专属 4 张
- 豆包生成并由 B 筛选的 2 张角色立绘：
  - `characters/portrait_ironwall.png`
  - `characters/portrait_poisonblade.png`
  - 泛洪去除白底、按不透明区域裁边，统一为 512×512 RGBA PNG
- `Classes/cards/Character.h/.cpp` 与 `Resources/data/characters.json`：
  `CharacterDef::portrait` 字段及 `portrait_<角色id>.png` 路径
- `Classes/ui/CardDemoScene.cpp`：卡面按 `cards/art/<卡牌id>.png` 自动获取；
  战斗背景引用改为实际存在的 `images/bg_battle.png`
- `docs/08-素材清单与来源.md`：补充豆包生成素材的来源台账

## 人工修改

- B 使用豆包逐张生成图像，人工筛选结果、剔除文字/构图不合格版本。
- B 按 `cards.json` 与 `characters.json` 的 id 重命名文件，统一整理进 `Resources`。
- 使用 Pillow 批量去背、裁边、降采样；高清卡面原图保留在本地备份，不提交大文件。
- 根据团队后续整理的 `images/` 目录结构调整代码引用。

## 验证

- 14 个卡牌 id 与 14 张卡面一一对应，无缺图、无多余图。
- 34 张在用 PNG 全部可解码；卡面均为 512×683，角色立绘均为 512×512。
- JSON 立绘路径、卡面自动路径和背景路径逐项检查均为 `OK`。
- 重新 CMake configure 与构建通过，游戏进程可正常启动。

## 我理解的关键点

- 资源命名应与内容 id 对应：`cards/art/<id>.png`、`characters/portrait_<id>.png`，
  新增内容不需要再维护一张硬编码的拼音映射表。
- 代码和资源两边任意一边改名都要同步检查；构建输出的旧资源清单需重新 configure 才能更新。
- AI 生成图也要登记来源和后期处理过程；本项目没有使用《杀戮尖塔》原画或游戏截图。
