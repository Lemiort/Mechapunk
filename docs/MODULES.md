# Modules: what to open for a task

Mechapunk is split so that any one task fits a small model's context (about
57k tokens). A **module** is what a task needs open at once: its sources, the
headers it leans on, and its tests. Each is at most 25k tokens, leaving room
for the instructions, the guide's section and the work. Open one module, plus
`docs/IMPLEMENTATION_GUIDE.md` and the requirement's entry under
`docs/requirements/` for the step you are doing (grep `REQ-XXX`; read one
feature file, never every file), and nothing else unless a compile error
points elsewhere.

`scripts/context_budget.py` holds the list below and checks it (ctest runs it
as `ContextBudget`): every source file belongs to a module, no file is over
10k tokens, no module over 25k. Sizes are bytes / 3.5.

| Module | Tokens | Files |
|---|---:|---|
| world | 21k | `World.hpp`, `WorldInternal.hpp`, `World.cpp`, `Behaviour.cpp`, `Residents.cpp`, `WorldTests.cpp` |
| arrivals | 18k | `World.hpp`, `WorldInternal.hpp`, `Arrivals.cpp`, `WorldTests.cpp` |
| outings | 19k | `World.hpp`, `WorldInternal.hpp`, `Outings.cpp`, `WorldTests.cpp` |
| officer-patrols | 17k | `World.hpp`, `WorldInternal.hpp`, `BehaviourPatrols.cpp`, `WorldTests.cpp` |
| walks | 22k | `World.hpp`, `Trip.hpp`, `WorldInternal.hpp`, `Walks.cpp`, `Transit.cpp`, `TransitTests.cpp` |
| routes | 5k | `Ids.hpp`, `Route.hpp`, `Route.cpp`, `RouteTests.cpp` |
| elevators | 16k | `City.hpp`, `Route.hpp`, `Elevators.hpp`, `Elevators.cpp`, `ElevatorTests.cpp`, `NavigationTests.cpp` |
| boarding | 11k | `Timetable.hpp`, `Route.hpp`, `Boarding.hpp`, `Boarding.cpp`, `BoardingTests.cpp` |
| generation | 24k | `World.hpp`, `WorldInternal.hpp`, `Generation.cpp`, `City.hpp`, `City.cpp`, `Names.hpp`, `CityTests.cpp` |
| city-buildings | 24k | `City.hpp`, `CityInternal.hpp`, `CityApartments.cpp`, `CityBuildings.cpp`, `CityLookups.cpp`, `CityPlacement.cpp`, `HousingDemand.cpp`, `CityTests.cpp`, `CityHomesTests.cpp`, `CityWorkplacesTests.cpp`, `CityWorkplaceTypes.hpp` |
| city-rooms | 6k | `City.hpp`, `Random.hpp`, `Venues.hpp`, `CityRoomsTests.cpp` |
| metro-authority | 16k | `World.hpp`, `MetroAuthority.cpp`, `MetroAuthorityTests.cpp` |
| streets | 7k | `City.hpp`, `Streets.cpp`, `StreetsTests.cpp` |
| land | 13k | `City.hpp`, `Ids.hpp`, `Land.hpp`, `Land.cpp`, `LandTests.cpp` |
| seed-town | 9k | `City.hpp`, `SeedTownTests.cpp` |
| city-streets | 17k | `World.hpp`, `City.hpp`, `CityRouting.cpp`, `CityStreetTests.cpp` |
| city-styles | 12k | `City.hpp`, `City.cpp`, `CityStyle.cpp`, `CityStyleTests.cpp` |
| city-venues | 17k | `City.hpp`, `Random.hpp`, `Venues.hpp`, `World.hpp`, `CityVenueStyleTests.cpp` |
| validation | 23k | `World.hpp`, `Validation.cpp`, `Describe.cpp`, `ValidationTests.cpp` |
| guideway-validation | 13k | `Guideway.hpp`, `TrackLaying.hpp`, `City.hpp`, `ValidationGuideway.cpp` |
| route-validation | 19k | `World.hpp`, `Route.hpp`, `ValidationRoutes.cpp`, `ValidationRouteTests.cpp` |
| money | 24k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Economy.cpp`, `Money.cpp`, `EconomyTests.cpp` |
| settlement | 17k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Settlement.cpp` |
| property | 20k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Property.cpp`, `HousingTests.cpp` |
| founding | 22k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Founding.cpp`, `Banks.cpp`, `Corporations.cpp`, `BanksTests.cpp` |
| units | 20k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Units.cpp`, `VenueTests.cpp` |
| venue-firms | 21k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `VenueFirms.cpp`, `VenueFirmsTests.cpp` |
| statistics | 23k | `Economy.hpp`, `EconomyInternal.hpp`, `EconomyStatistics.cpp`, `Statistics.hpp`, `StatisticsInternal.hpp`, `Statistics.cpp`, `StatisticsChronicle.cpp`, `StatisticsConstruction.cpp` |
| statistics-transport | 3k | `StatisticsInternal.hpp`, `StatisticsTransport.cpp`, `LineLists.hpp` |
| careers | 22k | `World.hpp`, `Careers.hpp`, `Construction.hpp`, `Careers.cpp`, `Venues.hpp`, `Venues.cpp`, `CareersTests.cpp` |
| careers-wages | 10k | `World.hpp`, `Careers.hpp`, `CareersWagesTests.cpp` |
| careers-homes | 14k | `World.hpp`, `Careers.hpp`, `FreeHomes.hpp`, `CareersHomes.cpp`, `CareersHomesTests.cpp` |
| free-homes | 3k | `FreeHomes.hpp`, `FreeHomes.cpp`, `FreeHomesTests.cpp` |
| openings | 12k | `World.hpp`, `Openings.hpp`, `Openings.cpp`, `OpeningsTests.cpp` |
| careers-sites | 15k | `World.hpp`, `Careers.hpp`, `Construction.hpp`, `CareersSitesTests.cpp` |
| social | 20k | `World.hpp`, `Social.hpp`, `Social.cpp`, `SocialTests.cpp` |
| life-cycle | 21k | `World.hpp`, `Construction.hpp`, `LifeCycle.cpp`, `LifeCycleTests.cpp` |
| bodies | 21k | `Body.hpp`, `World.hpp`, `Body.cpp`, `BodyTests.cpp` |
| body-repairs | 11k | `Body.hpp`, `World.hpp`, `BodyRepairs.cpp` |
| metro | 21k | `Metro.hpp`, `Metro.cpp`, `Transit.cpp`, `MetroTests.cpp`, `TransitTests.cpp` |
| ride-memory | 6k | `RideMemory.hpp`, `Metro.hpp`, `RideMemory.cpp`, `RideMemoryTests.cpp` |
| transit-growth | 11k | `Metro.hpp`, `TransitGrowth.cpp`, `TransitGrowthTests.cpp`: when the metro opens and grows lines |
| guideway | 8k | `Guideway.hpp`, `Guideway.cpp`, `GuidewayTests.cpp` |
| track-laying | 17k | `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `TrackLaying.cpp`, `TrackLayingTests.cpp` |
| track-extension | 21k | `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `TrackExtension.cpp`, `TrackExtensionTests.cpp` |
| track-edits | 11k | `Guideway.hpp`, `TrackLaying.hpp`, `TrackEdits.cpp`, `TrackExtensionTests.cpp` |
| network-plan | 19k | `NetworkPlan.hpp`, `City.hpp`, `TrackLaying.hpp`, `NetworkPlan.cpp`, `TransitGrowthTests.cpp` |
| depot-track | 19k | `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `DepotTrack.cpp`, `DepotTrackTests.cpp` |
| track-paths | 16k | `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `TrackPaths.cpp`, `TrackPathsTests.cpp`, `TrackMarksTests.cpp` |
| timetable | 22k | `Guideway.hpp`, `Metro.hpp`, `Timetable.hpp`, `Timetable.cpp`, `TimetableTests.cpp` |
| timetable-queries | 14k | `Metro.hpp`, `Timetable.hpp`, `TimetableQueries.cpp`, `TimetableRideTests.cpp` |
| items | 24k | `Items.hpp`, `Items.cpp`, `ItemTests.cpp`, `Ids.hpp`, `Random.hpp`, `City.hpp`, `World.hpp`, `Save.hpp`, `CityWorkplaceTypes.hpp` |
| wardrobe | 10k | `Wardrobe.hpp`, `Wardrobe.cpp`, `WardrobeTests.cpp` |
| stocking | 24k | `CityStocking.cpp`, `ItemTests.cpp`, `Items.hpp`, `Ids.hpp`, `Random.hpp`, `City.hpp`, `World.hpp`, `Save.hpp`, `CityWorkplaceTypes.hpp` |
| saves | 17k | `Save.hpp`, `Save.cpp`, `Migrations.hpp`, `Migrations.cpp`, `SaveTests.cpp`, `SaveFixtureTests.cpp` |
| settings | 18k | `Settings.hpp`, `Settings.cpp`, `SettingsTests.cpp` |
| basics | 4k | `GameTime.hpp`, `Ids.hpp`, `Random.hpp`, `Weather.hpp`, `GameTime.cpp`, `Random.cpp`, `Weather.cpp`, `RandomTests.cpp`, `WeatherTests.cpp` |
| runner | 16k | `World.hpp`, `main.cpp`, `SpeedReport.hpp` |
| speed-report | 1k | `SpeedReport.hpp`, `SpeedReport.cpp`, `SpeedReportTests.cpp` |
| view-core | 24k | `CityView.hpp`, `CityViewInternal.hpp`, `CityView.cpp`, `CityStatic.cpp` |
| view-picking | 12k | `CityView.hpp`, `CityViewInternal.hpp`, `CityPicking.cpp`, `PickChoice.hpp`, `PickChoiceTests.cpp` |
| view-lights | 18k | `CityView.hpp`, `CityViewInternal.hpp`, `CityLights.cpp`, `CitySky.cpp`, `CityInteriorsLights.cpp`, `SkyLights.hpp` |
| view-massing | 16k | `CityView.hpp`, `CityViewInternal.hpp`, `CityMassing.cpp`, `BuildingPlan.hpp`, `KitLook.hpp` |
| site-style | 13k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `City.hpp`, `SiteStyleTests.cpp` |
| view-robots | 21k | `CityView.hpp`, `CityViewInternal.hpp`, `CityRobots.cpp`, `Metro.hpp` |
| view-drivers | 20k | `CityView.hpp`, `CityViewInternal.hpp`, `CityDrivers.cpp`, `Metro.hpp` |
| floor-rooms | 24k | `FloorRooms.hpp`, `FloorRooms.cpp`, `FloorRoomsTests.cpp`, `Interior.hpp`, `InteriorCut.hpp`, `BuildingKit.hpp`, `LabPlan.hpp`, `Props.hpp`, `City.hpp` |
| plan-ways | 21k | `PlanWays.hpp`, `PlanWays.cpp`, `PlanWaysTests.cpp`, `PlanDetours.hpp`, `Interior.hpp`, `LabPlan.hpp`, `KitPlan.hpp` |
| plan-detours | 7k | `PlanDetours.hpp`, `PlanDetours.cpp`, `PlanWays.hpp`, `LabPlan.hpp` |
| view-metro | 24k | `CityView.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`, `CityMetro.cpp`, `CityDepots.cpp`, `Metro.hpp` |
| station-roofs | 13k | `CityStationRoofs.cpp`, `CityView.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`: the glass panel over each platform's canopy, drawn every frame from its platform frame |
| view-routes | 17k | `CityView.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`, `CityRoutes.cpp`, `Route.hpp`, `Interior.hpp` |
| route-walks | 24k | `RouteWalks.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`, `Interior.hpp`, `Route.hpp`, `RouteWalksTests.cpp`, `WaySources.hpp` |
| view-tracks | 19k | `CityView.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`, `CityTracks.cpp`, `Guideway.hpp` |
| view-interiors | 22k | `CityView.hpp`, `CityViewInternal.hpp`, `CityInteriors.cpp`, `Interior.hpp`, `InteriorCut.hpp`, `InteriorCut.cpp` |
| floor-ways | 14k | `Interior.hpp`, `InteriorCut.hpp`, `FloorRooms.hpp`, `PlanWays.hpp`, `LayoutTests.cpp`, `WaySources.hpp`, `InteriorCutTests.cpp` |
| building-kit | 24k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `BuildingKitInternal.hpp`, `BuildingKit.cpp`, `BuildingStyles.cpp`, `BuildingKitTests.cpp` |
| kit-corners | 10k | `BuildingKit.hpp`, `KitCorners.cpp`, `KitCornerTests.cpp`, `InteriorWindows.hpp`, `InteriorWindowLook.hpp`, `InteriorWindowLook.cpp`, `InteriorWindow.fsh`: panorama panes that turn an outside corner, and the glazing their hall ends in |
| building-features | 18k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `BuildingKitInternal.hpp`, `BuildingFeatures.cpp`, `MassingTests.cpp` |
| building-ornaments | 21k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `BuildingKitInternal.hpp`, `BuildingOrnaments.cpp` |
| building-windows | 15k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `BuildingKitInternal.hpp`, `BuildingWindows.cpp` |
| building-lab | 19k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitLook.hpp`, `BuildingLab.cpp` (the viewer: its window, camera and the building generator), `GameRenderer.hpp`, `OrbitCamera.hpp`, `LabLines.hpp`, `LabPanels.hpp`, `UserData.hpp` |
| lab-lines | 2k | `LabLines.hpp`, `LabLines.cpp`, `LabVertex.hpp` |
| game-kit | 23k | `BuildingKit.hpp`, `KitPlan.hpp`, `BuildingPlan.hpp`, `PlanRooms.hpp`, `KitLook.hpp`, `KitLook.cpp`, `BuildingPlan.cpp`, `PlanRooms.cpp`, `BuildingPlanTests.cpp`, `PlanFitsShellTests.cpp` |
| lab-panels | 6k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPanels.hpp`, `LabPanels.cpp` |
| lab-plan | 13k | `KitPlan.hpp`, `KitFloorplate.hpp`, `LabPlan.hpp`, `LabInteriorPlan.cpp` |
| lab-interior | 18k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabInterior.hpp`, `LabPlan.hpp`, `LabInteriorWalls.cpp`, `LabInteriorTests.cpp` |
| lab-rooms | 12k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPlan.hpp`, `LabFurnish.hpp`, `LabInteriorRooms.cpp` |
| lab-work | 22k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `LabInterior.hpp`, `LabPlan.hpp`, `LabWorkGrid.hpp`, `LabTowerHomes.hpp`, `LabMall.hpp`, `LabInteriorWork.cpp`, `LabWorkInteriorTests.cpp` |
| lab-mall | 12k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `LabPlan.hpp`, `LabWorkGrid.hpp`, `LabMall.hpp`, `LabInteriorMall.cpp` |
| lab-shops | 11k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPlan.hpp`, `LabFurnish.hpp`, `LabInteriorShops.cpp` |
| lab-tower | 14k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `LabPlan.hpp`, `LabWorkGrid.hpp`, `LabTowerHomes.hpp`, `LabInteriorTower.cpp` |
| lab-work-rooms | 12k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPlan.hpp`, `LabFurnish.hpp`, `LabInteriorWorkRooms.cpp` |
| lab-homes | 7k | `LabPlan.hpp`, `LabInteriorHomes.cpp` |
| boot-assets | 5k | `BootAssets.hpp`, `BootAssets.cpp`, `ModelStoreTests.cpp`: the boot's CPU half - the texture decodes and model imports enqueued on NEE's loader, held by role until the main thread consumes them |
| rendering | 22k | `GameRenderer.hpp`, `GameRenderer.cpp`, `SelectionOutline.hpp/.cpp`, `Finish.hpp`, `Props.hpp`, `Props.cpp`, `ModelSet.hpp`, `Rain.hpp`, `Rain.cpp`, `OrbitCamera.hpp` |
| palette | 2k | `MaterialPalette.cpp` |
| interior-windows | 14k | `InteriorWindows.hpp`, `InteriorWindows.cpp`, `InteriorWindowLook.hpp`, `InteriorWindowLook.cpp`, `InteriorWindowTests.cpp`, `InteriorWindow.vsh`, `InteriorWindow.fsh`, `make_interior_atlas.py` |
| ui | 18k | `main.cpp`, `Game.hpp`, `GameWindow.cpp`, `GameSelection.cpp`, `GamePanels.cpp`, `GameLookAt.cpp`, `SimulationHost.hpp`, `Platform.hpp` |
| simulation-host | 14k | `PublishPolicy.hpp`, `SimulationHost.hpp`, `SimulationHost.cpp`, `PublishPolicyTests.cpp`, `SimulationHostTests.cpp` |
| dressing | 6k | `Dressing.cpp`, `ValidationItems.cpp`, `Wardrobe.hpp`, `DressingTests.cpp` |
| robot-motion | 2k | `RobotMotion.hpp/.cpp`, `RobotMotionTests.cpp` |
| robot-cast | 2k | `RobotCast.hpp/.cpp` |
| robot-look | 3k | `RobotLook.hpp/.cpp`, `RobotLookTests.cpp` |
| robot-store | 3k | `RobotStore.hpp/.cpp` |
| robot-pictures | 4k | `RobotPictures.hpp/.cpp`, `RobotPicturesTests.cpp` |
| robot-assets | 8k | `RobotAssets.hpp`, `RobotAssets.cpp`, `RobotAssetsTests.cpp` |
| robot-crowds | 4k | `RobotCrowds.hpp`, `RobotCrowds.cpp`, `RobotCrowdsTests.cpp` |
| robot-pack | 9k | `scripts/pack_robot_parts.py`, `make_robot_clips.py` |
| quality | 5k | `scripts/quality_limits.json`, `coverage.py`, `speed_check.py`, `tests/quality_scripts_test.py`: the limits on coverage, fps, simulation speed and memory, and their checks |
| robot-trial | 6k | `tools/robot_trial/main.cpp`, `Figures.hpp`, `Figures.cpp`, `RobotCrowds.hpp` |
| startup | 9k | `Startup.hpp`, `Startup.cpp`, `UserData.hpp`, `Platform.hpp`, `UserDataTests.cpp` |
| loading-screen | 1k | `LoadingScreen.hpp`, `LoadingScreen.cpp` |
| menu | 7k | `MainMenu.hpp`, `MainMenu.cpp`, `MenuTests.cpp` |
| pause-menu | 3k | `PauseMenu.hpp`, `PauseMenu.cpp`, `GamePause.cpp`, `PauseMenuTests.cpp` |
| graphics-settings | 9k | `GraphicsSettings.hpp`, `GraphicsSettings.cpp`, `GraphicsSettingsTests.cpp` |
| updater | 21k | `Updater.hpp`, `Updater.cpp`, `UpdateFiles.hpp`, `UpdateApply.hpp` (the kit's, `tools/updater/`), `Process.hpp` (the kit's, `tools/updater/`), `main.cpp` (the updater exe's, `tools/updater/`), `UpdateVersionTests.cpp`, `UpdateFilesTests.cpp`, `UpdateApplyTests.cpp` |
| ui-theme | 5k | `UiTheme.hpp`, `UiTheme.cpp`, `UiPanels.cpp` |
| body-lists | 2k | `BodyLists.hpp`, `BodyLists.cpp`, `BodyListsTests.cpp` |
| route-lists | 2k | `RouteLists.hpp`, `RouteLists.cpp`, `RouteListsTests.cpp` |
| sockets | 1k | `Sockets.hpp`, `SocketsTests.cpp` |
| metro-models | 5k | `export_forma.py`, `MetroModelTests.cpp` (the car's models in `assets/forma/metro_*.forma`, task T1) |
| view-navigation | 13k | `CityView.hpp`, `CityViewInternal.hpp`, `CityNavigation.cpp`, `LabVertex.hpp` (the City panel's Navigation box: streets, robots' walks, the open floor's ways and spots, stairs, drawn by `LabLines` in `GamePanels.cpp`) |
| object-list | 6k | `ObjectList.hpp/.cpp` (every object the viewer shows, its group, name and whether the game uses it), `ObjectListTests.cpp` |
| metro-draws | 11k | `MetroDraws.hpp/.cpp`, `TrainLights.hpp` (what the depots, stations and station roofs are made of, shared by the city view and the viewer; the viewer's samples of the metro and its train), `MetroDrawsTests.cpp` |
| object-draws | 6k | `ObjectDraws.hpp/.cpp` (what an object draws, as plain data the city view and the viewer share: furniture, parts, props, signs, building sites, parks), `ObjectDrawsTests.cpp` |
| lab-building | 4k | `LabBuilding.hpp/.cpp` (the viewer's building drawn as the game draws it, cut open at a floor), `ModelCache.hpp/.cpp` (models loaded when first wanted, missing ones named once) |
| object-view | 5k | `ObjectView.hpp/.cpp` (one object on the ground with a grid of meters), `PlaceholderItems.hpp/.cpp`, `StreetLamp.hpp`, `ViewerOptions.hpp/.cpp`, `ObjectViewTests.cpp` |
| object-panels | 3k | `ObjectPanels.hpp/.cpp` (the list, filter and states), `BuildingLab.hpp`, `ViewerMain.cpp` (arguments, window) |
| robot-editor | 5k | `RobotEditor.hpp/.cpp` (the viewer's robot: its parts read on demand, drawn alone, and its panel) |
| lab-levels | 3k | `LabLevels.hpp/.cpp` (the medium and simple building in the viewer), `ObjectLevels.hpp/.cpp` (the level switch), `LevelInfo.hpp`, `ObjectLevelsTests.cpp` |
| loose-parts | 3k | `LooseParts.hpp/.cpp` (a body part or garment as a thing of its own on the ground), `LoosePartsTests.cpp` |
| view-parks | 2k | `ParkPlan.hpp/.cpp` (where parks stand, by square, made again only beside changed lots), `ParkPlanTests.cpp` |
| kit-plans | 4k | `KitPlans.hpp/.cpp` (what buildings about to be drawn look like, on all cores), `SimpleBuilding.hpp`, `KitLook.hpp` |
| shop-signs | 3k | `ShopSigns.hpp/.cpp`: where the neon signs of the ground floor's shops hang, over their doors |
| building-levels | 5k | `BuildingLevel.hpp/.cpp` (which level at which distance), `BuildingBatches.hpp/.cpp` (a building's batches, with and without trim), `TrackCells.hpp/.cpp` (viaducts and rails by square, beams from afar), `BuildingLevelTests.cpp`, `BuildingBatchesTests.cpp` |
| facade-kinds | 5k | `FacadeKinds.hpp/.cpp` (the kinds of wall of a building, its walls and panes), `FacadeKindsTests.cpp` |
| facade-tiles | 6k | `FacadeTiles.hpp/.cpp` (the catalogue of `assets/textures/facades`), `FacadeExamples.hpp/.cpp` (the example wall and fingerprint of each tile), `FacadeTilesTests.cpp` |
| simple-buildings | 9k | `SimpleBuilding.hpp/.cpp` (a building as tiled walls and a few boxes for far views, with its lit windows), `WindowMap.hpp/.cpp` (the panes of all simple buildings as textures), `SimpleBuildingTests.cpp`, `WindowMapTests.cpp` |
| building-districts | 8k | `BuildingDistricts.hpp/.cpp` (simple buildings joined by squares of 400 m, and when a square is made again), `FacadeLook.hpp/.cpp` (the walls' material: tiles, rooms, window map; `SimpleFacade.vsh/.fsh`), `BuildingDistrictsTests.cpp` |
| facade-bake | 6k | `tools/facade_bake/` (makes the tiles: `mechapunk-facade-bake --out`, `--check`) |
| metro-infra | 6k | `InfraLook.hpp`, `InfraLook.cpp`, `CityMetroInternal.hpp`, `ModelSet.hpp`, `InfraLookTests.cpp` (the viaduct, rails, piers, canopies, benches, sign posts and buffer stops as sculta models, `assets/forma/metro_*.forma`; placed from `CityMetro.cpp`, `CityTracks.cpp`, `CityDepots.cpp` through `CityView::AddInfra`) |
| metro-look | 9k | `TrainLook.hpp`, `TrainLook.cpp`, `CityTrains.cpp`, `Sockets.hpp`, `MetroModelTests.cpp` (the car as drawn, task T3; turning wheelsets and where the lamps stand; the lamps are lit in `CityLights.cpp`) |
| train-models | 6k | `TrainModels.hpp/.cpp` (the cars of a picture queued, seats and closed doors joined, unseen cars left out), `JoinedCopies.hpp/.cpp`, `TrainLook.hpp`, `JoinedCopiesTests.cpp` |
| shadow-reach | 1k | `ShadowReach.hpp/.cpp` (whether a picture shows a moving thing or its shadow), `ShadowReachTests.cpp` |
| line-lists | 2k | `LineLists.hpp`, `LineLists.cpp`, `LineListsTests.cpp` |
| organization-lists | 3k | `OrganizationLists.hpp`, `OrganizationLists.cpp`, `OrganizationListsTests.cpp` |
| project-lists | 4k | `ProjectLists.hpp`, `ProjectLists.cpp`, `ProjectListsTests.cpp` |
| inspector | 19k | `Inspector.hpp`, `Inspector.cpp`, `Links.hpp`, `Links.cpp`, `InspectorInternal.hpp`, `InspectorOrganization.cpp`, `InspectorGang.cpp` |
| line-pages | 5k | `InspectorLine.cpp`, `InspectorInternal.hpp`, `Links.hpp`, `LineLists.hpp`, `Inspector.hpp` |
| robot-pages | 11k | `InspectorRobot.cpp`, `InspectorInternal.hpp`, `Links.hpp`, `Inspector.hpp` |
| project-pages | 6k | `InspectorProject.cpp`, `InspectorInternal.hpp`, `Links.hpp`, `ProjectLists.hpp`, `Inspector.hpp` |
| chronicle-pages | 9k | `InspectorHistory.cpp`, `InspectorChronicle.cpp`, `ChroniclePagesInternal.hpp`, `InspectorInternal.hpp`, `Links.hpp`, `ChronicleLists.hpp`, `Inspector.hpp` |
| gangs | 18k | `Gangs.hpp`, `Gangs.cpp`, `GangFounding.cpp`, `GangRosterTests.cpp`, `GangCrimeTests.cpp`, `GangGrowthTests.cpp` |
| gang-officer | 7k | `Gangs.hpp`, `GangOfficerTests.cpp` |
| staged | 4k | `Staged.hpp`, `Staged.cpp`, `StagedTests.cpp`: hand-built minimal scenes for seed-independent tests (`World::Staged`) |
| staged-crime | 6k | `Staged.hpp`, `StagedCrimeTests.cpp`: fights, robberies, arrests, patrols, gangs joined and left, rap sheets, gang outings on staged scenes |
| staged-life | 5k | `Staged.hpp`, `StagedLifeTests.cpp`: friendships, rivalries, a close friend's pull, a week of clocking in and resting, needs filled at venues |
| staged-city | 9k | `Staged.hpp`, `StagedCityTests.cpp`: what construction raises and when, rents, banks, move-out, zoning and growth told, on staged towns |
| functional | 4k | `Functional.hpp`, `Functional.cpp`, `CityHousingClaims.cpp`, `MetroGrowthClaims.cpp` (tests/functional): claims about whole generated cities, held on a share of seeds 1-20; `ctest -L functional` |
| selection | 4k | `Selection.hpp`, `GameSelection.cpp`, `SelectionTests.cpp`: what a click or a link selects |
| street-door | 11k | `StreetDoor.hpp`, `StreetDoor.cpp`, `PlanWays.hpp`, `InteriorCut.hpp`, `BuildingOrnaments.cpp`: the front door drawn where the robots step out |
| neon-lights | 1k | `NeonLights.hpp`, `NeonLightsTests.cpp`: which light shines for which sign as buildings come and go |
| lot-box | 2k | `LotBox.hpp`, `CityPicking.cpp`, `LotBoxTests.cpp`: a building's lot in the world and the box a click meets it by |
| worker-load | 1k | `WorkerLoad.hpp`, `WorkerLoadTests.cpp`: a slow load on its own thread, its steps and its failure |
| save-pickup | 1k | `SavePickup.hpp`, `SavePickupTests.cpp`: the old save's one-time move to the user data directory |
| boot-tests | 5k | `BootAssets.hpp`, `BootAssetsTests.cpp`: the boot's files loaded, a required and an optional one missing |
| boot-gl-tests | 7k | `LoadingScreen.hpp`, `Startup.hpp`, `tests/BootTests.cpp` (the start of a game, in a hidden window) |
| building-doors | 11k | `BuildingKitInternal.hpp`, `BuildingDoors.cpp`, `StreetDoor.cpp`, `StreetFront.hpp/.cpp`: the doors of the ground floor on the street, built into its wall; where one can stand between the pillars |
| life-rules | 15k | `Staged.hpp`, `World.hpp`, `LifeRulesTests.cpp`: needs, wear in a fight, newcomers, late commuters, walk rounding, owners never fired |
| city-rules | 11k | `City.hpp`, `Land.hpp`, `CityRulesTests.cpp`: lots and frontages refused, empty units, malls, floors and cores, station track, the redevelopment draws |
| facade-rules | 5k | `BuildingKit.hpp`, `SignAds.hpp`, `FacadeRulesTests.cpp`: walls, roofs, window rhythm, lit windows, posters |
| place-rules | 10k | `InteriorCut.hpp`, `FloorRooms.hpp`, `PlanWays.hpp`, `WaySources.hpp`, `PlaceRulesTests.cpp`: robots at furniture, homes on bays, ways out, the station roof, gang colours |
| gang-lists | 5k | `GangLists.hpp`, `GangLists.cpp`, `GangListsTests.cpp` |
| chronicle-lists | 9k | `ChronicleLists.hpp`, `ChronicleLists.cpp`, `ChronicleListsTests.cpp` |
| chronicle | 20k | `Chronicle.hpp`, `Chronicle.cpp`, `ChronicleTests.cpp`, `StagedCityTests.cpp` (growth told), `World.hpp` |
| construction-rules | 2k | `ConstructionRules.hpp`, `ConstructionRules.cpp` |
| zoning | 9k | `Construction.hpp`, `Zoning.cpp`, `StagedCityTests.cpp` (zoning scene) |
| construction | 24k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionTests.cpp` |
| construction-plots | 21k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionPlotsTests.cpp` |
| construction-demand | 20k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionDemandTests.cpp` |
| site-office | 21k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `SiteOfficeTests.cpp` |
| site-supplies | 20k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `SiteSuppliesTests.cpp` |
| construction-counters | 20k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionCountersTests.cpp` |
| construction-workplaces | 21k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionWorkplacesTests.cpp` |
| construction-homes | 21k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionHomesTests.cpp` |
| construction-floors | 20k | `Construction.hpp`, `ConstructionFloors.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionTests.cpp` |
| construction-demolition | 23k | `Construction.hpp`, `ConstructionDemolition.cpp`, `ConstructionRules.hpp`, `World.hpp`, `StagedCityTests.cpp` (the move-out scene) |
| construction-redevelopment | 24k | `Construction.hpp`, `ConstructionRedevelopment.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionRedevelopmentTests.cpp` |
| construction-sites | 16k | `Construction.hpp`, `ConstructionSites.cpp`, `ConstructionRules.hpp`, `World.hpp` |
| construction-workplace-redevelopment | 24k | `Construction.hpp`, `ConstructionWorkplaceRedevelopment.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionWorkplaceRedevelopmentTests.cpp` |

### Simulation library (`sim/`, namespace `mechapunk::sim`)

Every `World` member is implemented in one of several source files, by
topic. Helpers shared between those files live in a private
`*Internal.hpp` next to them; helpers used by one file stay in its
anonymous namespace. `docs/MODULES.md` says which files to open for a task.

| File | What lives there |
| --- | --- |
| `World.hpp` | `Robot`, `WorldState`, `EventKind`/`SimEvent`, gangs (`Gang`, `Stance`), the chronicle (`ChronicleEntry`, declared in `Chronicle.hpp`), the `World` class (every member, grouped by the file implementing it) |
| `World.cpp` | Construction, `FromState`, `Step` (the midnight order), `RunFor`, `UpdateNeeds`, `IsGuestTrip`, `WalkOf` |
| `Behaviour.cpp` | A robot's day: commutes (`ScheduleNextCommute`, `NextShiftStart`, `MaxCommuteLead`), `PlanAtHome`, `IsDayOff`, `LatestHomeTick` |
| `Arrivals.cpp` | A robot's arrival: `Act` (acting when its time comes) and `Arrive` (what a walk's end does) |
| `Outings.cpp` | `Decide`: where a robot goes in its time off (the venues scored by relief, walk, price and company) |
| `BehaviourPatrols.cpp` | An officer on shift: `NextPatrolAt`, `Patrol` (which venue an officer walks out to, and back) |
| `Walks.cpp` | `StartWalk`: the trip a robot sets off on (walk or metro, the fare, the ride's fields, the route's steps, the `Departed` event) |
| `Generation.cpp` | `World::Generate`, `AssignDorm`, `AssignJob`, robot names |
| `Residents.cpp` | `RentOf`, `ResidentsOf`, `CountResidents`, `CollectRent` |
| `Describe.cpp` | `Describe`, `DescribeRoom`: event and room text |
| `Validation.cpp` | `ValidateWorldState` |
| `ValidationGuideway.cpp` | `ValidateGuideway`: the track's segments, crossings and platforms and the metro lines' cycles and depots, checked on load |
| `ValidationRoutes.cpp` | `ValidateRoutes`: the steps of a robot's saved trip, that they join up to the walk it is in and name only what the city has |
| `City.hpp/.cpp` | Streets, stations, buildings, rooms, `RoomKind`, `ApartmentClass`, `BuildingStyle`, free plots (`CityLot`, `City::lots`), `GenerateCity` |
| `CityApartments.cpp` | `ApartmentClassName`, `Sleeps`, `AreaOf`: what each apartment class gives, its name, how many robots it sleeps and how large it is; moved out of `City.cpp` unchanged to keep the generation module small |
| `CityLookups.cpp` | `City::FindBuilding` and the `RoomIndex` declared in `City.hpp` (`Find`, `RoomsOfKind`): finding a building and rooms in the city; moved out of `City.cpp` unchanged to keep the generation module small |
| `CityPlacement.cpp` | `RandomNodeInColumns`, `Centrality`, `Urbanity`, `Lerp`: where the buildings stand and how tall they rise - picking an intersection with a free corner, measuring how central a node and how urban a city is, and drawing floors and jobs between them; moved out of `City.cpp` unchanged to keep the generation module small (task X, step X4) |
| `CityRouting.cpp` | `RoutePlanner`: Dijkstra distances and shortest paths between the grid's intersections, cached per origin; moved out of `City.cpp` unchanged to keep the generation module small |
| `CityStyle.cpp` | `StyleOf`: the styles each kind of building may have (with the floors each needs and its weight), and the hash of a building's id, kind and floor count that picks one |
| `architect/` (`sim/include/mechapunk/sim/architect/`, `sim/src/architect/`) | The architect group (task S3, moved from `app/` in S3b, namespace `mechapunk`, no glm): the styles' tables (`BuildingStyles.cpp`) and the floor plans (`KitPlan.hpp`, `KitFloorplate.hpp`, `LabPlan.hpp`, `LabTowerHomes.hpp`, `LabMall.hpp`, `LabWorkGrid.hpp`; `LabInteriorPlan.cpp`, `LabInteriorWork.cpp`, `LabInteriorTower.cpp`, `LabInteriorMall.cpp`, `LabInteriorHomes.cpp`), so the sim can take its rooms from them; and `PlanRooms.hpp`/`PlanRooms.cpp` (`HomesOfFloor`, `RoomsOfPlan`: which of a floor's units are the homes and stores it holds, cut to the frames the view draws, task S5b; the workplaces' plan reads `WorkplacePlanParams`, `WorkspaceZonesOfFloor`, `WorkspaceCapacity` and `WorkplaceJobsEstimate` of task S5c, with a file-local copy of the plate helpers the view-frame cap reads until S6c); the pieces, walls and furniture stay in the game |
| `Venues.hpp/.cpp` | `VenueRules` per venue kind (hours, price, effects, capacity), `StaffRules` (also police and crew rooms, and a site's office), `FindStaffRules`, `StaffPerShift`, `JobsAt`, `ShiftSlot` |
| `Careers.hpp/.cpp` | Wages, promotions, firing, `ReviewJobs`, `JobShift`, `JobKey` |
| `Openings.hpp/.cpp` (private) | `FindOpenJobs` (a site's office is an opening, its other rooms are not) and `Openings`, the lists a night's review of jobs shares |
| `CareersHomes.cpp` | `ReviewHomes`: eviction, moving up, friends moving in together |
| `Gangs.hpp` | Gangs (`Stance`, `GangRelation`, `Gang`) |
| `Chronicle.hpp` | The saved story (`ChronicleEntry`, `kChronicleCap`) |
| `Chronicle.cpp` | `World::Chronicle`: which events `Emit` keeps in the chronicle |
| `Construction.hpp` | The buildings going up (`Project`: the building, its owner, the nights left, the floors done, the credits its site has paid for supplies and the shortage that started it, as `ProjectReason`) and `IsUnderConstruction`, which hiring, moving home and a newcomer's choice of home ask per room (task D, steps D2c and D2c2) |
| `Construction.cpp` | `World::ReviewConstruction`: a site's supplies counted into its cost, its floors and the site office on its ground floor, the finished site's office closing into an empty unit, the sites it started and ended counted into the day's books, and the shortage that starts a new one |
| `ConstructionFloors.cpp` | `World::RaiseFloor`: one floor of a site going up - the floor above those standing, read off the architect's plan at the height the site will reach, a habitat's homes and a workplace's workspaces alike; moved out of `Construction.cpp` to make room (task X, step X5a) |
| `ConstructionDemolition.cpp` | `World::ReviewDemolition`: one night of a demolition - the building's venue rooms closed, its residents moved out the way an eviction moves them, a gang's turf on it cleared, the notice counted down, and once the notice has run and the building holds nobody its floors taken down until the building is gone and its plot is free; moved out of `Construction.cpp` to make room (task S7b) |
| `ConstructionSites.cpp` | `World::NodesInOrder` and `World::StartSite`: the nodes in the order construction tries them and a new habitat or workplace site on the first node whose frontage the lot fits; `World::StartRedevelopmentSites`: the Build sites of redevelopments whose demolition ended its nights, each on the erased building's entrance node on no plot; moved out of `Construction.cpp` and `ConstructionRedevelopment.cpp` to make room (task V3, step AI1) |
| `ConstructionWorkplaceRedevelopment.cpp` | `World::ReviewWorkplaceRedevelopment`: the owner's rule for workplaces - the wage bill where the habitat rule has rent, the oldest workplace whose owner sees a wage payback in rebuilding it goes down for a newer, higher Work Yard while jobs are short, at most one a night; the habitat rule's sibling (task AI) |
| `Zoning.cpp` | `ZoningOf`: the mean of the city's intersections - the middle homes stand west of and workplaces east of; moved out of `Construction.cpp` to keep that module small (task S5b) |
| `Economy.hpp` | Organizations, loans, emissions, `DayCounters`, `DailyStats` |
| `Economy.cpp` | `SetCredits` (tests), `ValidateEconomy` |
| `Founding.cpp` | `FoundEconomy` (organizations, owners, starting money), `IndexEconomy` |
| `Money.cpp` | Accounts and all money movement: `Pay`, `ChangeMoney`, `Lend`, `Withdraw`, `PayBill`, `PayOrBorrow`, `Sell`, `PayWage`, budgets |
| `Units.cpp` | Prices and rents, `CloseUnit`, `OpenUnit`, `ReviewUnits`, `SetPrices` |
| `VenueFirms.cpp` | Robots founding venue firms, firms opening venues, `WindUpVenueFirms` |
| `Property.cpp` | `Transfer`, `Bequeath`, `TradeProperty` (sales, mortgages) |
| `Settlement.cpp` | `SettleEconomy`, `RunCityHall`, `SetPolicyRate` |
| `EconomyStatistics.cpp` | `RecordStatistics`, `GiniPerMille`, sector and emission names, and the builders employed at the site offices |
| `Social.hpp/.cpp` | Interests, bonds, memories (`MemoryKind`, `MemoryText`), talks, `Remember` (also counts daily statistics) |
| `LifeCycle.cpp` | Aging, wear, `Scrap` (with `Bequeath`), `AddNewcomer` (whose home skips a site's) |
| `Body.hpp/.cpp` | The five body parts (`BodyPart`, `PartState`, `Body`), which part of a robot `Part` names, and `CapBody`, the cap that holds the head and the torso to what its wear allows |
| `Transit.cpp`, `Metro.hpp/.cpp` | Trip planning, the metro network, timetable, trains, `PlanDriverRun` |
| `Guideway.hpp/.cpp` | The guideway graph (`TrackPoint`, `NodeSide`, `TrackEnd`, `TrackSegment`, `TrackCrossing`, `Platform`, `TrackMove`, `Guideway`) and what the graph answers: `LayLength`, `Straight`, `QuarterArc`, `PoseAt`, `NextMoves`, `Reversed`, `FindPath` (task N, step N1) |
| `Items.hpp/.cpp` | Items as saved objects (`Item`, with the `design` a body part or a garment names, `ItemKind`, `Material`, `Quality`, `ItemPlace`), a kind's rules (`RulesOf`), wear, price and the name the game shows (`WearOf`, `PriceOf`, `ItemName`), and the `ItemIndex` cache of where the city's items are (task P, step P1; the designs and the worn place, REQ-278) |
| `Wardrobe.hpp/.cpp` | The wardrobe's tables - the 77 designs (`Design`), the 19 suits (`Suit`) and the 64 outfits (`Outfit`), of which 60 are for new robots - and the look a robot is drawn with: `FindOutfit` matches a set of designs, `ChooseLook` draws each robot's look from a generator of its own (animated robots, REQ-278) |
| `CityStocking.cpp` | `StockCity` and `ToolOf`: the stream a city's stock is drawn from, the tool one shift seat of a workplace keeps, and the first stocking of a city - one stack or tool per room by kind; moved out of `Items.cpp` unchanged to keep the items module small (task X, step X4) |
| `Route.hpp/.cpp` | A robot's trip as the steps the simulation plans and books (`StepKind`, `RouteStep`) and what a route answers: `ArrivalTick`, `StepAt`, `Continuous` (task O, step O1) |
| `Weather.*`, `Random.*`, `GameTime.*`, `Ids.hpp` | As named |
| `Save.hpp/.cpp` | glaze JSON, enum names, the migration list, the oldest supported version, and `ParseSaveVersion` - the save head's version the menu's pre-check reads (decision 17) |
| `Migrations.cpp` | The migrations of supported versions (none now; version 30 is the oldest): append new ones here |

### Game (`app/`, namespace `mechapunk`)

| File | What lives there |
| --- | --- |
| `SimulationHost` | Runs the World on a worker thread; publishes an immutable `WorldFrame` when `PublishPolicy` says so (the game has read the last one; a pause, a step or a change of speed): `RobotFrame`s, shared `RobotSocial`, `RobotDirectory`, `EconomyFrame` (organizations, loans, emissions, history, room owners; shared by the frames of ten minutes), the projects (the buildings going up; refreshed at midnight, where the review that changes them runs), and `city` + `cityVersion` when rooms changed. |
| `CityView.hpp` | The `CityView` class: everything drawn |
| `CityView.cpp` | Construction, `UpdateCity` (redrawing buildings a project raised or dropped, `AddBuilding`/`RemoveBuilding`), `Submit` (the frame: robots, signs, trains, interior), picking, routes |
| `CityStatic.cpp` | Static batches: buildings, parks, street lamps, and the batches of one new building (`BatchStaticsFor`) |
| `CityMetro.cpp` | Track pieces for the depots, stations, stairs, platforms, `LegsOf`, `StationRoute` |
| `CityTrains.cpp` | `PlaceTrains`: every train of the timetable posed for `TrainModels` (task T3), doors sliding open at a stop, lamps at the cabs |
| `TrainLook.hpp`/`.cpp` | The car as drawn: its meshes, their colours, `CarDraws` (the shell, turned for the car behind, the door leaves, a seat at each seated place, the lamps) |
| `CityTracks.cpp` | The guideway drawn from the saved track (decks, rails, columns, bumpers), `TrainPoseOf`, `CarOnCycle` (each car posed on the cycle) |
| `RouteWalks.hpp` | The points of a robot's route from the guideway and a train's cars, over plain data: `PlatformFrameOf`, `StairsOf`, `NearerEnd`, `PlatformSpot`, `RiderCar`, `PlaceAboard`, `DoorFor` |
| `LineLists.hpp/.cpp` | Rows of the line and station pages: `FactsOf`, `PlatformsAt`, `LinesAt`, `LineName` |
| `InspectorLine.cpp` | The metro line page and the station page |
| `CityDepots.cpp` | Metro depots: the shed on a depot building's roof and the curve into it (`FindDepot`, `AddDepot`), the old shed beyond the edge, `DepotWay` |
| `CityMetroInternal.hpp` | Sizes and colors the metro's drawing shares |
| `CityRobots.cpp` | Spots in rooms, ways out of rooms, `RobotPosition`, `FollowWalk` |
| `CityDrivers.cpp` | Metro drivers: `PlanDriver`, `DriverPlacement`, `CabOf` |
| `CityInteriors.cpp` | The open floor: `ReplanOf`, `RoomsOn`, `SubmitInterior`, props, unit signs |
| `CityLights.cpp` | `AddLights`, `UpdateLights` |
| `CitySky.cpp` | `TowardSun`, `SkyAt`, `SkyLightOf`: the drawn sky (NEE's atmosphere model with a moon, stars, the city's glow and rain clouds), which the sun and sky lights follow |
| `CityViewInternal.hpp` | Constants and helpers shared by the `City*.cpp` files (colours, `Accent`, sizes) |
| `Interior.hpp` | The view's room plan types: `RoomPlan` (a room's tile, unit and spots), `Spot`, `Lamp`, `NavPoint`, the floor height |
| `BuildingKitInternal.hpp` | The lab's builder: a style's masses cut into floors on the lot's 1 m tiles, each floor built from elemental pieces (slabs, art deco piers and dark panels, sills, lintels, recessed glass, mullions, fins, decks, parapets, bolted-on AC units and pipes) along its tiles' outline |
| `BuildingKit.cpp` | `GenerateBuilding`: runs the builder |
| `BuildingOrnaments.cpp` | Where the ornaments go (portal, sunburst, robot masks, chevron friezes, vents), homes' framed windows (sash windows under stone lintels with bars low down; casements, steel panes, French doors, shutters) and air conditioners in windows and on walls at random, box fans, offices' panoramic glass; the meshes are modelled in sculta, `assets/forma/<name>.forma` exported to `assets/models/deco/<name>.obj`, and the lab fits each into its piece's box |
| `BuildingWindows.cpp` | The cyberpunk homes' windows (apartment slab, setback block, terraced; `HomeWindow`): glass pods, bands of glass with a sunshade and a lit line, slits deep in the concrete, square windows in deep concrete frames with shutters; two a building, by face or by tier |
| `BuildingFeatures.cpp` | Roof gear, signs, canopies, porticos, helipads; neon roof lines, blade signs, billboards, dishes and antennas (`CityMarks`); the docks, sawtooth roofs and chimneys of the industrial styles |
| `sim/src/architect/BuildingStyles.cpp` | The lab's 18 styles (`RulesOf`: lot sizes, floors, facade), their defaults, and `MassingOf`: what each architect puts on the lot (block, tower on a podium, wings, lobby, hall), and the art deco ziggurat steps at the top of each block; megatowers (`MegaTower`): one mass of bodies welded round a machine core, sharing one rhythm of tiers and louvred waists, each body's height set by where it stands and the tower's shape (`Ranks`: level, pyramid, ramp, spiral) |
| `BuildingLab.cpp` | `mechapunk-buildings`: one building of the kit on its lot, the tile grid and the street, every parameter in the UI, day/night, cutaway at any floor, a wireframe and block gizmos (hover a block to name it) |
| `LabInterior.hpp` | Interiors of the lab's buildings: `PlanInterior` (homes: the core through every floor, the corridor, a dorm's shared kitchens and shower rooms, shops and lobby, then homes cut on the facade's bays against the demand for each type; workplaces and venues: `PlanWorkInterior`) and `BuildInterior` (their pieces) |
| `sim/src/architect/LabInteriorPlan.cpp` | The architect: core, corridor and shared rooms first, then each strip of bays a bounded knapsack of the home types still wanted; bays left make homes bigger, big homes on the corners |
| `sim/src/architect/LabInteriorHomes.cpp` | The rooms of each home type (studio, one to three bedrooms) and of a dorm's shower room (toilet and shower cubicles), each room with a least and a most width, so wide homes get more rooms and deep ones rows of dining, dressing rooms and studies, never long thin rooms |
| `LabInteriorRooms.cpp` | The furniture, room by room in each unit's frame (bathroom, kitchen, living room, bedroom, dorm room, shared kitchen, shower room, shop, lobby), placed only where it fits; the furniture is sculta meshes with lit `_accent` parts |
| `LabFurnish.hpp` | The furniture placer shared by homes and workplaces: a unit's frame, pieces only where they fit, ways along open zones' inner sides, nothing tall against a window |
| `sim/src/architect/LabInteriorWork.cpp` | The architect of workplaces and venues (offices, mall, mini-market, police station, hospital, shed, factory, warehouse, cinema, theater): the core where all floors overlap, a bar of closed rooms beside it (restrooms, meeting rooms, cells, treatment rooms, stock rooms), the rest open zones by what the building does; halls as one room (a multiplex cut into screens, a theater's stage and auditorium), machine floors as plant; a tower of homes' podium, its floors of homes through `TowerHomes` |
| `sim/include/mechapunk/sim/architect/LabMall.hpp`, `sim/src/architect/LabInteriorMall.cpp` | A shopping centre's floors: a street behind the shops on the front, the atrium joining it to the doors, the core and restrooms on it, the anchors (supermarket, department store, cinema with foyer and screens), the food court with its kiosks, shops of a trade with stock rooms and back of house behind |
| `LabInteriorShops.cpp` | The furniture of shops of a trade (boutique rails, a cafe's or bar's counter, back bar, stools and tables, a kiosk's counter and kitchen) and of a mall's food court and street |
| `sim/include/mechapunk/sim/architect/LabWorkGrid.hpp` | A lab floor's tiles: which sides of a rectangle stand on an outside wall, the rectangle inside those walls |
| `sim/include/mechapunk/sim/architect/LabTowerHomes.hpp`, `sim/src/architect/LabInteriorTower.cpp` | The floors of a tower of homes: the core where the floors lay out best, corridors searched at every depth before and behind it (a spur from the core, a link beside it), homes cut out to the windows by `CutHomes`, wings with a corridor down the middle and turned homes, tenants' store rooms where no window is |
| `LabInteriorWorkRooms.cpp` | Workplaces' and venues' furniture on grids: desk pods, meeting tables, shelf gondolas and tills, wards, cells, workbenches and machines, racking with cross aisles, seat rows rising from a screen or stage with aisles |
| `scripts/export_forma.py` | Exports `assets/forma/*.forma` to `assets/models/deco/*.obj` with flat normals and box-projected UVs (without UVs the engine's tangents are zero and meshes render black) |
| `LabInteriorWalls.cpp` | Floor finishes, corridor walls with doors, party walls, the core's dog-leg stair and lift shafts |
| `LabPanels.hpp` / `LabPanels.cpp` | The lab's parameter panels: massing, interiors (demand per home type, dorm residents per shower and kitchen), storey, facade, roof |
| `LabLines.hpp` / `LabLines.cpp` | The lab's lines: block edges drawn over the lit frame, seen through (wireframe) or hidden behind the blocks' own depth (gizmos) |
| `Props` | Box models of every prop, and the poses robots take at a spot. |
| `Inspector` | The inspector window itself, the room page and the building page; a building going up says "Being built" with its site's link and lists its builders. |
| `InspectorRobot.cpp` | The robot's page in the inspector: what it is doing now, its needs, wear, money, bank and landlord, its gang, its home and work with the site it is building, the people it knows and what it remembers. |
| `Links.hpp/.cpp` | Clickable names in the inspector: `RoomLabel`, `ShowRoom`, `RoomLink`, `ShowRobot`, `RobotLink`. |
| `InspectorHistory.cpp` | The robot page's "History" section: the entries `EntriesAboutRobot` returns, newest first, each robot and room a link. |
| `InspectorChronicle.cpp` | The room page's and the building page's "What happened here" sections and the organization page's "History" section: the chronicle entries of that room, of any room of that building, or about that organization, newest first, each robot and (except on the room page) each room a link. |
| `ChroniclePagesInternal.hpp` | The helpers the two history files share: the scrolling table's flags and height, an entry's credits and what its kind reads as, so one entry reads alike on every page. |
| `ChronicleLists` | Which chronicle entries a history list shows: about a robot, room, building or organization, newest first, plus the Chronicle tab's filters (kind group, day range, name). |
| `ProjectLists` | Which rows a construction project's pages show: the builders of a site (robots whose job is its site office), the projects of an organization, the project on a building, and the lot a project stands on. |
| `InspectorProject.cpp` | The construction project's page in the inspector: what the site is raising and where, its owner, its progress as a bar, what it has cost so far and asks a night, the shortage that started it, and the builders at its office as a clipped table. |
| `Statistics` | Statistics window (T): Overview, Economy, Society, Property, Organizations, Central bank, Crime and Chronicle tabs, plots from `DailyStats`; the Chronicle tab and its filter controls (group buttons, day range, name box, held in `StatisticsView`) are drawn in `StatisticsChronicle.cpp`, and the Property tab's Construction section in `StatisticsConstruction.cpp`. |
| `StatisticsConstruction.cpp` | The Construction section of the Property tab: the by-day plots of the construction counters (step D5e2a's save change), the sites going up now (`WorldFrame::projects`), their facts - the last kept day's counters among them - and each one as a link to its project page. |
| `main.cpp` | The window and the start: the log's setup (the console plus a rotating file under the user's data directory, `SetupLogging`), GLFW, the GL context, `RunGame`. |
| `Game.hpp` | The `Game` class and the game's constants (window size, speeds, the test aid's rain); the bodies are split by topic into the files below. |
| `GameWindow.cpp` | The run loop, GLFW's callbacks, the keys and the held keys and mouse, the status messages, a failed simulation's logging. |
| `GameSelection.cpp` | The click's pick, opening a building on its floors, the floor keys, a selection chosen in the inspector, the followed robot kept in view. |
| `GamePanels.cpp` | Drawing a frame - the rain, the lights, the camera - and the City panel with its speed, save and "Force rain" test aids. |
| `GameLookAt.cpp` | The --look-at shots: each one's light and camera and saved file; the F12 screenshot. |
| `MainMenu.hpp/.cpp` | The main menu before any world exists (task AJ3): the splash cropped to fill the window, the name over the buttons in the title face (`theme::AddUiFont` at title size, the splash's neon fringing it), Continue - warning first when the save stands at a version outside the window (decision 17) -, New Game with its confirmation, Quit, the version in the corner. The pure parts (what the buttons do, what the confirmation's answer decides, what the save's version says) are header-inline for `MenuTests.cpp`. The update check (task AJ4) starts on a worker when the menu appears; while a newer version stands the Update button (task AJ5) downloads, verifies and stages it on a worker of its own, its line showing the state. A bare launch shows it; any argument skips it. |
| `Updater.hpp/.cpp` | The update check (task AJ4) and the download's flow (task AJ5, decision 15): `CompareVersions`, `ParseLatestRelease` and `AssetFileName` header-inline for `UpdateVersionTests.cpp`; `CheckLatestRelease` - the libcurl download of `releases/latest`, parsed with glaze and compared with the compiled-in version, silent on failure - and `DownloadAndStageUpdate` - the zip and its `.sha256` downloaded, the hash checked, the update staged. |
| `UpdateFiles.hpp` | The update's files (task AJ5, reworked by decisions 14 and 20): the tree's own SHA256, the staging (miniz extraction, marker), the updater exe's name for the spawn - the kit reads its own name from the process, so the constant is the game side's half of the contract - and decision 20's per-install layout: `UpdateFolderKey` (the install folder path's SHA256, first 16 hex), `UpdateDirectoryFor` (update/`<key>` under the user data directory, so two installs never share an update's files) and `SweepOldUpdateLayout` (the shared layout's leftovers go from the root). Header-only like `UserData.hpp` so `layout_tests` reads them without linking `Updater.cpp`. |
| `tools/updater/` | The updater kit, liftable as it stands (`README.md` beside it): `main.cpp` - the argv contract, the wait, the apply under the retry, the staging's cleanup once it lands - `UpdateApply.hpp`, the mirror, the self-replacement, `ApplyWithRetry` and `RemoveStaging` in plain std::filesystem with the own-exe name from its caller, and `Process.hpp`, the kit's one OS reading, the wait and the own-exe path. The game's side keeps the spawn glue (`Startup.cpp`), the per-install staging, the marker and the key (`UpdateFiles.hpp`) and the check (`Updater.cpp`). |
| `Platform.hpp` | The game's platform lines (decision 14): the folder its own exe runs from (the startup's working-directory guard) and the detached spawn of the updater exe. Header-only, Windows and POSIX branches; nothing else in the game reads an exe path or spawns a process - the download is libcurl in-process (decision 15), and the updater's wait rides its kit (`tools/updater/Process.hpp`). |
| `UserData.hpp` | Where the player's files live (task AJ): the user data directory under `%LOCALAPPDATA%`, the default save path, the log path (`LogFilePath`, read by `main.cpp`'s sink setup) and the UI ini paths - header-only, shared by the startup and the building lab (which does not link `Startup.cpp`). |
| `UiTheme.hpp/.cpp` | The panels' neon look (`theme::Apply`: font, shape, colours), the palette the panels colour text and bars with (`theme::kTitle`, `kLink`, `kGood`, `kBad`, `kWarning`, ...) and `AddUiFont`, which reads the UI face into the current context's atlas at any size - the menu reads it for the title's larger face. |
| `resources/` | The exes' faces, Windows only: `mechapunk.ico` and `updater.ico` - the robot-head mark and the head inside its update ring, drawn from the `*-icon.png` sources in the splash's palette - which the `.rc` scripts fold into the game and the updater exe at build time (CMake, `if(WIN32)`). |


## Which module for which task

| Task | Module | Start at |
| --- | --- | --- |
| How a robot acts when its time comes and what a walk's end does | arrivals | `Arrivals.cpp` (`Act`, `Arrive`) |
| How a robot commutes and plans its time at home | world | `Behaviour.cpp` (`ScheduleNextCommute`, `PlanAtHome`) |
| Where a robot goes in its time off | outings | `Outings.cpp` (`Decide`) |
| An officer on shift going to a venue that was robbed | officer-patrols | `BehaviourPatrols.cpp` (`Patrol`) |
| Needs, the minute step, the midnight order | world | `World.cpp` (`Step`, `UpdateNeeds`) |
| Rent collection, who lives where | world | `Residents.cpp` |
| New city layout, buildings, depots, stations at start | generation | `City.cpp` (`GenerateCity`), `Generation.cpp` |
| A building's architectural style | city-styles | `CityStyle.cpp` (`StyleOf`) |
| The shape of each floor and what it holds | city-buildings | `CityBuildings.cpp` (`FloorsFor`, `PlaceWorkspaces`) reading the plans `PlanRooms.cpp` reads |
| A building's outside: the building kit's pieces in the city | view-massing | `GameKit.cpp` (params), `KitLook.cpp` (colours, lit windows, ornaments), `CityMassing.cpp` (statics, turned to the street); the sign height (`SignHeightMeters`) in `KitLook.cpp` |
| The rooms seen through windows (interior mapping): which room a pane shows, the shader, the room atlas | interior-windows | `InteriorWindows.cpp` (room per floor, atlas layout), `InteriorWindow.fsh` (the trace; a hall ends in the corner glazing face at an outside corner), `make_interior_atlas.py` (placeholder rooms, four faces across); panes pick their material in `CityMassing.cpp`, corners flagged by `BuildingOrnaments.cpp` (`Panorama`) and `KitCorners.cpp` |
| How habitats and workplaces are made (`MakeHabitat`, `MakeWorkplace`, `kWorkplaceTypes`) | city-buildings | `CityBuildings.cpp`, `CityInternal.hpp`, `CityWorkplaceTypes.hpp` |
| What a new habitat is asked to build, per class (`World::HomeDemand`) | city-buildings | `HousingDemand.cpp` |
| The seed town (a small start for a growing city) | city-buildings | `MakeSeedDormitory`, `MakeSeedWorkshop` in `CityBuildings.cpp`; `GenerateCity` in `City.cpp` |
| Streets that grow: a ring of streets when plots run out (`World::ReviewStreets`) | streets | `Streets.cpp` |
| A new invariant, a validation error | validation | `Validation.cpp` |
| A rule of the laid track or of a saved line refusing a save | guideway-validation | `ValidationGuideway.cpp` |
| A saved trip whose steps are not the walk its robot is in the middle of | route-validation | `ValidationRoutes.cpp` |
| Event text in the log | validation | `Describe.cpp` |
| Payments, loans, wages, what robots can afford | money | `Money.cpp` |
| Nightly settlement, City Hall, taxes, the central bank | settlement | `Settlement.cpp` |
| Who owns what at start | founding | `Founding.cpp` |
| Venues and stations opening or closing, prices | units | `Units.cpp` |
| Buying homes, mortgages, inheritance | property | `Property.cpp` |
| A new daily statistic and its plot | statistics | `EconomyStatistics.cpp`, `app/Statistics.cpp` |
| Jobs, shifts, hiring, firing, promotions, moving home | careers | `Careers.cpp`, `Venues.cpp` |
| Friends, rivals, memories, talks | social | `Social.cpp` |
| Aging, wear, scrapping, newcomers moving in | life-cycle | `LifeCycle.cpp` |
| A robot's body parts, what they wear from, what it holds | bodies | `Body.hpp`, `Body.cpp` |
| Timetable, trains, trips, driver runs | metro | `Metro.cpp`, `Transit.cpp` |
| The guideway's nodes, segments, sides and moves | guideway | `Guideway.cpp` (`NextMoves`, `FindPath`) |
| An item's kind, material, quality, wear, price and name | items | `Items.cpp` (`RulesOf`, `WearOf`, `ItemName`) |
| A robot's designs, suits and outfits, and the look it is drawn with | wardrobe | `Wardrobe.cpp` (`Designs`, `FindOutfit`, `ChooseLook`) |
| When every train runs, the guideway's blocks and where trains hold | timetable | `Timetable.hpp`, `Timetable.cpp` |
| The next ride, where a train is, a driver's run | timetable-queries | `TimetableQueries.cpp` |
| What the metro answered, remembered for trip planning | ride-memory | `RideMemory.hpp`, `RideMemory.cpp` |
| Which jobs are open to a robot; who hears of them at night | openings | `Openings.hpp`, `Openings.cpp` (private) |
| Which homes stand free at night, by rent | free-homes | `FreeHomes.hpp`, `FreeHomes.cpp` (private) |
| A robot's trip as steps: its car, place, doors and platform end | routes | `Route.hpp`, `Route.cpp` |
| Elevator cars, their sweep and their booked places | elevators | `Elevators.hpp`, `Elevators.cpp` |
| Places in a train's cars: points, doors, booked places | boarding | `Boarding.hpp`, `Boarding.cpp` |
| Any change to saved state (new version, migration, fixture) | saves | `Save.cpp` (`kMigrations`, enum names) |
| The headless runner's report | runner | `tools/sim_runner/main.cpp` |
| How long each kind of minute takes (`--speed`) | speed-report | `tools/sim_runner/SpeedReport.cpp` |
| Limits on coverage, fps, simulation speed and memory | quality | `quality_limits.json`, `coverage.py`, `speed_check.py` |
| What the city looks like from outside; lights | view-core | `CityStatic.cpp`, `CityLights.cpp` |
| What the mouse picks in the city: a robot, a room, a building's lot | view-picking | `CityPicking.cpp` |
| Where a robot is drawn | view-robots | `CityRobots.cpp` |
| Metro drivers on shift: their plan, the cab, the walk back | view-drivers | `CityDrivers.cpp` |
| The navigation debug lines | view-navigation | `CityNavigation.cpp` |
| A floor's rooms: their units, tiles, spots on the furniture and ways out (tasks S6c, S6f) | floor-rooms | `FloorRooms.cpp` |
| The plan's stair points and lift doors (task S6d) | plan-ways | `PlanWays.cpp` |
| A way's detours round a floor's walls (task S6f) | plan-detours | `PlanDetours.cpp` |
| Metro lines, stations, depots | view-metro, metro-draws | `CityMetro.cpp`, `CityDepots.cpp`, `MetroDraws.cpp` |
| How a train looks and is drawn | metro-look | `TrainLook.cpp`, `CityTrains.cpp` |
| How the viaduct, piers, platforms' canopies and buffer stops look | metro-infra | `InfraLook.cpp` |
| The glass roofs over the platforms' canopies (task AF1) | station-roofs | `CityStationRoofs.cpp` |
| How the track and the trains on it are drawn | view-tracks | `CityTracks.cpp` |
| The points of a robot's route: platforms, stairs, a car's places and doors | route-walks | `RouteWalks.hpp` |
| Drawing the open floor of a building | view-interiors | `CityInteriors.cpp`, `InteriorCut.hpp`, `InteriorCut.cpp` |
| The open floor's lamps over its units and corridor (task S6e) | view-lights | `CityInteriorsLights.cpp` |
| The way out of a room as the view draws it (task S6d) | floor-ways | `LayoutTests.cpp`, `WaySources.hpp` |
| Prop models, rain, renderer | rendering | `Props.cpp` |
| The inspector window, its room and building pages, and its clickable names | inspector | `Inspector.cpp`, `Links.cpp` |
| A robot's page in the inspector | robot-pages | `app/InspectorRobot.cpp` |
| Which rows an organization page shows, sorted | organization-lists | `app/OrganizationLists.cpp` |
| Which rows a gang page shows, sorted | gang-lists | `app/GangLists.cpp` |
| Which rows a history list shows, filtered | chronicle-lists | `app/ChronicleLists.cpp` |
| Which rows a project page shows, sorted | project-lists | `app/ProjectLists.cpp` |
| A construction project's page in the inspector | project-pages | `app/InspectorProject.cpp` |
| The Construction section of the statistics window | statistics | `app/StatisticsConstruction.cpp` |
| A robot's, room's, building's or organization's history section in the inspector | chronicle-pages | `app/InspectorHistory.cpp`, `app/InspectorChronicle.cpp` |
| A building going up: its project, its lot, its owner | construction | `Construction.hpp` (`Project`), `Construction.cpp` (`ReviewConstruction`) |
| A site's floor going up: one floor a night, its rooms from the architect's plan | construction-floors | `ConstructionFloors.cpp` (`RaiseFloor`) |
| A building going down: its notice, its move-out, its floors | construction-demolition | `ConstructionDemolition.cpp` (`ReviewDemolition`) |
| The owner's rule for redevelopment: the nightly estimate, the decision | construction-redevelopment | `ConstructionRedevelopment.cpp` (`ReviewRedevelopment`) |
| The owner's rule for workplace redevelopment: the nightly estimate, the decision | construction-workplace-redevelopment | `ConstructionWorkplaceRedevelopment.cpp` (`ReviewWorkplaceRedevelopment`) |
| The sites start: the node order, a new site on the node the search finds, a redevelopment's site on the old node | construction-sites | `ConstructionSites.cpp` (`NodesInOrder`, `StartSite`, `StartRedevelopmentSites`) |
| The rules of a new building's floors (shift, home class, rent, label) | construction-rules | `ConstructionRules.cpp` |
| The middle of the city, homes west and workplaces east (`ZoningOf`) | zoning | `Zoning.cpp` |
| Where the player's files live: the save, the UI inis and the log (task AJ) | startup | `UserData.hpp` |
| The main menu before any world exists (task AJ3) | menu | `MainMenu.cpp` |
| The update check from the menu (task AJ4) | updater | `Updater.cpp` |
| Panels, input, camera | ui | `main.cpp`, `GameWindow.cpp`, `GameSelection.cpp`, `GamePanels.cpp`, `GameLookAt.cpp` |
| Frames from the simulation thread: what is in them, when they are made | simulation-host | `PublishPolicy.hpp`, `SimulationHost.hpp`, `SimulationHost.cpp` |
| The panels' colours, font and shape | ui-theme | `UiTheme.cpp` |

A task touching two modules (a new robot field shown in the inspector, say)
is done in steps, one module at a time: the simulation first with its tests,
then the UI.

## Rules of the layout

- `World` is one class implemented across many files. Its header,
  `World.hpp`, groups the members by the file that implements them.
- Each area has one private header for helpers its files share:
  `sim/src/WorldInternal.hpp`, `sim/src/EconomyInternal.hpp`,
  `app/CityViewInternal.hpp`.
  Each puts its helpers in its own namespace
  (`world_detail`, `economy_detail`, ...) so two areas can never clash. Only
  that area's files include it.
- A helper used by one file stays in that file's anonymous namespace. Move it
  to the private header (as `inline`) only when a second file needs it.
- Public headers in `sim/include/mechapunk/sim/` are the only way between
  areas.

## Splitting a file

When `ContextBudget` reports a file over budget:

1. Group its functions by topic (look at what they touch, not where they
   sit). Aim for files of 2k to 6k tokens.
2. Move each group to a new file whose first line says what it holds. Move
   code only: no renames, no edits. Helpers shared by groups go to the
   area's private header as `inline`; the others go with their one user.
3. Add the new files to `sim/CMakeLists.txt` or the root `CMakeLists.txt`,
   and to a module in `scripts/context_budget.py`.
4. Prove nothing changed: run the headless check before and after and
   compare the logs and saves byte for byte, ignoring the last two lines
   (timing and save path):

   ```bash
   build/build/Release/mechapunk-sim.exe --seed 7 --robots 2000 --days 6 --all --save before.json > before.txt
   # ... split, build ...
   build/build/Release/mechapunk-sim.exe --seed 7 --robots 2000 --days 6 --all --save after.json > after.txt
   cmp before.json after.json && diff <(head -n -2 before.txt) <(head -n -2 after.txt)
   ```
5. Update the tables in the guide's architecture map and here.
