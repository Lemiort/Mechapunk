# REQ-279
"""Checks that two saves hold the same city apart from what robots wear
(specs/004-animated-robots/contracts/same-city.md, points 2 and 3).

    python scripts/compare_saves.py old.json new.json

Removing version, gameVersion, world.items and world.itemIds, the saves are
the same; and the new save's items that are not Worn are the old ones, in
number, order and every field but id (and an empty design, which the old
version did not write). Ends with 0, or with 1 and the first difference.
"""
import json
import sys


def first_difference(old, new, where):
    """Where two JSON values differ, or None. Types count: 1 is not true."""
    if type(old) is not type(new):
        return f"{where}: {old!r:.80} became {new!r:.80}"
    if isinstance(old, dict):
        if old.keys() != new.keys():
            return f"{where}: other keys {sorted(old.keys() ^ new.keys())}"
        pairs = ((old[k], new[k], f"{where}.{k}") for k in old)
    elif isinstance(old, list):
        if len(old) != len(new):
            return f"{where}: {len(old)} entries became {len(new)}"
        pairs = ((a, b, f"{where}[{i}]")
                 for i, (a, b) in enumerate(zip(old, new)))
    else:
        return None if old == new else f"{where}: {old!r} became {new!r}"
    for a, b, at in pairs:
        found = first_difference(a, b, at)
        if found:
            return found
    return None


def split(save):
    """The save without the parts that may differ, and its items that lie
    about, without their ids."""
    save.pop("version")
    save.pop("gameVersion")
    world = save["world"]
    world.pop("itemIds")
    items = []
    for item in world.pop("items"):
        if item["place"] == "worn":
            continue
        item.pop("id")
        if item.get("design") == "":
            item.pop("design")
        items.append(item)
    return save, items


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    saves = []
    for path in sys.argv[1:]:
        with open(path, encoding="utf-8") as file:
            saves.append(split(json.load(file)))
    (old, old_items), (new, new_items) = saves
    found = (first_difference(old, new, "save")
             or first_difference(old_items, new_items, "items not worn"))
    if found:
        print(f"different: {found}")
        return 1
    print(f"the same city: {len(old_items)} items not worn")
    return 0


if __name__ == "__main__":
    sys.exit(main())
