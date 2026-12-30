# Quickstart: checking goods, customs and couriers

From the repository root. Meaning of fields: [data-model.md](./data-model.md); rules: [contracts/goods-flow.md](./contracts/goods-flow.md).

1. Build and test: `cmake --build build/build/Release`, then `ctest --test-dir build/build/Release -j 8 -LE "functional|gl"`. All pass.
2. Quick run: `build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet`. Every day has a `goods:` line that balances, and `money` equals `in all` minus `destroyed`.
3. Same future: the same run twice with `--save`; the files are the same. Save at a minute with a courier under way, load, run on: the same as without the stop.
4. Balance: `build/build/Release/mechapunk-sim.exe --seed 1 --robots 10000 --days 40 --quiet`. Check SC-001, SC-002, SC-005, SC-009 and SC-010 in the `goods:` and `city hall:` lines.
5. Towns: `ctest --test-dir build/build/Release -L functional`, with the claims on goods (SC-003, SC-004, SC-006).
6. Speed: `python scripts/speed_check.py`; coverage: `python scripts/coverage.py` (SC-007).
7. In the game, by the user or when the machine is free: open a shop's page, follow a courier from depot to seller to buyer, open customs in City Hall, follow one item from its maker to a robot's home (SC-008).
