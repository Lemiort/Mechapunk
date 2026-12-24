# Contract: the same city

Two builds simulate the same city when, for the same command, these are equal **byte for byte**:

1. the save written by `--save`;
2. the log on standard output with `--all`, without its last two lines (timing and save path).

Checked for every step from REQ-271 on, against the commit before it:

| Case | Command (add `--all --save FILE`) | Why |
| --- | --- | --- |
| Small city | `--seed 7 --robots 2000 --days 6` | the guide's replay |
| Grown metro | `--seed 1 --robots 10000 --days 6` | lines gain trains on days 2 to 4, with very late runs |
| Another seed | `--seed 11 --robots 5000 --days 6` | a third layout |
| Town | `--seed 1 --town --days 500` | the metro, depots and construction grow |

REQ-273 and REQ-274 also compare the town at day 1000.

A difference is a bug in the step, never a reason to change the expected files. The step does not land until it is gone.
