# Building lab (asset viewer)

The building lab (`mechapunk-buildings.exe`) grown into the game's asset viewer: a building of the kit, or a prop, a robot, the metro car or a sculta model, shown alone with its generation options.

REQ coverage: REQ-258..REQ-261 (open).

What and why: the lab shows one building of the kit with every option of its generation; the game's other building blocks have no such place - to see a prop, a robot in one of its outfits, the metro car or a sculta model, you have to find it in the running city. This turns the lab into an asset viewer: an Asset choice at the top of its window (Building, Prop, Robot, Metro car, sculta model) and, for each, the asset alone on the lab's ground under its camera and light, with its generation options and a list of what it is made of. It shows assets, not the city's entities: nothing reads a save. Decisions 1-5 (2026-12-12): docs/DECISIONS.md (View & rendering).

## Open and paused steps

#### REQ-258 (Open): W1 - A prop's parts without CityView

- Status: Open (planned, dispatchable)
- Module(s): rendering (this step is the rendering part; the guide's W row also names asset-draws, lab-assets, building-lab)
- Save change: no
- Depends on: nothing
- Do: (1) In `Props.hpp` declare `void ForEachPropPart(const PropModel& model, glm::vec3 origin, float yawDegrees, float tiltDegrees, float scale, const std::function<void(const PropPart&, const Transform&)>& part);` (include `<functional>` and `"Transform.hpp"`), with the comment of `CityView::ForEachPart`. Move the body of `CityView::ForEachPart` into `Props.cpp` unchanged; `CityView::ForEachPart` becomes a one-line call to it (keep the member, its callers stay as they are). (2) Declare `inline constexpr int kPropKinds = static_cast<int>(PropKind::Basket) + 1;` after the enum and `[[nodiscard]] const char* PropKindName(PropKind kind);` - the enumerator's name in lower case words ("ceiling lamp", "car lift"), one `case` per kind, `""` for none.
- Tests: new `tests/PropsTests.cpp` (add to `layout_tests`): `Props.EveryKindHasANameAndParts` - for every kind below `kPropKinds`, the name is not empty and unique, and `Prop(kind)` has at least one part. `Props.ForEachPropPartMatchesThePivots` - a one-part model with `pivot {0,1,0}`, `base {0,0.5,0}`, `angleX` 90 gives a transform whose position is `{0, 1, 0.5}` (within 1e-5) at origin 0, yaw 0, tilt 0, scale 1.
- Check: build, ctest.
- Open files: `app/Props.hpp`, `app/Props.cpp` (only `rg -n "^[A-Za-z].*\\(|kKinds|switch \\(kind\\)" app/Props.cpp` and the `Prop(` function), and in `app/CityInteriors.cpp` only `CityView::ForEachPart` (`rg -n "void CityView::ForEachPart" -A 20 app/CityInteriors.cpp`); `app/CityView.hpp` only by `rg -n "ForEachPart" app/CityView.hpp`.

#### REQ-259 (Open): W2 - What an asset draws

- Status: Open (planned, dispatchable)
- Module(s): asset-draws (new)
- Save change: no
- Depends on: W1
- Do (1): new `app/AssetDraws.hpp`, namespace `mechapunk` - the interface to carry:

```cpp
// One thing to draw of an asset, in meters: a unit box (mesh empty) or the
// OBJ at `mesh` (a path under the working directory, "models/...").
struct AssetDraw {
    std::string mesh;
    glm::vec3 color{1.0F};
    glm::vec3 glow{0.0F};  // Black for none.
    bool glass{false};
    Transform transform;
};
struct CarLook {
    bool turned{false};
    float slide{0.0F};
    CarLamps lamps{CarLamps::Head};
    std::uint32_t seats{16};
    std::uint32_t standing{24};
    float rolled{0.0F};
    bool twoCars{false};
    std::array<bool, kTrainPieces> hidden{};
};
[[nodiscard]] std::vector<AssetDraw> PropDraws(PropKind kind, glm::vec3 tint);
[[nodiscard]] std::vector<AssetDraw> CarAssetDraws(const CarLook& look);
// A sculta model and, when `accent` is not empty, its lit parts glowing.
[[nodiscard]] std::vector<AssetDraw> ModelDraws(const std::string& mesh, const std::string& accent,
                                                glm::vec3 color, glm::vec3 accentColor);
// The box round the draws, in meters; unit boxes by their transform, a
// mesh draw by its position and scale only (the lab widens it by the
// mesh's bounds).
struct AssetBounds { glm::vec3 minimum{0.0F}; glm::vec3 maximum{0.0F}; };
[[nodiscard]] AssetBounds BoundsOf(const std::vector<AssetDraw>& draws);
```

- Do (2): `app/AssetDraws.cpp`: `PropDraws`: `ForEachPropPart(Prop(kind), {0,0,0}, 0, 0, 1, ...)`; colour `tint` for a `tinted` part, else `part.color`; glow = colour times 3 for a `glows` part; `glass` from the part. A robot has no draws here: it is drawn from its parts (REQ-261). `CarAssetDraws`: `CarDraws({0,0,0}, {0,0,1}, look.turned, look.slide, look.slide, look.lamps, look.seats, look.standing, 1.0F, look.rolled)`; with `twoCars`, also the second car at `{0, 0, kCarOffsets[0] - kCarOffsets[1]}` (-13.6 m), turned the other way, lamps `Tail` when the first has `Head` and none otherwise; each draw: mesh `"models/metro/" + TrainPieceName(piece) + ".obj"`, colour, glow and glass from `TrainPieceLookOf`; pieces with `hidden` set are left out; use the literal 13.6 with a comment naming `kCarOffsets` (CityViewInternal.hpp is the view's private header). `ModelDraws`: one draw of `mesh` (identity transform, scale 1) in `color`, and when `accent` is set one of `accent` in `accentColor` with glow `accentColor * 2`. `BoundsOf`: a unit box's draw spans x and z `position +- scale / 2` and y `position.y` to `position.y + scale.y` (the cube's base sits on its position, as the city draws boxes); rotation is ignored (a box's rotated corners stay within its widest side times 1.42, so widen x and z by `max(scale) * 0.21` when any rotation is not zero).
- Do (3): add both files to `mechapunk_layout` in the root `CMakeLists.txt`.
- Do (4): `docs/MODULES.md`: a module "asset-draws" (`AssetDraws.hpp`, `AssetDraws.cpp`, `Props.hpp`, `TrainLook.hpp`, `AssetDrawsTests.cpp`) and lines for the files in the file table; the same module in `scripts/context_budget.py`.
- Tests: new `tests/AssetDrawsTests.cpp` (add to `layout_tests`): `AssetDraws.EveryPropDrawsWithinAFewMeters` - every kind gives draws, all boxes, and `BoundsOf` lies within x, z +-4 m and y -0.1 to 7 m. `AssetDraws.TheCarDrawsItsWheelsAndHidesWhatIsHidden` - four draws of "models/metro/metro_wheelset.obj"; with `hidden` set for `Wheels` none; `twoCars` doubles the body draws and puts the second car's middle 13.6 m behind. `AssetDraws.AModelDrawsItsAccentGlowing` - two draws, the second with a glow.
- Check: build, ctest (ContextBudget passes).
- Open files: `app/Props.hpp`, `app/TrainLook.hpp`, `app/CityViewInternal.hpp` only by `rg -n "kCarOffsets" app/CityViewInternal.hpp`, `external/NEE/include/Transform.hpp`, the root `CMakeLists.txt` (the `mechapunk_layout` list), `tests/CMakeLists.txt` (the `layout_tests` list); the module tables only by `rg -n "metro-look" docs/MODULES.md scripts/context_budget.py` (add beside those lines).

#### REQ-260 (Open): W3 - The asset panels

- Status: Open (planned, dispatchable)
- Module(s): lab-assets (new)
- Save change: no
- Depends on: W2
- Do: new `app/AssetPanels.hpp/.cpp` (add the .cpp to `mechapunk-buildings` beside `LabPanels.cpp`), each function drawing ImGui widgets and true when a value changed: (1) `bool PropPanel(PropKind& kind, glm::vec3& tint);` - a combo of `PropKindName` for every kind, a `ColorEdit3` "tint". (2) in the header `struct RobotChoice { std::size_t outfit{0}; std::string_view face, jaw, ears, hair; RobotAct act{RobotAct::Standing}; bool animate{true}; };` and `bool RobotPanel(RobotChoice& choice);` - a combo over `sim::Outfits()`, named by style and suit; combos over the face, jaw, ears and hair designs of `sim::Designs()`, hair with "none"; a combo of `RobotAct` named by `RobotClipName`; a checkbox "animate". Lost parts, held items and colours are not shown by the robots yet, so they get no widgets. (3) `bool CarPanel(CarLook& look, bool& animate);` - checkboxes "turned" and "two cars"; `SliderFloat` "doors open" 0 to `kDoorSlideMeters`; a combo "lamps" (none, head, tail); `SliderInt` "seats" 0 to 30 and "standing" 0 to 40; `SliderFloat` "rolled (m)" 0 to 50, disabled while "animate" is checked; under a "Pieces" tree node a checkbox per `TrainPiece`, named by `TrainPieceName`, checked = shown. (4) `bool ModelPanel(const std::vector<std::string>& names, int& chosen, glm::vec3& color, glm::vec3& accentColor);` - a combo over `names` (with a text filter above it: `InputText` "filter", case-insensitive substring) and the two `ColorEdit3`s. (5) `void PartsList(const std::vector<AssetDraw>& draws, glm::vec3 size);` - the "Parts" list of decision 3 (count, size "%.2f x %.2f x %.2f m", then a line per draw in a child region 240 px high). (6) `docs/MODULES.md` and `scripts/context_budget.py`: a module "lab-assets" (`AssetDraws.hpp`, `AssetPanels.hpp`, `AssetPanels.cpp`, `LabPanels.hpp`).
- Tests: none (ImGui widgets); it builds with the lab.
- Check: build, ctest.
- Open files: `app/AssetDraws.hpp`, `app/LabPanels.hpp`, `app/LabPanels.cpp` (the ImGui style the lab's panels use), `app/Props.hpp`, `app/TrainLook.hpp`, `app/RobotMotion.hpp`, `sim/include/mechapunk/sim/Wardrobe.hpp`; the root `CMakeLists.txt` (the `mechapunk-buildings` list); the module tables by `rg -n "lab-panels" docs/MODULES.md scripts/context_budget.py`.

#### REQ-261 (Open): W4 - The lab shows every asset

- Status: Open (planned, dispatchable)
- Module(s): building-lab
- Save change: no
- Depends on: W3
- Do: (1) `enum class Asset { Building, Prop, Robot, MetroCar, Model };` and a member `asset_` (Building). At the top of the window (renamed from "Building generator" to "Lab"), a combo "asset" with "building", "prop", "robot", "metro car", "sculta model". Building shows the panels as today; any other shows its panel (W3) and `PartsList`, then the Light panel (keep that one for every asset). Changing the asset sets `dirty_` and re-aims the camera (decision 5) once the new draws are made: `camera_ = OrbitCamera(middle * kS, std::max(2.0F, 2.5F * largest) * kS);`. (2) State for each asset: `PropKind propKind_{PropKind::Bed}`, `vec3 tint_`, `RobotChoice robot_`, `CarLook car_`, `bool carAnimate_{false}`, `std::vector<std::string> modelNames_`, `int model_{0}`, the two model colours. `modelNames_` is filled once, the first time Model is chosen, from `std::filesystem::directory_iterator` over "models/deco" and "models/metro" (entries "deco/<name>" and "metro/<name>", sorted, `_accent` files left out); the draw's mesh is "models/" + entry + ".obj", its accent the "_accent.obj" next to it when `std::filesystem::exists`. Under the panel, the line "from assets/forma/<name>.forma". (3) Robot: the first time it is chosen, `RobotStore::Enqueue(loader, "robots")`, then `Poll` the loader and `Build(palette, 3)` each frame until it is true (`app/RobotStore.hpp`; add the robot sources that `mechapunk-robot-trial` lists to `mechapunk-buildings`). Each frame `Looks()->LookOf` the designs of the choice (the outfit's body parts and garments, the chosen face, jaw, ears and hair) gives the pieces of one `RobotToDraw`; `Crowds()->Update` with the camera and `kS` as the scale, then `Submit`, as `RobotCast::Submit` does. Its level of detail follows the zoom, as in the game. `PartsList` shows the names of the pieces and the robot's height, `kRobotHeight`. Without the store the panel says that the robot parts are missing. `Regenerate` for Building stays; for Prop, Metro car and sculta model: the asset's draws (W2), turned into batches the way it groups pieces today - by mesh and material (`palette.Get(color)`, or `GetGlowing(color, glow)` when the glow is not black); each transform's position and scale times `kS`. Meshes come from a cache `std::map<std::string, std::unique_ptr<Mesh>> meshes_`, loaded with `std::make_unique<Mesh>(gsl_lite::not_null{renderer_.Assets().ground}, path)` as `LoadOrnaments` does; one that fails to load is warned about once and left out. Glass draws go to `queue_.SubmitTransparentMesh` in `Render` with opacity 0.35 (keep them in their own list, not in `batches_`). The bounds for the camera and `PartsList`: `BoundsOf` widened by each mesh draw's `Mesh::GetBounds()` scaled by its transform. The tile grid stays (a 20 m square round the origin when the asset is not Building); the lot's street is drawn only for Building. (4) Animation: while "animate" is checked, each frame adds the frame's seconds (`glfwGetTime` difference) to the robot's clip time (`RobotClipTime`) or times 10 to `car_.rolled` (wrapped at 1000), and sets `dirty_`. (5) Night for the car: in the constructor add one `PointLight` (power 0.009, as the city's lamps) and one `SpotLight` (cutoff 14 degrees) far under the ground. In `Render`, for Metro car with daylight under 1, put them where `CarLightsOf({0,0,0}, {0,0,1}, car_.turned, kS)` says (the spot only with lamps Head), colours `{1.0, 0.8, 0.55}` and `{1.1, 1.05, 0.95}` times `1 - daylight`; otherwise back under the ground with colour 0 (a spot by its target equal to its position, as the street lamps by day). (6) The window title becomes "Mechapunk lab". The guide's lab paragraph: the lab shows a building of the kit or any asset - a prop, a robot, the metro car, a sculta model - with its generation options.
- Tests: none new (the draws are tested in W2).
- Check: build, ctest. Run `mechapunk-buildings.exe` from `build/build/Release` only if the user says the machine is free; otherwise say in the Outcome that the viewer was not looked at.
- Open files: `app/BuildingLab.cpp`, `app/AssetDraws.hpp`, `app/AssetPanels.hpp`, `app/RobotStore.hpp`, `app/RobotCrowds.hpp`, `app/RobotMotion.hpp`, `app/OrbitCamera.hpp`, `app/TrainLook.hpp`, `external/NEE/include/Mesh.hpp` (`GetBounds`); the guide only by `rg -n "The building lab" -A 4 docs/IMPLEMENTATION_GUIDE.md`.
