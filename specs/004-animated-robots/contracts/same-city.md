# Contract: The Same City

The feature adds items and changes nothing else (FR-030, SC-008).

Build the runner before and after. For each case compare:

| Case | Arguments |
| --- | --- |
| Small, six days | `--seed 7 --robots 2000 --days 6 --all` |
| Quick run | `--seed 1 --robots 2000 --days 6` |
| Arrivals and scrapping | `--seed 11 --robots 100 --minutes 28440` |

1. The event logs are byte for byte identical.
2. The saves are identical after removing `version`, `gameVersion`, `world.items` and `world.itemIds` from both.
3. In the new save, the items that are not `Worn` match the old ones in number, order and every field but `id`.

`scripts/compare_saves.py old.json new.json` does points 2 and 3 and ends with 0 or 1.
