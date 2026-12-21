# The updater kit

The update's last step, liftable as it stands: copy this folder into another
game, build its exe from `main.cpp`, and the game's side spawns it at clean
exit. Nothing here reads the host game's code or names - the argv contract
below is the whole interface:

    <updater-exe> --staging <dir> --install <dir> --marker <file> --pid <id>

- `--staging` the folder the host staged the update payload into: its one
  folder when it holds exactly one, the folder itself when the zip is flat,
- `--install` the folder the payload lands over - every file the payload
  holds copies over, files it does not hold are deleted,
- `--marker` the file whose standing means "apply when the game closes"; it
  clears when an attempt lands whole and stands when the attempts run out,
  so the next clean exit tries again,
- `--pid` the host process, waited for before the mirror runs - a gone
  process holds no file of the install folder open.

The exe waits, then mirrors the payload over the install folder under a
retry (five attempts, two seconds apart, for the transient locks an
antivirus scan leaves behind), replaces its own exe with the payload's,
cleans the staging folder - the install folder is the source of truth from
then on, and the host's data directory must not keep an update's worth of
payload per version - and clears the marker. `UpdateApply.hpp` is plain
std::filesystem and takes the
own exe's name from its caller; `Process.hpp` carries the kit's one OS
reading - the wait and the own-exe path - in a Windows and a POSIX branch.
The exe links statically on Windows (decision 19): the mirror overwrites the
folder the exe runs from, and a dynamic exe would hold its DLLs there as
mapped images nothing can overwrite. No logging, no dependencies, no
engine: a tiny exe on purpose.

The host game supplies the rest, and keeps it to itself: where its update
folder stands, the staging and the marker, the spawn at clean exit, and -
if it checks for updates at all - its own download and hash check. Mechapunk
wires these in `app/Startup.cpp` (`SpawnUpdaterIfStaged`), `app/UpdateFiles.hpp`
(the staging, the marker, the updater exe's name) and `app/Updater.cpp` (the
check and the download).