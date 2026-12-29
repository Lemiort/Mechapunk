# Quickstart: Hall Glass

1. `python scripts/make_hall_atlas.py` draws `assets/textures/halls.png`.
2. `cmake --build build/build/Release`; `ctest --test-dir build/build/Release -j 8 -LE "functional|gl"`, then `-L gl`.
3. `mechapunk-buildings.exe --pictures <directory>` (with `MECHAPUNK_ONLY` for one object): the street views of City Hall, the mall, the cinema and the theater show one hall each, by day and at night, full, medium and simple.
4. `python scripts/speed_check.py` with the graphics card free: the limits of `docs/requirements/quality.md` hold.
