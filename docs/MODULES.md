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
| world | 23k | `World.hpp`, `Robot.hpp`, `WorldInternal.hpp`, `World.cpp`, `Behaviour.cpp`, `Residents.cpp`, `WorldTests.cpp` |
| arrivals | 19k | `World.hpp`, `WorldInternal.hpp`, `Arrivals.cpp`, `WorldTests.cpp` |
| outings | 15k | `World.hpp`, `WorldInternal.hpp`, `Outings.cpp`, `OutingTests.cpp` |
| officer-patrols | 17k | `World.hpp`, `WorldInternal.hpp`, `BehaviourPatrols.cpp`, `WorldTests.cpp` |
| walks | 23k | `World.hpp`, `Trip.hpp`, `WorldInternal.hpp`, `Walks.cpp`, `Transit.cpp`, `TransitTests.cpp` |
| routes | 6k | `Ids.hpp`, `Route.hpp`, `Route.cpp`, `RouteTests.cpp` |
| elevators | 20k | `City.hpp`, `Route.hpp`, `Elevators.hpp`, `Elevators.cpp`, `ElevatorTests.cpp`, `NavigationTests.cpp` |
| boarding | 11k | `Timetable.hpp`, `Route.hpp`, `Boarding.hpp`, `Boarding.cpp`, `BoardingTests.cpp` |
| building-kinds | 3k | `BuildingKinds.hpp`, `CityStyle.cpp` |
| generation | 23k | `World.hpp`, `WorldInternal.hpp`, `Generation.cpp`, `City.hpp`, `City.cpp`, `Names.hpp`, `CityTests.cpp` |
| centre | 20k | `City.hpp`, `Centre.hpp`, `CityCentre.cpp`, `ValidationCentre.cpp`, `CentreTests.cpp`, `CentreClaims.cpp` |
| city-grid | 7k | `City.hpp`, `CityInternal.hpp`, `CityGrid.cpp` |
| city-buildings | 23k | `City.hpp`, `CityInternal.hpp`, `CityApartments.cpp`, `CityBuildings.cpp`, `CityLookups.cpp`, `CityPlacement.cpp`, `HousingDemand.cpp`, `CityTests.cpp`, `CityHomesTests.cpp`, `CityWorkplacesTests.cpp`, `CityWorkplaceTypes.hpp` |
| city-rooms | 6k | `City.hpp`, `Random.hpp`, `Venues.hpp`, `CityRoomsTests.cpp` |
| metro-authority | 15k | `World.hpp`, `MetroAuthority.cpp`, `MetroAuthorityTests.cpp` |
| streets | 7k | `City.hpp`, `Streets.cpp`, `StreetsTests.cpp` |
| land | 14k | `City.hpp`, `Ids.hpp`, `Land.hpp`, `Land.cpp`, `LandTests.cpp` |
| seed-town | 9k | `City.hpp`, `SeedTownTests.cpp` |
| city-streets | 16k | `World.hpp`, `City.hpp`, `CityRouting.cpp`, `CityStreetTests.cpp` |
| city-styles | 10k | `City.hpp`, `City.cpp`, `CityStyle.cpp`, `CityStyleTests.cpp` |
| city-venues | 18k | `City.hpp`, `Random.hpp`, `Venues.hpp`, `World.hpp`, `CityVenueStyleTests.cpp` |
| validation | 21k | `World.hpp`, `Validation.cpp`, `Describe.cpp`, `ValidationTests.cpp` |
| record-validation | 12k | `World.hpp`, `WorldInternal.hpp`, `ValidationRecords.cpp` |
| robot-validation | 4k | `Robot.hpp`, `Body.hpp`, `WorldInternal.hpp`, `ValidationRobot.cpp` |
| guideway-validation | 13k | `Guideway.hpp`, `TrackLaying.hpp`, `City.hpp`, `ValidationGuideway.cpp` |
| route-validation | 20k | `World.hpp`, `Route.hpp`, `ValidationRoutes.cpp`, `ValidationRouteTests.cpp` |
| money | 24k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Economy.cpp`, `Money.cpp`, `EconomyTests.cpp` |
| settlement | 18k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Settlement.cpp`, `CentralBankTests.cpp` |
| property | 20k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Property.cpp`, `HousingTests.cpp` |
| founding | 23k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Founding.cpp`, `Banks.cpp`, `Corporations.cpp`, `BanksTests.cpp` |
| units | 21k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `Units.cpp`, `VenueTests.cpp` |
| venue-firms | 21k | `World.hpp`, `Economy.hpp`, `EconomyInternal.hpp`, `VenueFirms.cpp`, `VenueFirmsTests.cpp` |
| courier-firms | 18k | `World.hpp`, `Trade.hpp`, `Economy.hpp`, `CourierFirms.cpp`, `CourierFirmsTests.cpp` |
| statistics | 23k | `Economy.hpp`, `EconomyInternal.hpp`, `EconomyStatistics.cpp`, `Statistics.hpp`, `StatisticsInternal.hpp`, `Statistics.cpp`, `StatisticsChronicle.cpp`, `StatisticsConstruction.cpp` |
| statistics-transport | 3k | `StatisticsInternal.hpp`, `StatisticsTransport.cpp`, `LineLists.hpp` |
| statistics-goods | 6k | `StatisticsInternal.hpp`, `StatisticsGoods.cpp`, `GoodsLists.hpp`, `Trade.hpp`, `StatisticsGoodsTests.cpp` |
| careers | 23k | `World.hpp`, `Careers.hpp`, `Construction.hpp`, `Careers.cpp`, `Venues.hpp`, `Venues.cpp`, `CareersTests.cpp` |
| careers-wages | 10k | `World.hpp`, `Careers.hpp`, `CareersWagesTests.cpp` |
| careers-homes | 14k | `World.hpp`, `Careers.hpp`, `FreeHomes.hpp`, `CareersHomes.cpp`, `CareersHomesTests.cpp` |
| free-homes | 3k | `FreeHomes.hpp`, `FreeHomes.cpp`, `FreeHomesTests.cpp` |
| openings | 12k | `World.hpp`, `Openings.hpp`, `Openings.cpp`, `OpeningsTests.cpp` |
| civic-offices | 8k | `City.hpp`, `CentreSettings.hpp`, `CivicOffices.hpp`, `CivicOffices.cpp`, `CivicOfficesTests.cpp` |
| careers-sites | 15k | `World.hpp`, `Careers.hpp`, `Construction.hpp`, `CareersSitesTests.cpp` |
| social | 20k | `World.hpp`, `Social.hpp`, `Social.cpp`, `SocialTests.cpp` |
| life-cycle | 20k | `World.hpp`, `Robot.hpp`, `Construction.hpp`, `LifeCycle.cpp`, `LifeCycleTests.cpp` |
| newcomers | 19k | `Robot.hpp`, `Newcomers.hpp`, `Intercity.hpp`, `Newcomers.cpp`, `Openings.hpp`, `NewcomersTests.cpp`, `ArrivalLimitsTests.cpp` |
| bodies | 21k | `Body.hpp`, `World.hpp`, `Body.cpp`, `BodyTests.cpp` |
| body-repairs | 11k | `Body.hpp`, `World.hpp`, `BodyRepairs.cpp` |
| metro | 22k | `Metro.hpp`, `Metro.cpp`, `Transit.cpp`, `MetroTests.cpp`, `TransitTests.cpp` |
| ride-memory | 6k | `RideMemory.hpp`, `Metro.hpp`, `RideMemory.cpp`, `RideMemoryTests.cpp` |
| transit-growth | 14k | `Metro.hpp`, `TransitGrowth.cpp`, `TransitGrowthTests.cpp` |
| guideway | 8k | `Guideway.hpp`, `Guideway.cpp`, `GuidewayTests.cpp` |
| track-laying | 17k | `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `TrackLaying.cpp`, `TrackLayingTests.cpp` |
| track-ramps | 14k | `Guideway.hpp`, `Centre.hpp`, `TrackLaying.hpp`, `TrackRamps.cpp`, `DeckHeightTests.cpp` |
| track-extension | 21k | `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `TrackExtension.cpp`, `TrackExtensionTests.cpp` |
| track-edits | 11k | `Guideway.hpp`, `TrackLaying.hpp`, `TrackEdits.cpp`, `TrackExtensionTests.cpp` |
| network-plan | 23k | `NetworkPlan.hpp`, `City.hpp`, `TrackLaying.hpp`, `NetworkPlan.cpp`, `TransitGrowthTests.cpp` |
| depot-track | 19k | `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `DepotTrack.cpp`, `DepotTrackTests.cpp` |
| track-paths | 16k | `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `TrackPaths.cpp`, `TrackPathsTests.cpp`, `TrackMarksTests.cpp` |
| timetable | 22k | `Guideway.hpp`, `Metro.hpp`, `Timetable.hpp`, `Timetable.cpp`, `TimetableTests.cpp` |
| timetable-queries | 14k | `Metro.hpp`, `Timetable.hpp`, `TimetableQueries.cpp`, `TimetableRideTests.cpp` |
| items | 23k | `Items.hpp`, `Items.cpp`, `ItemTests.cpp`, `Ids.hpp`, `Random.hpp`, `City.hpp`, `World.hpp`, `Save.hpp`, `CityWorkplaceTypes.hpp` |
| dressing | 5k | `Wardrobe.hpp`, `Dressing.cpp`, `ValidationItems.cpp`, `WorldInternal.hpp`, `DressingTests.cpp` |
| wardrobe | 11k | `Wardrobe.hpp`, `Wardrobe.cpp`, `WardrobeTests.cpp` |
| stocking | 22k | `CityStocking.cpp`, `ItemTests.cpp`, `Items.hpp`, `Ids.hpp`, `Random.hpp`, `City.hpp`, `World.hpp`, `Save.hpp`, `CityWorkplaceTypes.hpp` |
| trade-stock | 24k | `Trade.hpp`, `TradeRules.hpp`, `World.hpp`, `Items.hpp`, `TradeStock.cpp`, `TradeStockTests.cpp`, `LostGoods.hpp` |
| trade-validation | 4k | `GoodsBooks.hpp`, `Trade.hpp`, `ValidationTrade.cpp` |
| trade-use | 22k | `Trade.hpp`, `TradeRules.hpp`, `World.hpp`, `Body.hpp`, `TradeUse.cpp`, `TradeParts.cpp`, `TradeUseTests.cpp` |
| customs | 24k | `Trade.hpp`, `TradeSettings.hpp`, `TradeRules.hpp`, `World.hpp`, `TradeCustoms.cpp`, `TradeCustomsTests.cpp` |
| making | 23k | `Trade.hpp`, `TradeSettings.hpp`, `TradeRules.hpp`, `World.hpp`, `TradeMaking.cpp`, `TradeMakingTests.cpp` |
| orders | 24k | `Trade.hpp`, `TradeSettings.hpp`, `TradeRules.hpp`, `World.hpp`, `TradeOrders.cpp`, `TradeOrdersTests.cpp` |
| warehouse-firms | 14k | `Warehouses.hpp`, `WarehouseBooks.hpp`, `TradeSettings.hpp`, `WarehousePlan.cpp`, `TradeRules.hpp`, `TradeWarehouseFirms.cpp`, `WarehousesTests.cpp` |
| warehouses | 20k | `Trade.hpp`, `TradeSettings.hpp`, `TradeRules.hpp`, `World.hpp`, `TradeWarehouses.cpp`, `TradeExportsTests.cpp` |
| couriers | 21k | `Trade.hpp`, `TradeRules.hpp`, `World.hpp`, `TradeCouriers.cpp`, `TradeCouriersTests.cpp` |
| saves | 20k | `Save.hpp`, `Save.cpp`, `Migrations.hpp`, `Migrations.cpp`, `SaveTests.cpp`, `SaveFixtureTests.cpp` |
| settings | 21k | `Settings.hpp`, `CentreSettings.hpp`, `TradeSettings.hpp`, `Settings.cpp`, `SettingsTests.cpp` |
| basics | 4k | `GameTime.hpp`, `Ids.hpp`, `Random.hpp`, `Weather.hpp`, `GameTime.cpp`, `Random.cpp`, `Weather.cpp`, `RandomTests.cpp`, `WeatherTests.cpp` |
| runner | 17k | `World.hpp`, `main.cpp`, `SpeedReport.hpp` |
| speed-report | 1k | `SpeedReport.hpp`, `SpeedReport.cpp`, `SpeedReportTests.cpp` |
| view-core | 24k | `CityView.hpp`, `CityViewInternal.hpp`, `CityView.cpp`, `CityStatic.cpp` |
| view-picking | 15k | `CityView.hpp`, `CityViewInternal.hpp`, `CityPicking.cpp`, `PickChoice.hpp`, `TrainPick.hpp`, `PickChoiceTests.cpp` |
| view-lights | 18k | `CityView.hpp`, `CityViewInternal.hpp`, `CityLights.cpp`, `CitySky.cpp`, `CityInteriorsLights.cpp`, `SkyLights.hpp` |
| view-massing | 16k | `CityView.hpp`, `CityViewInternal.hpp`, `CityMassing.cpp`, `BuildingPlan.hpp`, `KitLook.hpp` |
| site-style | 11k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `City.hpp`, `SiteStyleTests.cpp` |
| view-robots | 20k | `CityView.hpp`, `CityViewInternal.hpp`, `CityRobots.cpp`, `Metro.hpp` |
| view-drivers | 20k | `CityView.hpp`, `CityViewInternal.hpp`, `CityDrivers.cpp`, `DriverPlan.hpp`, `Metro.hpp` |
| floor-rooms | 24k | `FloorRooms.hpp`, `FloorRooms.cpp`, `FloorRoomsTests.cpp`, `Interior.hpp`, `InteriorCut.hpp`, `BuildingKit.hpp`, `LabPlan.hpp`, `Props.hpp`, `City.hpp` |
| plan-ways | 24k | `PlanWays.hpp`, `PlanWays.cpp`, `PlanWaysTests.cpp`, `PlanDetours.hpp`, `LabPlan.hpp`, `KitPlan.hpp` |
| plan-detours | 10k | `PlanDetours.hpp`, `PlanDetours.cpp`, `PlanWays.hpp`, `LabPlan.hpp` |
| view-metro | 20k | `CityView.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`, `CityMetro.cpp`, `CityDepots.cpp`, `Metro.hpp` |
| station-roofs | 12k | `CityStationRoofs.cpp`, `CityView.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp` |
| sign-ads | 4k | `SignAds.hpp`, `SignAds.cpp`, `make_ad_textures.py` |
| view-routes | 20k | `CityView.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`, `CityRoutes.cpp`, `Route.hpp`, `Interior.hpp` |
| route-walks | 24k | `RouteWalks.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`, `Interior.hpp`, `Route.hpp`, `RouteWalksTests.cpp`, `WaySources.hpp` |
| underground | 15k | `Underground.hpp`, `Underground.cpp`, `MetroDraws.hpp`, `WalkPoint.hpp`, `CityMetroInternal.hpp`, `UndergroundTests.cpp` |
| view-ground | 14k | `CityUnderground.cpp`, `Underground.hpp`, `CityView.hpp`, `CityViewInternal.hpp` |
| route-rides | 16k | `RouteWalks.hpp`, `Route.hpp`, `RouteRidesTests.cpp`, `WaySources.hpp` |
| view-tracks | 19k | `CityView.hpp`, `CityViewInternal.hpp`, `CityMetroInternal.hpp`, `CityTracks.cpp`, `Guideway.hpp` |
| view-interiors | 21k | `CityView.hpp`, `CityViewInternal.hpp`, `CityInteriors.cpp`, `Interior.hpp`, `InteriorCut.hpp`, `InteriorCut.cpp` |
| room-box | 0k | `RoomBox.hpp`, `RoomBoxTests.cpp` |
| lifts | 10k | `LiftShafts.hpp`, `LiftShafts.cpp`, `LiftRide.hpp`, `CityLifts.cpp`, `LiftTests.cpp`, `CityViewInternal.hpp`, `Elevators.hpp` |
| step-ways | 17k | `StepWays.hpp`, `StepWays.cpp`, `RobotPace.hpp`, `RobotPace.cpp`, `Placement.hpp`, `CityView.hpp`, `WalkPoint.hpp`, `ShadowReach.hpp`, `Rush.cpp`, `StepWaysTests.cpp`, `RobotPaceTests.cpp` |
| lift-queue | 19k | `LiftQueue.hpp`, `LiftQueue.cpp`, `CityLiftQueue.cpp`, `CityView.hpp`, `LiftShafts.hpp`, `InteriorCut.hpp`, `LiftQueueTests.cpp` |
| floor-ways | 14k | `Interior.hpp`, `InteriorCut.hpp`, `FloorRooms.hpp`, `PlanWays.hpp`, `LayoutTests.cpp`, `WaySources.hpp`, `InteriorCutTests.cpp` |
| building-kit | 24k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `BuildingKitInternal.hpp`, `BuildingKit.cpp`, `Massing.hpp`, `BuildingStyles.cpp`, `BuildingKitTests.cpp` |
| megatower | 6k | `KitPlan.hpp`, `Massing.hpp`, `MegaTower.cpp` |
| kit-corners | 12k | `BuildingKit.hpp`, `KitCorners.cpp`, `KitCornerTests.cpp`, `InteriorWindows.hpp`, `InteriorWindowLook.hpp`, `InteriorWindowLook.cpp`, `InteriorWindow.fsh` |
| building-features | 24k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `BuildingKitInternal.hpp`, `BuildingFeatures.cpp`, `KitCivic.cpp`, `MassingTests.cpp` |
| building-ornaments | 23k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `BuildingKitInternal.hpp`, `BuildingOrnaments.cpp` |
| building-windows | 16k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `BuildingKitInternal.hpp`, `BuildingWindows.cpp` |
| building-lab | 22k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitLook.hpp`, `BuildingLab.cpp`, `GameRenderer.hpp`, `OrbitCamera.hpp`, `LabLines.hpp`, `LabPanels.hpp`, `UserData.hpp` |
| lab-lines | 2k | `LabLines.hpp`, `LabLines.cpp`, `LabVertex.hpp` |
| game-kit | 24k | `BuildingKit.hpp`, `KitPlan.hpp`, `BuildingPlan.hpp`, `PlanRooms.hpp`, `KitLook.hpp`, `KitLook.cpp`, `BuildingPlan.cpp`, `PlanRooms.cpp`, `BuildingPlanTests.cpp` |
| plan-fits | 1k | `PlanFitsShellTests.cpp` |
| hall-glass | 20k | `HallGlass.hpp`, `BuildingKit.hpp`, `BuildingKitInternal.hpp`, `KitHalls.cpp`, `InteriorWindow.fsh`, `HallGlassTests.cpp` |
| hall-pictures | 6k | `HallGlass.hpp`, `make_hall_atlas.py` |
| lab-panels | 7k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPanels.hpp`, `LabPanels.cpp` |
| lab-plan | 15k | `KitPlan.hpp`, `KitFloorplate.hpp`, `LabPlan.hpp`, `LabInteriorPlan.cpp` |
| lab-interior | 19k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabInterior.hpp`, `LabPlan.hpp`, `LabInteriorWalls.cpp`, `LabInteriorTests.cpp` |
| lab-rooms | 14k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPlan.hpp`, `LabFurnish.hpp`, `LabInteriorRooms.cpp` |
| lab-work | 24k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `LabInterior.hpp`, `LabPlan.hpp`, `LabWorkGrid.hpp`, `LabTowerHomes.hpp`, `LabMall.hpp`, `LabInteriorWork.cpp`, `LabInteriorCivic.hpp`, `LabWorkInteriorTests.cpp` |
| office-floors | 21k | `BuildingKit.hpp`, `LabPlan.hpp`, `LabInteriorOffices.hpp`, `LabInteriorOffices.cpp`, `LabFurnish.hpp`, `LabInteriorOfficeRooms.cpp`, `OfficeFloorsTests.cpp` |
| city-hall-inside | 21k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPlan.hpp`, `CityHallPlan.hpp`, `LabInteriorCivic.hpp`, `LabInteriorCivic.cpp`, `LabFurnish.hpp`, `LabInteriorCivicRooms.cpp`, `CityHallInteriorTests.cpp` |
| lab-mall | 14k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `LabPlan.hpp`, `LabWorkGrid.hpp`, `LabMall.hpp`, `LabInteriorMall.cpp` |
| lab-shops | 14k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPlan.hpp`, `LabFurnish.hpp`, `LabInteriorShops.cpp` |
| lab-tower | 15k | `BuildingKit.hpp`, `KitPlan.hpp`, `KitFloorplate.hpp`, `LabPlan.hpp`, `LabWorkGrid.hpp`, `LabTowerHomes.hpp`, `LabInteriorTower.cpp` |
| lab-work-rooms | 14k | `BuildingKit.hpp`, `KitPlan.hpp`, `LabPlan.hpp`, `LabFurnish.hpp`, `LabInteriorWorkRooms.cpp` |
| lab-homes | 7k | `LabPlan.hpp`, `LabInteriorHomes.cpp` |
| boot-assets | 5k | `BootAssets.hpp`, `BootAssets.cpp`, `ModelStoreTests.cpp` |
| rendering | 23k | `GameRenderer.hpp`, `GameRenderer.cpp`, `SelectionOutline.hpp`, `SelectionOutline.cpp`, `Finish.hpp`, `Props.hpp`, `Props.cpp`, `ModelSet.hpp`, `Rain.hpp`, `Rain.cpp`, `OrbitCamera.hpp` |
| palette | 2k | `MaterialPalette.cpp` |
| furniture-look | 3k | `Finish.hpp`, `FurnitureLook.hpp`, `FurnitureLook.cpp`, `FurnitureLookTests.cpp` |
| interior-windows | 16k | `InteriorWindows.hpp`, `InteriorWindows.cpp`, `InteriorWindowLook.hpp`, `InteriorWindowLook.cpp`, `InteriorWindowTests.cpp`, `InteriorWindow.vsh`, `InteriorWindow.fsh`, `make_interior_atlas.py` |
| ui | 20k | `main.cpp`, `Game.hpp`, `GameWindow.cpp`, `GameSelection.cpp`, `GamePanels.cpp`, `GameLookAt.cpp`, `SimulationHost.hpp`, `Platform.hpp` |
| simulation-host | 22k | `PublishPolicy.hpp`, `SimulationHost.hpp`, `SimulationHost.cpp`, `PublishPolicyTests.cpp`, `SimulationHostTests.cpp` |
| skip-tests | 7k | `PublishPolicy.hpp`, `SimulationHost.hpp`, `SkipTests.cpp` |
| stair-steps | 6k | `RobotMotion.hpp`, `RobotHand.hpp`, `WalkPoint.hpp`, `PlanWays.hpp`, `robot_stair_clips.py`, `StairStepsTests.cpp` |
| startup | 9k | `Startup.hpp`, `Startup.cpp`, `UserData.hpp`, `Platform.hpp`, `UserDataTests.cpp` |
| loading-screen | 1k | `LoadingScreen.hpp`, `LoadingScreen.cpp` |
| menu | 7k | `Version.hpp`, `MainMenu.hpp`, `MainMenu.cpp`, `MenuTests.cpp` |
| pause-menu | 4k | `PauseMenu.hpp`, `PauseMenu.cpp`, `GamePause.cpp`, `PauseMenuTests.cpp` |
| graphics-settings | 9k | `GraphicsSettings.hpp`, `GraphicsSettings.cpp`, `GraphicsSettingsTests.cpp` |
| updater | 22k | `Updater.hpp`, `Updater.cpp`, `UpdateFiles.hpp`, `UpdateApply.hpp`, `Process.hpp`, `main.cpp`, `UpdateVersionTests.cpp`, `UpdateFilesTests.cpp`, `UpdateApplyTests.cpp` |
| ui-theme | 5k | `UiTheme.hpp`, `UiTheme.cpp`, `UiPanels.cpp` |
| goods-pages | 10k | `GoodsLists.hpp`, `GoodsLists.cpp`, `InspectorGoods.cpp`, `InspectorInternal.hpp`, `GoodsListsTests.cpp` |
| carton-rooms | 9k | `CartonRooms.hpp`, `CartonRooms.cpp`, `CityCartons.cpp`, `CartonShelves.hpp`, `FloorRooms.hpp`, `InteriorCut.hpp`, `CartonRoomsTests.cpp` |
| carton-shelves | 13k | `CartonShelves.hpp`, `CartonShelves.cpp`, `CartonShelvesTests.cpp`, `KitLook.hpp`, `BuildingKit.hpp` |
| business-rooms | 12k | `FloorRooms.hpp`, `InteriorCut.hpp`, `KitPlan.hpp`, `LabPlan.hpp`, `BusinessRoomsTests.cpp` |
| shop-stock | 12k | `RoomUnits.hpp`, `RoomUnits.cpp`, `GoodTargets.hpp`, `LabPlan.hpp`, `ShopStockTests.cpp`, `OfficeSuppliesTests.cpp` |
| shelf-goods | 6k | `ShelfGoods.hpp`, `ShelfGoods.cpp`, `CartonShelves.hpp`, `BuildingKit.hpp`, `ShelfGoodsTests.cpp` |
| stored-boxes | 7k | `StoredBoxes.hpp`, `StoredBoxes.cpp`, `CartonShelves.hpp`, `Selection.hpp`, `LotBox.hpp`, `StoredBoxesTests.cpp`, `Boxes.cpp` |
| body-lists | 2k | `BodyLists.hpp`, `BodyLists.cpp`, `BodyListsTests.cpp` |
| route-lists | 2k | `RouteLists.hpp`, `RouteLists.cpp`, `RouteListsTests.cpp` |
| sockets | 1k | `Sockets.hpp`, `SocketsTests.cpp` |
| metro-models | 6k | `export_forma.py`, `MetroModelTests.cpp` |
| view-navigation | 13k | `CityView.hpp`, `CityViewInternal.hpp`, `CityNavigation.cpp`, `LabVertex.hpp` |
| metro-infra | 6k | `InfraLook.hpp`, `InfraLook.cpp`, `CityMetroInternal.hpp`, `ModelSet.hpp`, `InfraLookTests.cpp` |
| metro-look | 10k | `TrainLook.hpp`, `TrainLook.cpp`, `CityTrains.cpp`, `Sockets.hpp`, `MetroModelTests.cpp` |
| train-models | 5k | `TrainModels.hpp`, `TrainModels.cpp`, `JoinedCopies.hpp`, `JoinedCopies.cpp`, `TrainLook.hpp`, `JoinedCopiesTests.cpp` |
| train-lists | 10k | `TrainLists.hpp`, `TrainLists.cpp`, `TrainPick.hpp`, `InspectorTrain.cpp`, `Selection.hpp`, `TrainListsTests.cpp` |
| train-pick | 8k | `TrainPick.hpp`, `TrainPose.hpp`, `LotBox.hpp`, `Sockets.hpp`, `CityTrains.cpp`, `TrainPickTests.cpp`, `Trains.cpp` |
| shadow-reach | 1k | `ShadowReach.hpp`, `ShadowReach.cpp`, `ShadowReachTests.cpp` |
| line-lists | 2k | `LineLists.hpp`, `LineLists.cpp`, `LineListsTests.cpp` |
| organization-lists | 3k | `OrganizationLists.hpp`, `OrganizationLists.cpp`, `OrganizationListsTests.cpp` |
| project-lists | 5k | `ProjectLists.hpp`, `ProjectLists.cpp`, `ProjectListsTests.cpp` |
| inspector | 21k | `Inspector.hpp`, `Inspector.cpp`, `Links.hpp`, `Links.cpp`, `InspectorInternal.hpp`, `InspectorOrganization.cpp`, `InspectorGang.cpp`, `InspectorSquare.cpp` |
| line-pages | 6k | `InspectorLine.cpp`, `Speed.hpp`, `InspectorInternal.hpp`, `Links.hpp`, `LineLists.hpp`, `Inspector.hpp` |
| robot-pages | 13k | `InspectorRobot.cpp`, `InspectorInternal.hpp`, `Links.hpp`, `Inspector.hpp` |
| project-pages | 8k | `InspectorProject.cpp`, `InspectorInternal.hpp`, `Links.hpp`, `ProjectLists.hpp`, `Inspector.hpp` |
| chronicle-pages | 9k | `InspectorHistory.cpp`, `InspectorChronicle.cpp`, `ChroniclePagesInternal.hpp`, `InspectorInternal.hpp`, `Links.hpp`, `ChronicleLists.hpp`, `Inspector.hpp` |
| gangs | 19k | `Gangs.hpp`, `Gangs.cpp`, `GangFounding.cpp`, `GangRosterTests.cpp`, `GangCrimeTests.cpp`, `GangGrowthTests.cpp` |
| gang-officer | 7k | `Gangs.hpp`, `GangOfficerTests.cpp` |
| staged | 4k | `Staged.hpp`, `Staged.cpp`, `StagedTests.cpp` |
| staged-crime | 6k | `Staged.hpp`, `StagedCrimeTests.cpp` |
| staged-life | 5k | `Staged.hpp`, `StagedLifeTests.cpp` |
| staged-city | 10k | `Staged.hpp`, `StagedCityTests.cpp` |
| functional | 5k | `Functional.hpp`, `Functional.cpp`, `CityHousingClaims.cpp`, `MetroGrowthClaims.cpp`, `GoodsClaims.cpp` |
| gang-lists | 5k | `GangLists.hpp`, `GangLists.cpp`, `GangListsTests.cpp` |
| chronicle-lists | 9k | `ChronicleLists.hpp`, `ChronicleLists.cpp`, `ChronicleListsTests.cpp` |
| chronicle | 21k | `Chronicle.hpp`, `Chronicle.cpp`, `ChronicleTests.cpp`, `StagedCityTests.cpp`, `World.hpp` |
| construction-rules | 2k | `ConstructionRules.hpp`, `ConstructionRules.cpp` |
| zoning | 10k | `Construction.hpp`, `Zoning.cpp`, `StagedCityTests.cpp` |
| construction | 23k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionTests.cpp` |
| construction-plots | 19k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionPlotsTests.cpp` |
| construction-demand | 18k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionDemandTests.cpp` |
| site-office | 20k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `SiteOfficeTests.cpp` |
| site-supplies | 19k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `SiteSuppliesTests.cpp` |
| construction-counters | 19k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionCountersTests.cpp` |
| construction-workplaces | 20k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionWorkplacesTests.cpp` |
| construction-homes | 19k | `Construction.hpp`, `Construction.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionHomesTests.cpp` |
| construction-floors | 20k | `Construction.hpp`, `ConstructionFloors.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionTests.cpp` |
| construction-demolition | 24k | `Construction.hpp`, `ConstructionDemolition.cpp`, `ConstructionRules.hpp`, `World.hpp`, `StagedCityTests.cpp` |
| construction-redevelopment | 23k | `Construction.hpp`, `ConstructionRedevelopment.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionRedevelopmentTests.cpp` |
| construction-venues | 17k | `Construction.hpp`, `World.hpp`, `ConstructionVenues.hpp`, `ConstructionVenues.cpp`, `ConstructionVenuesTests.cpp` |
| city-fit-out | 6k | `City.hpp`, `CityFitOut.hpp`, `CityFitOut.cpp`, `CityWorkplaceTypes.hpp` |
| hospitals | 8k | `City.hpp`, `CityFitOut.hpp`, `CityFitOut.cpp`, `HospitalTests.cpp` |
| construction-sites | 17k | `Construction.hpp`, `ConstructionSites.cpp`, `ConstructionRules.hpp`, `World.hpp` |
| construction-workplace-redevelopment | 24k | `Construction.hpp`, `ConstructionWorkplaceRedevelopment.cpp`, `ConstructionRules.hpp`, `World.hpp`, `ConstructionWorkplaceRedevelopmentTests.cpp` |
| robot-assets | 9k | `RobotAssets.hpp`, `RobotAssets.cpp`, `RobotAssetsTests.cpp` |
| robot-motion | 2k | `RobotMotion.hpp`, `RobotMotion.cpp`, `RobotMotionTests.cpp` |
| robot-cast | 2k | `RobotCast.hpp`, `RobotCast.cpp` |
| robot-look | 7k | `RobotLook.hpp`, `RobotLook.cpp`, `RobotLookTests.cpp` |
| robot-store | 3k | `RobotStore.hpp`, `RobotStore.cpp` |
| robot-talks | 7k | `RobotTalks.hpp`, `RobotTalks.cpp`, `RobotMotion.hpp`, `RobotTalksTests.cpp`, `tools/building_trial/Talks.cpp` |
| robot-work | 8k | `RobotWork.hpp`, `RobotWork.cpp`, `SpotTasks.hpp`, `SpotTasks.cpp`, `RobotMotion.hpp`, `Interior.hpp`, `robot_work_clips.py`, `RobotWorkTests.cpp`, `tools/building_trial/Work.cpp` |
| robot-hand | 2k | `RobotHand.hpp`, `RobotHand.cpp`, `RobotMotion.hpp`, `RobotHandTests.cpp` |
| robot-pictures | 4k | `RobotPictures.hpp`, `RobotPictures.cpp`, `RobotPicturesTests.cpp` |
| robot-crowds | 6k | `RobotCrowds.hpp`, `RobotCrowds.cpp`, `RobotCrowdsTests.cpp` |
| robot-pack | 9k | `pack_robot_parts.py`, `make_robot_clips.py` |
| quality | 5k | `quality_limits.json`, `coverage.py`, `speed_check.py`, `quality_scripts_test.py` |
| building-levels | 6k | `BuildingLevel.hpp`, `BuildingLevel.cpp`, `BuildingBatches.hpp`, `BuildingBatches.cpp`, `TrackCells.hpp`, `TrackCells.cpp`, `BuildingLevelTests.cpp`, `BuildingBatchesTests.cpp` |
| facade-kinds | 5k | `FacadeKinds.hpp`, `FacadeKinds.cpp`, `FacadeKindsTests.cpp` |
| facade-tiles | 6k | `FacadeTiles.hpp`, `FacadeTiles.cpp`, `FacadeExamples.hpp`, `FacadeExamples.cpp`, `FacadeTilesTests.cpp` |
| simple-buildings | 9k | `SimpleBuilding.hpp`, `SimpleBuilding.cpp`, `SimpleBuildingTests.cpp`, `WindowMap.hpp`, `WindowMap.cpp`, `WindowMapTests.cpp` |
| building-districts | 7k | `BuildingDistricts.hpp`, `BuildingDistricts.cpp`, `FacadeLook.hpp`, `FacadeLook.cpp`, `BuildingDistrictsTests.cpp` |
| facade-bake | 6k | `main.cpp`, `Photograph.hpp`, `Photograph.cpp` |
| building-trial | 22k | `main.cpp`, `Stage.hpp`, `Stage.cpp`, `Buildings.hpp`, `Buildings.cpp`, `Tiles.hpp`, `Tiles.cpp`, `Pictures.cpp`, `Costs.cpp`, `Changes.cpp`, `Draws.cpp`, `Rush.cpp` |
| trial-centre | 3k | `Stage.hpp`, `Centre.cpp` |
| object-list | 6k | `ObjectList.hpp`, `ObjectList.cpp`, `ObjectListTests.cpp` |
| metro-draws | 10k | `MetroDraws.hpp`, `MetroDraws.cpp`, `MetroDrawsTests.cpp` |
| object-draws | 7k | `ObjectDraws.hpp`, `ObjectDraws.cpp`, `ObjectDrawsTests.cpp` |
| lab-building | 6k | `LabBuilding.hpp`, `LabBuilding.cpp`, `ModelCache.hpp`, `ModelCache.cpp` |
| lab-levels | 3k | `LabLevels.hpp`, `LabLevels.cpp`, `ObjectLevels.hpp`, `ObjectLevels.cpp`, `LevelInfo.hpp`, `ObjectLevelsTests.cpp` |
| object-view | 8k | `ObjectView.hpp`, `ObjectView.cpp`, `PlaceholderItems.hpp`, `PlaceholderItems.cpp`, `StreetLamp.hpp`, `TrainLights.hpp`, `ViewerOptions.hpp`, `ViewerOptions.cpp`, `ObjectViewTests.cpp` |
| robot-editor | 6k | `RobotEditor.hpp`, `RobotEditor.cpp` |
| loose-parts | 3k | `LooseParts.hpp`, `LooseParts.cpp`, `LoosePartsTests.cpp` |
| object-panels | 3k | `ObjectPanels.hpp`, `ObjectPanels.cpp`, `BuildingLab.hpp`, `ViewerMain.cpp` |
| centre-look | 10k | `CentreLook.hpp`, `CentreLook.cpp`, `CentreLookTests.cpp`, `CityHallKitTests.cpp` |
| square-spots | 14k | `SquareSpots.hpp`, `SquareSpots.cpp`, `SquareCrowd.hpp`, `SquareCrowd.cpp`, `CitySquare.cpp`, `SquareSpotsTests.cpp`, `SquareCrowdTests.cpp` |
| room-spots | 10k | `RoomSpots.hpp`, `RoomSpots.cpp`, `Interior.hpp`, `SimulationHost.hpp`, `RoomSpotsTests.cpp` |
| square-life | 9k | `CentreSettings.hpp`, `Venues.hpp`, `Weather.hpp`, `Performance.hpp`, `SquareLife.cpp`, `SquareLifeTests.cpp`, `SquareMusicTests.cpp` |
| intercity-train | 6k | `IntercityTrain.hpp`, `IntercityTrain.cpp`, `IntercityTrainTests.cpp`, `ModelBounds.hpp` |
| intercity | 9k | `Intercity.hpp`, `CentreSettings.hpp`, `Guideway.hpp`, `Intercity.cpp`, `IntercityTests.cpp` |
| intercity-view | 12k | `IntercityWay.hpp`, `IntercityWay.cpp`, `IntercityTrain.hpp`, `StationHall.hpp`, `CityIntercity.cpp`, `CityMetroInternal.hpp`, `Intercity.hpp`, `IntercityWayTests.cpp` |
| station-hall | 5k | `StationHall.hpp`, `StationHall.cpp`, `StationHallTests.cpp` |
| view-parks | 2k | `ParkPlan.hpp`, `ParkPlan.cpp`, `ParkPlanTests.cpp` |
| kit-plans | 3k | `KitPlans.hpp`, `KitPlans.cpp`, `SimpleBuilding.hpp`, `KitLook.hpp` |
| step-span | 3k | `StepSpan.hpp`, `Route.hpp`, `StepSpanTests.cpp` |
| selection | 6k | `Selection.hpp`, `WalkPoint.hpp`, `GameSelection.cpp`, `SelectionTests.cpp` |
| street-door | 12k | `StreetDoor.hpp`, `StreetDoor.cpp`, `PlanWays.hpp`, `InteriorCut.hpp`, `BuildingOrnaments.cpp` |
| shop-signs | 2k | `ShopSigns.hpp`, `ShopSigns.cpp`, `ShopSignsTests.cpp` |
| neon-lights | 0k | `NeonLights.hpp`, `NeonLightsTests.cpp` |
| lot-box | 3k | `LotBox.hpp`, `CityPicking.cpp`, `LotBoxTests.cpp` |
| worker-load | 1k | `WorkerLoad.hpp`, `WorkerLoadTests.cpp` |
| save-pickup | 1k | `SavePickup.hpp`, `SavePickupTests.cpp` |
| boot-tests | 4k | `BootAssets.hpp`, `BootAssetsTests.cpp` |
| boot-gl-tests | 5k | `LoadingScreen.hpp`, `Startup.hpp`, `BootTests.cpp` |
| building-doors | 12k | `BuildingKitInternal.hpp`, `BuildingDoors.cpp`, `StreetDoor.cpp`, `StreetFront.hpp`, `StreetFront.cpp` |
| life-rules | 15k | `Staged.hpp`, `World.hpp`, `LifeRulesTests.cpp` |
| city-rules | 11k | `City.hpp`, `Land.hpp`, `CityRulesTests.cpp` |
| facade-rules | 6k | `BuildingKit.hpp`, `SignAds.hpp`, `FacadeRulesTests.cpp` |
| place-rules | 13k | `InteriorCut.hpp`, `FloorRooms.hpp`, `PlanWays.hpp`, `WaySources.hpp`, `PlaceRulesTests.cpp` |
| robot-trial | 6k | `main.cpp`, `Figures.hpp`, `Figures.cpp`, `RobotCrowds.hpp` |

### Simulation library (`sim/`, namespace `mechapunk::sim`)

Every `World` member is implemented in one of several source files, by
topic. Helpers shared between those files live in a private
`*Internal.hpp` next to them; helpers used by one file stay in its
anonymous namespace. `docs/MODULES.md` says which files to open for a task.

| File | What lives there |
| --- | --- |
| `Robot.hpp` | `Robot`, `RobotActivity`, `WearAtAge`: a robot as it is saved; `World.hpp` includes it |
| `Newcomers.hpp`, `Newcomers.cpp` | `Newcomer`, `HomesTaken`, `SeatNewcomers`, `ValidateNewcomers`, and the `World` members that choose newcomers at midnight and let them in when their train opens its doors (REQ-309) |
| `World.hpp` | `WorldState`, `EventKind`/`SimEvent`, gangs (`Gang`, `Stance`), the chronicle (`ChronicleEntry`, declared in `Chronicle.hpp`), the `World` class (every member, grouped by the file implementing it) |
| `World.cpp` | Construction, `FromState`, `Step` (the midnight order), `RunFor`, `UpdateNeeds`, `IsGuestTrip`, `WalkOf` |
| `Behaviour.cpp` | A robot's day: commutes (`ScheduleNextCommute`, `NextShiftStart`, `MaxCommuteLead`), `PlanAtHome`, `IsDayOff`, `LatestHomeTick` |
| `Arrivals.cpp` | A robot's arrival: `Act` (acting when its time comes) and `Arrive` (what a walk's end does) |
| `SquareLife.cpp` | The central square: what a visit gives in dry weather and in rain, and leaving when rain begins (REQ-311); the evening's music and its tips (REQ-312) |
| `Outings.cpp` | `Decide`: where a robot goes in its time off (the venues scored by relief, walk, price and company) |
| `BehaviourPatrols.cpp` | An officer on shift: `NextPatrolAt`, `Patrol` (which venue an officer walks out to, and back) |
| `Walks.cpp` | `StartWalk`: the trip a robot sets off on (walk or metro, the fare, the ride's fields, the route's steps, the `Departed` event) |
| `Generation.cpp` | `World::Generate`, `AssignDorm`, `AssignJob`, robot names |
| `Residents.cpp` | `RentOf`, `ResidentsOf`, `CountResidents`, `CollectRent` |
| `Describe.cpp` | `Describe`, `DescribeRoom`: event and room text |
| `Validation.cpp` | `ValidateWorldState` |
| `ValidationRobot.cpp` | `ValidateRobotItself`: days off, needs, wear, body and hands of a robot, for residents and newcomers alike |
| `ValidationRecords.cpp` | `ValidateRecords`: the gangs, the chronicle and the building projects, checked on load; moved out of `Validation.cpp` unchanged to keep the validation module small |
| `ValidationGuideway.cpp` | `ValidateGuideway`: the track's segments, crossings and platforms and the metro lines' cycles and depots, checked on load |
| `ValidationRoutes.cpp` | `ValidateRoutes`: the steps of a robot's saved trip, that they join up to the walk it is in and name only what the city has |
| `BuildingKinds.hpp` | `BuildingKind`, `BuildingStyle`, `RoomKind`, `ApartmentClass`: moved out of `City.hpp` unchanged to keep the modules that read it small |
| `City.hpp/.cpp` | Streets, stations, buildings, rooms, free plots (`CityLot`, `City::lots`), `GenerateCity` |
| `RoomSpots.hpp`, `RoomSpots.cpp` | `AssignRoomSpots`: who takes which spot in the shown rooms and on the square, kept while a robot stays and while it walks away |
| `CentreLook.hpp`, `CentreLook.cpp` | `ShapeOfSquare`, `SquareSeats`, `MonumentDraws`: how the central square looks, in meters about its middle; the city and the viewer draw the same (REQ-303). `HandsAt`, `ClockWallMeters`, `ClockFaceDraws`, `ClockHandDraws`, `EmblemDraw`: the clocks and the emblem on City Hall (REQ-306) |
| `IntercityTrain.hpp`, `IntercityTrain.cpp` | `IntercityDraws`, `IntercityLampsOf`, `IntercityDoors`, `SeatOf`, `WayOffTrain`: the intercity train of four cars, its doors, lamps and seats, in meters (REQ-307, REQ-310) |
| `StationHall.hpp`, `StationHall.cpp` | `StationHallDraws`, `AlightWay`, `HallWay`: the central station's hall, its platforms, stairs and tracks, and the way of a newcomer through it, about the middle of its lot (REQ-307, REQ-310) |
| `Intercity.hpp`, `Intercity.cpp` | `IntercityLine`, `LayIntercity`, `IntercityTrainAt`: the intercity track behind the station and where its train is at a minute of the day (REQ-308) |
| `IntercityWay.hpp`, `IntercityWay.cpp` | `TunnelMouth`, `PosesOf`, `PortalDraws`: where each car of the train is drawn and which are hidden in the tunnel (REQ-308) |
| `CitySquare.cpp` | The central square's visitors: their ways and their figures (REQ-311) |
| `SquareCrowd.hpp`, `SquareCrowd.cpp` | `SquareCrowd`: who listens when somebody plays on the square, and their ways into the crowd and out of it (REQ-313) |
| `CityIntercity.cpp` | The station, its lamps, the intercity viaduct and trains in the city (REQ-308) |
| `Centre.hpp`, `CityCentre.cpp` | `CityCentre`, `LayCentre`, `CentreLand`, `FrontageAtSquare`, `ClosedToMetro`: the square in the middle of the city, the lots and the strip kept free for it, and its geometry (REQ-302); `RaiseCityHall`, `BuildingsButCivic` (REQ-304) |
| `ValidationCentre.cpp` | `ValidateCentre`: the centre, checked on load before the land is read |
| `CityGrid.cpp` | `LayGrid`, `StationName`: the streets, the crossings and the first stations of a new city's grid; moved out of `City.cpp` unchanged to keep the generation module small |
| `CityApartments.cpp` | `ApartmentClassName`, `Sleeps`, `AreaOf`: what each apartment class gives, its name, how many robots it sleeps and how large it is; moved out of `City.cpp` unchanged to keep the generation module small |
| `CityLookups.cpp` | `City::FindBuilding` and the `RoomIndex` declared in `City.hpp` (`Find`, `RoomsOfKind`): finding a building and rooms in the city; moved out of `City.cpp` unchanged to keep the generation module small |
| `CityPlacement.cpp` | `RandomNodeInColumns`, `Centrality`, `Urbanity`, `Lerp`: where the buildings stand and how tall they rise - picking an intersection with a free corner, measuring how central a node and how urban a city is, and drawing floors and jobs between them; moved out of `City.cpp` unchanged to keep the generation module small (task X, step X4) |
| `CityRouting.cpp` | `RoutePlanner`: Dijkstra distances and shortest paths between the grid's intersections, cached per origin; moved out of `City.cpp` unchanged to keep the generation module small |
| `CityStyle.cpp` | `StyleOf`: the styles each kind of building may have (with the floors each needs and its weight), and the hash of a building's id, kind and floor count that picks one |
| `architect/` (`sim/include/mechapunk/sim/architect/`, `sim/src/architect/`) | The architect group (task S3, moved from `app/` in S3b, namespace `mechapunk`, no glm): the styles' tables (`BuildingStyles.cpp`) and the floor plans (`KitPlan.hpp`, `KitFloorplate.hpp`, `LabPlan.hpp`, `LabTowerHomes.hpp`, `LabMall.hpp`, `LabWorkGrid.hpp`; `LabInteriorPlan.cpp`, `LabInteriorWork.cpp`, `LabInteriorTower.cpp`, `LabInteriorMall.cpp`, `LabInteriorHomes.cpp`), so the sim can take its rooms from them; and `PlanRooms.hpp`/`PlanRooms.cpp` (`HomesOfFloor`, `RoomsOfPlan`: which of a floor's units are the homes and stores it holds, cut to the frames the view draws, task S5b; the workplaces' plan reads `WorkplacePlanParams`, `WorkspaceZonesOfFloor`, `WorkspaceCapacity` and `WorkplaceJobsEstimate` of task S5c, with a file-local copy of the plate helpers the view-frame cap reads until S6c); the pieces, walls and furniture stay in the game |
| `Venues.hpp/.cpp` | `VenueRules` per venue kind (hours, price, effects, capacity), `StaffRules` (also police and crew rooms, and a site's office), `FindStaffRules`, `StaffPerShift`, `JobsAt`, `ShiftSlot` |
| `Careers.hpp/.cpp` | Wages, promotions, firing, `ReviewJobs`, `JobShift`, `JobKey` |
| `CivicOffices.hpp/.cpp` (private) | `ClerkOffices`: how many clerks each office of City Hall has a place for, by the population; `SetClerkShift`; `World::ReviewClerks`, which lets go of those above the places at night (REQ-305) |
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
| `VenueFirms.cpp` | Robots founding venue firms and courier companies, firms opening venues, `WindUpVenueFirms`, `CapitalFor` |
| `CourierFirms.cpp` | Courier companies: how many depots and couriers the city needs, closing a depot, what a delivery costs (`ReviewDepots`, REQ-325) |
| `Property.cpp` | `Transfer`, `Bequeath`, `TradeProperty` (sales, mortgages) |
| `Settlement.cpp` | `SettleEconomy`, `RunCityHall`, `SetPolicyRate` |
| `EconomyStatistics.cpp` | `RecordStatistics`, `GiniPerMille`, sector and emission names, and the builders employed at the site offices |
| `Social.hpp/.cpp` | Interests, bonds, memories (`MemoryKind`, `MemoryText`), talks, `Remember` (also counts daily statistics) |
| `LifeCycle.cpp` | Aging, wear, `Scrap` (with `Bequeath`); who comes instead is in `Newcomers.cpp` |
| `Body.hpp/.cpp` | The five body parts (`BodyPart`, `PartState`, `Body`), which part of a robot `Part` names, and `CapBody`, the cap that holds the head and the torso to what its wear allows |
| `Transit.cpp`, `Metro.hpp/.cpp` | Trip planning, the metro network, timetable, trains, `PlanDriverRun` |
| `Guideway.hpp/.cpp` | The guideway graph (`TrackPoint`, `NodeSide`, `TrackEnd`, `TrackSegment`, `TrackCrossing`, `Platform`, `TrackMove`, `Guideway`) and what the graph answers: `LayLength`, `Straight`, `QuarterArc`, `PoseAt`, `NextMoves`, `Reversed`, `FindPath` (task N, step N1) |
| `Items.hpp/.cpp` | Items as saved objects (`Item`, with the `design` a body part or a garment names, `ItemKind`, `Material`, `Quality`, `ItemPlace`), a kind's rules (`RulesOf`), wear, price and the name the game shows (`WearOf`, `PriceOf`, `ItemName`), and the `ItemIndex` cache of where the city's items are (task P, step P1; the designs and the worn place, REQ-278) |
| `Wardrobe.hpp/.cpp` | The wardrobe's tables - the 79 designs (`Design`), the 20 suits (`Suit`) and the 68 outfits (`Outfit`), of which 60 are for new robots - and the look a robot is drawn with: `FindOutfit` matches a set of designs, `ChooseLook` draws each robot's look from a generator of its own (animated robots, REQ-278) |
| `CityStocking.cpp` | `StockCity`: the stream a city's stock is drawn from and the first stocking of a city, by the targets of `TradeStock.cpp` |
| `GoodsBooks.hpp`, `Trade.hpp`, `TradeSettings.hpp` | The books of goods (`GoodsBooks`), the state of trade (`Trade`), the index of what lies where (`StockIndex`) and the settings of goods (REQ-322) |
| `TradeCustoms.cpp` | `TradeRules` at customs: its trains and shelf, what robots buy there, what a train takes abroad (`Export`), the fee and the money set aside for goods |
| `TradeOrders.cpp` | `TradeRules`: who orders what from whom every hour, what is promised, and the nightly review of deliveries (REQ-325) |
| `TradeWarehouses.cpp` | `TradeRules`: what warehouses keep, where goods without a place go, and which surplus goes to customs (REQ-325, REQ-326) |
| `Warehouses.hpp`, `WarehousePlan.cpp` | The racks and room of a warehouse by its lot, and the size that earns most (`BestWarehouse`) (REQ-330) |
| `WarehouseBooks.hpp`, `TradeWarehouseFirms.cpp` | What a warehouse takes in and pays out; the nightly review that closes one and asks for another (REQ-330) |
| `TradeCouriers.cpp` | `TradeRules`: a courier's shift, loading, unloading and payment (REQ-325) |
| `TradeMaking.cpp` | `TradeRules` of makers: which rooms make goods, the hour's work, what is scarcest, storage and quality |
| `TradeRules.hpp`, `TradeStock.cpp`, `TradeUse.cpp`, `TradeParts.cpp` | `TradeRules`: what each room should have (`TargetsIn`, `ToolOf`; `GoodTargets.hpp`), putting, taking and wearing things and the first stock; serving, shopping and use at home; body parts from stock and from scrapped robots (REQ-322) |
| `ValidationTrade.cpp` | `ValidateTrade`: goods lie in rooms that exist and the books are not negative |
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
| `CityStatic.cpp` | Static batches: buildings, parks, the square, street lamps, City Hall's clock (its hands every frame), and the batches of one new building (`BatchStaticsFor`) |
| `CityMetro.cpp` | Track pieces for the depots, stations, stairs, platforms, `LegsOf`, `StationRoute` |
| `CityTrains.cpp` | `PlaceTrains`: every train of the timetable posed for `TrainModels` (task T3), doors sliding open at a stop, lamps at the cabs |
| `TrainLook.hpp`/`.cpp` | The car as drawn: its meshes, their colours, `CarDraws` (the shell, turned for the car behind, the door leaves, a seat at each seated place, the lamps) |
| `CityTracks.cpp` | The guideway drawn from the saved track (decks, rails, columns, bumpers), `TrainPoseOf`, `CarOnCycle` (each car posed on the cycle) |
| `Underground.hpp`/`.cpp` | The metro below the centre over plain data: where the ground is open, the walls of ramps, tunnels and the station's box, platforms below the street, who is seen down there, and the pavements robots keep to past a ramp |
| `CityUnderground.cpp` | The ground and the centre's streets drawn round their openings, the station opened under glass when it is chosen, the lamps over its platforms |
| `WalkPoint.hpp` | A point of a robot's walk |
| `StepSpan.hpp` | `SpanOf`: which steps of a route are walked together, so that none without time is a leap |
| `RouteWalks.hpp` | The points of a robot's route from the guideway and a train's cars, over plain data: `PlatformFrameOf`, `StairsOf`, `NearerEnd`, `PlatformSpot`, `RiderCar`, `PlaceAboard`, `DoorFor` |
| `LineLists.hpp/.cpp` | Rows of the line and station pages: `FactsOf`, `PlatformsAt`, `LinesAt`, `LineName` |
| `InspectorLine.cpp` | The metro line page and the station page |
| `InspectorSquare.cpp` | The square's visitors and music, on its pages (REQ-313) |
| `InspectorGoods.cpp`, `GoodsLists.hpp/.cpp` | The goods in a room or a robot's hands and its deliveries, and a courier's backpack, on its page (REQ-322, REQ-325, REQ-328) |
| `StatisticsGoods.cpp` | The Goods tab of the statistics: a day's stock and trade, the kinds the city is short of, by-day plots (REQ-327) |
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
| `KitCivic.cpp` | City Hall's front: painted panels, red strips with slits, windows with rooms behind them, ledges, canopy and banners (`CivicMarks`, `PaintCivic`) |
| `sim/src/architect/BuildingStyles.cpp` | The lab's 19 styles (`RulesOf`: lot sizes, floors, facade), their defaults, and `MassingOf`: what each architect puts on the lot (block, tower on a podium, wings, lobby, hall), and the art deco ziggurat steps at the top of each block; megatowers (`MegaTower`): one mass of bodies welded round a machine core, sharing one rhythm of tiers and louvred waists, each body's height set by where it stands and the tower's shape (`Ranks`: level, pyramid, ramp, spiral) |
| `sim/src/architect/Massing.hpp`, `MegaTower.cpp` | `Massing` puts masses on a lot; `MegaTower`, the cluster of bodies the towers and offices are made of (moved out of `BuildingStyles.cpp` unchanged) |
| `BuildingLab.cpp` | `mechapunk-buildings`: one building of the kit on its lot, the tile grid and the street, every parameter in the UI, day/night, cutaway at any floor, a wireframe and block gizmos (hover a block to name it) |
| `LabInterior.hpp` | Interiors of the lab's buildings: `PlanInterior` (homes: the core through every floor, the corridor, a dorm's shared kitchens and shower rooms, shops and lobby, then homes cut on the facade's bays against the demand for each type; workplaces and venues: `PlanWorkInterior`) and `BuildInterior` (their pieces) |
| `sim/src/architect/LabInteriorPlan.cpp` | The architect: core, corridor and shared rooms first, then each strip of bays a bounded knapsack of the home types still wanted; bays left make homes bigger, big homes on the corners |
| `sim/src/architect/LabInteriorHomes.cpp` | The rooms of each home type (studio, one to three bedrooms) and of a dorm's shower room (toilet and shower cubicles), each room with a least and a most width, so wide homes get more rooms and deep ones rows of dining, dressing rooms and studies, never long thin rooms |
| `LabInteriorRooms.cpp` | The furniture, room by room in each unit's frame (bathroom, kitchen, living room, bedroom, dorm room, shared kitchen, shower room, shop, lobby), placed only where it fits; the furniture is sculta meshes with lit `_accent` parts |
| `LabFurnish.hpp` | The furniture placer shared by homes and workplaces: a unit's frame, pieces only where they fit, ways along open zones' inner sides, nothing tall against a window |
| `sim/src/architect/LabInteriorWork.cpp` | The architect of workplaces and venues (offices, mall, mini-market, police station, hospital, shed, factory, warehouse, cinema, theater): the core where all floors overlap, a bar of closed rooms beside it (restrooms, meeting rooms, cells, treatment rooms, stock rooms), the rest open zones by what the building does; halls as one room (a multiplex cut into screens, a theater's stage and auditorium), machine floors as plant; a tower of homes' podium, its floors of homes through `TowerHomes` |
| `sim/src/architect/LabInteriorCivic.hpp`, `sim/src/architect/LabInteriorCivic.cpp` | What each part of City Hall's floors is: the entrance hall and its counters, the papers behind them, offices, the mayor's office, the two halls on top and their walls |
| `sim/src/architect/LabInteriorOffices.hpp`, `sim/src/architect/LabInteriorOffices.cpp` | The rooms of an office floor: rows of rooms along inner corridors cut out of the open office zones, with their doors (REQ-317) |
| `sim/include/mechapunk/sim/architect/CityHallPlan.hpp` | City Hall's inside in numbers: the entrance hall, the grand stair, the floors of the mayor and of the halls |
| `LabInteriorCivicRooms.cpp` | City Hall's furniture: counters, the council chamber, the ceremony hall, the mayor's office, the grand stair with its emblem and the rails of the galleries |
| `LabInteriorOfficeRooms.cpp` | The furniture of an office floor's rooms: team bays, private offices, meeting rooms, kitchens, toilets |
| `sim/include/mechapunk/sim/architect/LabMall.hpp`, `sim/src/architect/LabInteriorMall.cpp` | A shopping centre's floors: a street behind the shops on the front, the atrium joining it to the doors, the core and restrooms on it, the anchors (supermarket, department store, cinema with foyer and screens), the food court with its kiosks, shops of a trade with stock rooms and back of house behind |
| `LabInteriorShops.cpp` | The furniture of shops of a trade (a boutique's shelves, an arcade's machines, a clinic's beds, a charging bay's posts, a cafe's or bar's counter, back bar, stools and tables, a kiosk's counter and kitchen) and of a mall's food court and street |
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
| Aging, wear, scrapping | life-cycle | `LifeCycle.cpp` |
| Newcomers: who comes, on which train, the home and job kept for them | newcomers | `Newcomers.hpp`, `Newcomers.cpp` |
| A robot's body parts, what they wear from, what it holds | bodies | `Body.hpp`, `Body.cpp` |
| Timetable, trains, trips, driver runs | metro | `Metro.cpp`, `Transit.cpp` |
| The guideway's nodes, segments, sides and moves | guideway | `Guideway.cpp` (`NextMoves`, `FindPath`) |
| An item's kind, material, quality, wear, price and name | items | `Items.cpp` (`RulesOf`, `WearOf`, `ItemName`) |
| A robot's designs, suits and outfits, and the look it is drawn with | wardrobe | `Wardrobe.cpp` (`Designs`, `FindOutfit`, `ChooseLook`) |
| When every train runs, the guideway's blocks and where trains hold | timetable | `Timetable.hpp`, `Timetable.cpp` |
| The next ride, where a train is, a driver's run | timetable-queries | `TimetableQueries.cpp` |
| What the metro answered, remembered for trip planning | ride-memory | `RideMemory.hpp`, `RideMemory.cpp` |
| City Hall's clerks: how many, their hours and pay | civic-offices | `CivicOffices.hpp`, `CivicOffices.cpp` (private) |
| Which jobs are open to a robot; who hears of them at night | openings | `Openings.hpp`, `Openings.cpp` (private) |
| Which homes stand free at night, by rent | free-homes | `FreeHomes.hpp`, `FreeHomes.cpp` (private) |
| A robot's trip as steps: its car, place, doors and platform end | routes | `Route.hpp`, `Route.cpp` |
| Elevator cars, who calls them and where they go | elevators | `Elevators.hpp`, `Elevators.cpp` |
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
| Where lift shafts are, riders going with their car, cars and doors drawn | lifts | `LiftShafts.cpp`, `LiftRide.hpp`, `CityLifts.cpp` |
| Which robots are placed each picture, and the walks kept for them (REQ-363) | step-ways | `RobotPace.cpp`, `StepWays.cpp` |
| Where robots wait for a lift, and their walk to it and into the car (REQ-362) | lift-queue | `LiftQueue.cpp`, `CityLiftQueue.cpp` |
| A way's detours round a floor's walls (task S6f) | plan-detours | `PlanDetours.cpp` |
| Metro lines, stations, depots | view-metro, metro-draws | `CityMetro.cpp`, `CityDepots.cpp`, `MetroDraws.cpp` |
| How a train looks and is drawn | metro-look | `TrainLook.cpp`, `CityTrains.cpp` |
| How the viaduct, piers, platforms' canopies and buffer stops look | metro-infra | `InfraLook.cpp` |
| The glass roofs over the platforms' canopies (task AF1) | station-roofs | `CityStationRoofs.cpp` |
| The metro below the centre: openings, tunnels, the station there | underground, view-ground | `Underground.cpp`, `CityUnderground.cpp` |
| How the track and the trains on it are drawn | view-tracks | `CityTracks.cpp` |
| The points of a robot's route: platforms, stairs, a car's places and doors | route-walks | `RouteWalks.hpp` |
| Drawing the open floor of a building | view-interiors | `CityInteriors.cpp`, `InteriorCut.hpp`, `InteriorCut.cpp` |
| The box round the selected room (REQ-331) | room-box | `RoomBox.hpp` |
| Cartons: how many, their labels, their places on racks and on a floor (REQ-329) | carton-shelves | `CartonShelves.cpp` |
| Goods on shop shelves and back bars (REQ-334) | shelf-goods | `ShelfGoods.cpp` |
| Selecting a box of goods, its page and outline (REQ-357) | stored-boxes | `StoredBoxes.cpp`, `CityCartons.cpp`, `InspectorGoods.cpp` |
| How much a shop stocks: its shelves, and which unit each room stands in (REQ-335) | shop-stock | `RoomUnits.cpp`, `GoodTargets.hpp`, `TradeStock.cpp` |
| A room of its own for every business (REQ-333) | business-rooms | `LabInteriorPlan.cpp`, `FloorRooms.cpp` |
| Which rooms show goods as cartons: makers, customs, courier depots (REQ-329) | carton-rooms | `CartonRooms.cpp`, `CityCartons.cpp` |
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
