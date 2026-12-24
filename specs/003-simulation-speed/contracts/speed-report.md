# Contract: the runner's speed report

`mechapunk-sim ... --speed` adds a report after the run. It works with every way of getting a city: `--seed`/`--robots`, `--town`, `--load`.

- Written to **standard error**, so the log on standard output is the same with and without it.
- Times only `World::Step`: not generation, loading or saving. Generation or loading has its own line. Events are printed from inside a step, so the times mean something only with `--quiet`.
- Without `--speed` nothing is timed apart from today's last line, and nothing else changes.

```text
speed: 10000 robots, 218 buildings, 9 stations; 4320 minutes in 5.250 s = 823 minutes/s
  ordinary   3888 minutes, mean 0.907 ms, worst 3.791 ms, 67.1% of the time
  talks       288 minutes, mean 1.538 ms, worst 4.229 ms, 8.4% of the time
  half hours  141 minutes, mean 8.202 ms, worst 102.384 ms, 22.0% of the time
  midnight      3 minutes, mean 43.402 ms, worst 47.618 ms, 2.5% of the time
  made or loaded in 1.630 s; peak memory 39 MB
```

| Line | Minutes it counts |
| --- | --- |
| midnight | Minute 0 of the day |
| half hours | Every other minute divisible by 30, where shifts end |
| talks | Every other minute divisible by 10 |
| ordinary | The rest |

A line without minutes is left out. The numbers above are an example, not a target.
