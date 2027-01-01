# Quickstart: Metro Cars You Can Select

1. Build, then `ctest --test-dir build/build/Release -j 8 -LE functional`.
2. `mechapunk-building-trial --save <city> --out <folder> --parts m`: pictures `train-car-*.png` show one car outlined, by day and night, and the log counts the clicks that met their car (SC-001).
3. `python scripts/speed_check.py` with the PC idle (SC-004).
4. In the game: click a car, read its page, follow a rider, go back by the line's page, press "Look at" and wait for the train to turn round.
