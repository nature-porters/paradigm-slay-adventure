# -*- coding: utf-8 -*-
"""校验 Resources/data 下的 JSON 内容。

用法：
    python tools/validate_content.py
退出码 0 表示全部通过，1 表示有错误。
"""
import io
import json
import os
import sys


def load(root, name):
    path = os.path.join(root, name)
    with io.open(path, encoding="utf-8") as f:
        return json.load(f)


def main():
    root = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                        "Resources", "data")
    errors = []

    statuses = load(root, "statuses.json")
    cards = load(root, "cards.json")
    chars = load(root, "characters.json")
    relics = load(root, "relics.json")
    enemies = load(root, "enemies.json")
    encounters = load(root, "encounters.json")
    chapter = load(root, os.path.join("maps", "chapter1.json"))

    card_ids = {c["id"] for c in cards}
    relic_ids = {r["id"] for r in relics}
    enemy_ids = {e["id"] for e in enemies}
    enc_ids = {e["id"] for e in encounters}
    status_ids = {s["id"] for s in statuses}

    for card in cards:
        for effect in card.get("effects", []):
            status = effect.get("status")
            if status and status not in status_ids:
                errors.append("卡牌 %s 引用未知状态 %s" % (card["id"], status))

    for ch in chars:
        if len(ch["starting_deck"]) != 10:
            errors.append("角色 %s 初始牌组不是 10 张" % ch["id"])
        for cid in ch["starting_deck"] + ch.get("card_pool", []):
            if cid not in card_ids:
                errors.append("角色 %s 引用未知卡 %s" % (ch["id"], cid))
        for rid in ch.get("starting_relics", []):
            if rid not in relic_ids:
                errors.append("角色 %s 引用未知遗物 %s" % (ch["id"], rid))

    for enemy in enemies:
        rules = enemy.get("rules", [])
        if not rules or rules[-1]["when"]["kind"] != "always":
            errors.append("敌人 %s 最后一条规则不是 always" % enemy["id"])

    for enc in encounters:
        for eid in enc["enemies"]:
            if eid not in enemy_ids:
                errors.append("遭遇 %s 引用未知敌人 %s" % (enc["id"], eid))

    node_by_id = {n["id"]: n for n in chapter["nodes"]}
    for node in chapter["nodes"]:
        for nxt in node["next"]:
            if nxt not in node_by_id:
                errors.append("地图节点 %d 的 next 指向不存在的 %d" % (node["id"], nxt))
            elif node_by_id[nxt]["row"] != node["row"] + 1:
                errors.append("地图节点 %d -> %d 不是下一行" % (node["id"], nxt))
        if node["type"] in ("battle", "elite", "boss"):
            if node.get("encounter") and node.get("encounter") not in enc_ids:
                errors.append("地图节点 %d 的 encounter 无效" % node["id"])

    seen = set()
    stack = [chapter["start_node"]]
    while stack:
        current = stack.pop()
        if current in seen:
            continue
        seen.add(current)
        stack.extend(node_by_id[current]["next"])
    if len(seen) != len(chapter["nodes"]):
        errors.append("地图存在不可达节点：%s" % sorted(set(node_by_id) - seen))
    bosses = [n["id"] for n in chapter["nodes"] if n["type"] == "boss"]
    if not bosses or bosses[0] not in seen:
        errors.append("Boss 不可达")

    print("卡牌 %d / 角色 %d / 敌人 %d / 遗物 %d / 遭遇 %d / 节点 %d" % (
        len(cards), len(chars), len(enemies), len(relics), len(encounters),
        len(chapter["nodes"])))
    print("错误 %d" % len(errors))
    for err in errors:
        print("  -", err)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
