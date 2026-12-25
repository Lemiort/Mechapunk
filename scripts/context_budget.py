#!/usr/bin/env python3
"""Keeps every module of Mechapunk small enough for a small model's context.

A module is what one task needs open at once: its sources, the headers it
leans on, and its tests. A small model has about 57k tokens; a module may use
at most MODULE_BUDGET of them, leaving the rest for instructions, the guide's
section and the work itself. No single file may exceed FILE_BUDGET.

Run it from the repository root (ctest runs it as ContextBudget):
    python scripts/context_budget.py            # check, print the table
    python scripts/context_budget.py --markdown # the table for docs/MODULES.md

When you add a source file, add it to a module below. When a module grows past
its budget, split a file (see docs/MODULES.md, "Splitting a file").
"""

import pathlib
import sys

BYTES_PER_TOKEN = 3.5
FILE_BUDGET = 10_000
MODULE_BUDGET = 25_000

I = "sim/include/mechapunk/sim/"
MODULES = {
    "world": [I + "World.hpp", "sim/src/WorldInternal.hpp", "sim/src/World.cpp",
              "sim/src/Behaviour.cpp", "sim/src/Residents.cpp", "tests/WorldTests.cpp"],
    "arrivals": [I + "World.hpp", "sim/src/WorldInternal.hpp",
                 "sim/src/Arrivals.cpp", "tests/WorldTests.cpp"],
    "outings": [I + "World.hpp", "sim/src/WorldInternal.hpp", "sim/src/Outings.cpp",
                "tests/WorldTests.cpp"],
    "officer-patrols": [I + "World.hpp", "sim/src/WorldInternal.hpp",
                        "sim/src/BehaviourPatrols.cpp", "tests/WorldTests.cpp"],
    "walks": [I + "World.hpp", I + "Trip.hpp", "sim/src/WorldInternal.hpp", "sim/src/Walks.cpp",
              "sim/src/Transit.cpp", "tests/TransitTests.cpp"],
    "routes": [I + "Ids.hpp", I + "Route.hpp", "sim/src/Route.cpp",
               "tests/RouteTests.cpp"],
    "elevators": [I + "City.hpp", I + "Route.hpp", I + "Elevators.hpp", "sim/src/Elevators.cpp",
                  "tests/ElevatorTests.cpp", "tests/NavigationTests.cpp"],
    "boarding": [I + "Timetable.hpp", I + "Route.hpp", I + "Boarding.hpp", "sim/src/Boarding.cpp",
                 "tests/BoardingTests.cpp"],
    "generation": [I + "World.hpp", "sim/src/WorldInternal.hpp", "sim/src/Generation.cpp",
                   I + "City.hpp", "sim/src/City.cpp",
                   "sim/src/Names.hpp", "tests/CityTests.cpp"],
    "city-buildings": [I + "City.hpp", "sim/src/CityInternal.hpp",
                       "sim/src/CityApartments.cpp", "sim/src/CityBuildings.cpp",
                       "sim/src/CityLookups.cpp", "sim/src/CityPlacement.cpp",
                       "sim/src/HousingDemand.cpp",
                       "tests/CityTests.cpp", "tests/CityHomesTests.cpp",
                       "tests/CityWorkplacesTests.cpp",
                       "sim/src/CityWorkplaceTypes.hpp"],
    "city-rooms": [I + "City.hpp", I + "Random.hpp", I + "Venues.hpp",
                   "tests/CityRoomsTests.cpp"],
    "metro-authority": [I + "World.hpp", "sim/src/MetroAuthority.cpp", "tests/MetroAuthorityTests.cpp"],
    "streets": [I + "City.hpp", "sim/src/Streets.cpp", "tests/StreetsTests.cpp"],
    "land": [I + "City.hpp", I + "Ids.hpp", I + "Land.hpp", "sim/src/Land.cpp",
             "tests/LandTests.cpp"],
    "seed-town": [I + "City.hpp", "tests/SeedTownTests.cpp"],
    "city-streets": [I + "World.hpp", I + "City.hpp", "sim/src/CityRouting.cpp",
                     "tests/CityStreetTests.cpp"],
    "city-styles": [I + "City.hpp", "sim/src/City.cpp", "sim/src/CityStyle.cpp",
                    "tests/CityStyleTests.cpp"],
    "city-venues": [I + "City.hpp", I + "Random.hpp", I + "Venues.hpp",
                    I + "World.hpp", "tests/CityVenueStyleTests.cpp"],
    "validation": [I + "World.hpp", "sim/src/Validation.cpp", "sim/src/Describe.cpp",
                   "tests/ValidationTests.cpp"],
    "guideway-validation": [I + "Guideway.hpp", I + "TrackLaying.hpp",
                            I + "City.hpp", "sim/src/ValidationGuideway.cpp"],
    "route-validation": [I + "World.hpp", I + "Route.hpp",
                         "sim/src/ValidationRoutes.cpp",
                         "tests/ValidationRouteTests.cpp"],
    "money": [I + "World.hpp", I + "Economy.hpp", "sim/src/EconomyInternal.hpp",
              "sim/src/Economy.cpp", "sim/src/Money.cpp", "tests/EconomyTests.cpp"],
    "settlement": [I + "World.hpp", I + "Economy.hpp", "sim/src/EconomyInternal.hpp",
                   "sim/src/Settlement.cpp"],
    "property": [I + "World.hpp", I + "Economy.hpp", "sim/src/EconomyInternal.hpp",
                 "sim/src/Property.cpp", "tests/HousingTests.cpp"],
    "founding": [I + "World.hpp", I + "Economy.hpp", "sim/src/EconomyInternal.hpp",
                 "sim/src/Founding.cpp", "sim/src/Banks.cpp", "sim/src/Corporations.cpp",
                 "tests/BanksTests.cpp"],
    "units": [I + "World.hpp", I + "Economy.hpp", "sim/src/EconomyInternal.hpp",
              "sim/src/Units.cpp", "tests/VenueTests.cpp"],
    "venue-firms": [I + "World.hpp", I + "Economy.hpp", "sim/src/EconomyInternal.hpp",
                    "sim/src/VenueFirms.cpp", "tests/VenueFirmsTests.cpp"],
    "statistics": [I + "Economy.hpp", "sim/src/EconomyInternal.hpp",
                   "sim/src/EconomyStatistics.cpp", "app/Statistics.hpp",
                   "app/StatisticsInternal.hpp", "app/Statistics.cpp",
                   "app/StatisticsChronicle.cpp", "app/StatisticsConstruction.cpp"],
    "statistics-transport": ["app/StatisticsInternal.hpp", "app/StatisticsTransport.cpp", "app/LineLists.hpp"],
    "careers": [I + "World.hpp", I + "Careers.hpp", I + "Construction.hpp", "sim/src/Careers.cpp",
                I + "Venues.hpp", "sim/src/Venues.cpp", "tests/CareersTests.cpp"],
    "careers-wages": [I + "World.hpp", I + "Careers.hpp", "tests/CareersWagesTests.cpp"],
    "careers-homes": [I + "World.hpp", I + "Careers.hpp", "sim/src/FreeHomes.hpp",
                      "sim/src/CareersHomes.cpp", "tests/CareersHomesTests.cpp"],
    "free-homes": ["sim/src/FreeHomes.hpp", "sim/src/FreeHomes.cpp", "tests/FreeHomesTests.cpp"],
    "openings": [I + "World.hpp", "sim/src/Openings.hpp", "sim/src/Openings.cpp",
                 "tests/OpeningsTests.cpp"],
    "careers-sites": [I + "World.hpp", I + "Careers.hpp", I + "Construction.hpp",
                      "tests/CareersSitesTests.cpp"],
    "social": [I + "World.hpp", I + "Social.hpp", "sim/src/Social.cpp",
               "tests/SocialTests.cpp"],
    "life-cycle": [I + "World.hpp", I + "Construction.hpp", "sim/src/LifeCycle.cpp",
                   "tests/LifeCycleTests.cpp"],
    "bodies": [I + "Body.hpp", I + "World.hpp", "sim/src/Body.cpp", "tests/BodyTests.cpp"],
    "body-repairs": [I + "Body.hpp", I + "World.hpp", "sim/src/BodyRepairs.cpp"],
    "metro": [I + "Metro.hpp", "sim/src/Metro.cpp", "sim/src/Transit.cpp",
              "tests/MetroTests.cpp", "tests/TransitTests.cpp"],
    "ride-memory": [I + "RideMemory.hpp", I + "Metro.hpp", "sim/src/RideMemory.cpp",
                    "tests/RideMemoryTests.cpp"],
    "transit-growth": [I + "Metro.hpp", "sim/src/TransitGrowth.cpp", "tests/TransitGrowthTests.cpp"],
    "guideway": [I + "Guideway.hpp", "sim/src/Guideway.cpp", "tests/GuidewayTests.cpp"],
    "track-laying": [I + "Guideway.hpp", I + "City.hpp", I + "TrackLaying.hpp",
                     "sim/src/TrackLaying.cpp", "tests/TrackLayingTests.cpp"],
    "track-extension": [I + "Guideway.hpp", I + "City.hpp", I + "TrackLaying.hpp",
                        "sim/src/TrackExtension.cpp", "tests/TrackExtensionTests.cpp"],
    "track-edits": [I + "Guideway.hpp", I + "TrackLaying.hpp", "sim/src/TrackEdits.cpp",
                    "tests/TrackExtensionTests.cpp"],
    "network-plan": [I + "NetworkPlan.hpp", I + "City.hpp", I + "TrackLaying.hpp", "sim/src/NetworkPlan.cpp",
                     "tests/TransitGrowthTests.cpp"],
    "depot-track": [I + "Guideway.hpp", I + "City.hpp", I + "TrackLaying.hpp",
                    "sim/src/DepotTrack.cpp", "tests/DepotTrackTests.cpp"],
    "track-paths": [I + "Guideway.hpp", I + "City.hpp", I + "TrackLaying.hpp",
                    "sim/src/TrackPaths.cpp", "tests/TrackPathsTests.cpp",
                    "tests/TrackMarksTests.cpp"],
    "timetable": [I + "Guideway.hpp", I + "Metro.hpp", I + "Timetable.hpp",
                  "sim/src/Timetable.cpp", "tests/TimetableTests.cpp"],
    "timetable-queries": [I + "Metro.hpp", I + "Timetable.hpp", "sim/src/TimetableQueries.cpp",
                          "tests/TimetableRideTests.cpp"],
    "items": [I + "Items.hpp", "sim/src/Items.cpp", "tests/ItemTests.cpp",
              I + "Ids.hpp", I + "Random.hpp", I + "City.hpp", I + "World.hpp",
              I + "Save.hpp", "sim/src/CityWorkplaceTypes.hpp"],
    "wardrobe": [I + "Wardrobe.hpp", "sim/src/Wardrobe.cpp",
                 "tests/WardrobeTests.cpp"],
    "stocking": ["sim/src/CityStocking.cpp", "tests/ItemTests.cpp",
                 I + "Items.hpp", I + "Ids.hpp", I + "Random.hpp", I + "City.hpp",
                 I + "World.hpp", I + "Save.hpp", "sim/src/CityWorkplaceTypes.hpp"],
    "saves": [I + "Save.hpp", "sim/src/Save.cpp", "sim/src/Migrations.hpp", "sim/src/Migrations.cpp",
              "tests/SaveTests.cpp", "tests/SaveFixtureTests.cpp"],
    "settings": [I + "Settings.hpp", "sim/src/Settings.cpp", "tests/SettingsTests.cpp"],
    "basics": [I + "GameTime.hpp", I + "Ids.hpp", I + "Random.hpp", I + "Weather.hpp",
               "sim/src/GameTime.cpp", "sim/src/Random.cpp", "sim/src/Weather.cpp",
               "tests/RandomTests.cpp", "tests/WeatherTests.cpp"],
    "runner": [I + "World.hpp", "tools/sim_runner/main.cpp", "tools/sim_runner/SpeedReport.hpp"],
    "speed-report": ["tools/sim_runner/SpeedReport.hpp", "tools/sim_runner/SpeedReport.cpp",
                     "tests/SpeedReportTests.cpp"],
    "view-core": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityView.cpp",
                  "app/CityStatic.cpp"],
    "view-picking": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityPicking.cpp"],
    "view-lights": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityLights.cpp",
                    "app/CitySky.cpp", "app/CityInteriorsLights.cpp"],
    "view-massing": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityMassing.cpp",
                     I + "architect/BuildingPlan.hpp", "app/KitLook.hpp"],
    "site-style": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp", I + "City.hpp",
                   "tests/SiteStyleTests.cpp"],
    "view-robots": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityRobots.cpp",
                    I + "Metro.hpp"],
    "view-drivers": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityDrivers.cpp",
                     I + "Metro.hpp"],
    "floor-rooms": ["app/FloorRooms.hpp", "app/FloorRooms.cpp",
                    "tests/FloorRoomsTests.cpp", "app/Interior.hpp",
                        "app/InteriorCut.hpp", "app/BuildingKit.hpp",
                        I + "architect/LabPlan.hpp", "app/Props.hpp", I + "City.hpp"],
    "plan-ways": ["app/PlanWays.hpp", "app/PlanWays.cpp", "tests/PlanWaysTests.cpp", "app/PlanDetours.hpp",
                  "app/Interior.hpp", I + "architect/LabPlan.hpp",
                  I + "architect/KitPlan.hpp"],
    "plan-detours": ["app/PlanDetours.hpp", "app/PlanDetours.cpp", "app/PlanWays.hpp",
                     I + "architect/LabPlan.hpp"],
    "view-metro": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityMetroInternal.hpp",
                   "app/CityMetro.cpp", "app/CityDepots.cpp", I + "Metro.hpp"],
    "station-roofs": ["app/CityStationRoofs.cpp", "app/CityView.hpp", "app/CityViewInternal.hpp",
                      "app/CityMetroInternal.hpp"],
    "sign-ads": ["app/SignAds.hpp", "app/SignAds.cpp", "scripts/make_ad_textures.py"],
    "view-routes": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityMetroInternal.hpp",
                    "app/CityRoutes.cpp", I + "Route.hpp", "app/Interior.hpp"],
    "route-walks": ["app/RouteWalks.hpp", "app/CityViewInternal.hpp", "app/CityMetroInternal.hpp",
                    "app/Interior.hpp", I + "Route.hpp", "tests/RouteWalksTests.cpp",
                    "tests/WaySources.hpp"],
    "view-tracks": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityMetroInternal.hpp",
                    "app/CityTracks.cpp", I + "Guideway.hpp"],
    "view-interiors": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityInteriors.cpp",
                       "app/Interior.hpp", "app/InteriorCut.hpp", "app/InteriorCut.cpp"],
    "floor-ways": ["app/Interior.hpp", "app/InteriorCut.hpp",
                   "app/FloorRooms.hpp", "app/PlanWays.hpp", "tests/LayoutTests.cpp",
                   "tests/WaySources.hpp", "tests/InteriorCutTests.cpp"],
    "building-kit": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/KitFloorplate.hpp",
                     "app/BuildingKitInternal.hpp", "app/BuildingKit.cpp",
                     "sim/src/architect/BuildingStyles.cpp", "tests/BuildingKitTests.cpp"],
    "kit-corners": ["app/BuildingKit.hpp", "app/KitCorners.cpp", "tests/KitCornerTests.cpp", "app/InteriorWindows.hpp",
                    "app/InteriorWindowLook.hpp", "app/InteriorWindowLook.cpp", "assets/shaders/InteriorWindow.fsh"],
    "building-features": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/KitFloorplate.hpp",
                          "app/BuildingKitInternal.hpp", "app/BuildingFeatures.cpp", "tests/MassingTests.cpp"],
    "building-ornaments": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/KitFloorplate.hpp",
                           "app/BuildingKitInternal.hpp", "app/BuildingOrnaments.cpp"],
    "building-windows": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/KitFloorplate.hpp",
                         "app/BuildingKitInternal.hpp", "app/BuildingWindows.cpp"],
    "building-lab": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", "app/KitLook.hpp", "app/BuildingLab.cpp", "app/GameRenderer.hpp",
                     "app/OrbitCamera.hpp", "app/LabLines.hpp", "app/LabPanels.hpp", "app/UserData.hpp"],
    "lab-lines": ["app/LabLines.hpp", "app/LabLines.cpp", "app/LabVertex.hpp"],
    "game-kit": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/BuildingPlan.hpp",
                 I + "architect/PlanRooms.hpp", "app/KitLook.hpp", "app/KitLook.cpp",
                 "sim/src/architect/BuildingPlan.cpp", "sim/src/architect/PlanRooms.cpp",
                 "tests/BuildingPlanTests.cpp", "tests/PlanFitsShellTests.cpp"],
    "lab-panels": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", "app/LabPanels.hpp", "app/LabPanels.cpp"],
    "lab-plan": [I + "architect/KitPlan.hpp", I + "architect/KitFloorplate.hpp", I + "architect/LabPlan.hpp",
                 "sim/src/architect/LabInteriorPlan.cpp"],
    "lab-interior": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", "app/LabInterior.hpp", I + "architect/LabPlan.hpp",
                     "app/LabInteriorWalls.cpp", "tests/LabInteriorTests.cpp"],
    "lab-rooms": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/LabPlan.hpp", "app/LabFurnish.hpp",
                  "app/LabInteriorRooms.cpp"],
    "lab-work": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/KitFloorplate.hpp", "app/LabInterior.hpp", I + "architect/LabPlan.hpp",
                 I + "architect/LabWorkGrid.hpp", I + "architect/LabTowerHomes.hpp", I + "architect/LabMall.hpp",
                 "sim/src/architect/LabInteriorWork.cpp", "tests/LabWorkInteriorTests.cpp"],
    "lab-mall": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/KitFloorplate.hpp", I + "architect/LabPlan.hpp",
                 I + "architect/LabWorkGrid.hpp", I + "architect/LabMall.hpp", "sim/src/architect/LabInteriorMall.cpp"],
    "lab-shops": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/LabPlan.hpp", "app/LabFurnish.hpp",
                  "app/LabInteriorShops.cpp"],
    "lab-tower": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/KitFloorplate.hpp", I + "architect/LabPlan.hpp",
                  I + "architect/LabWorkGrid.hpp", I + "architect/LabTowerHomes.hpp", "sim/src/architect/LabInteriorTower.cpp"],
    "lab-work-rooms": ["app/BuildingKit.hpp", I + "architect/KitPlan.hpp", I + "architect/LabPlan.hpp", "app/LabFurnish.hpp",
                       "app/LabInteriorWorkRooms.cpp"],
    "lab-homes": [I + "architect/LabPlan.hpp", "sim/src/architect/LabInteriorHomes.cpp"],
    "boot-assets": ["app/BootAssets.hpp", "app/BootAssets.cpp"],
    "rendering": ["app/GameRenderer.hpp", "app/GameRenderer.cpp", "app/Finish.hpp", "app/Props.hpp",
                  "app/Props.cpp", "app/ModelSet.hpp", "tests/FigureTests.cpp", "app/Rain.hpp", "app/Rain.cpp", "app/OrbitCamera.hpp"],
    "palette": ["app/MaterialPalette.cpp"],
    "interior-windows": ["app/InteriorWindows.hpp", "app/InteriorWindows.cpp", "app/InteriorWindowLook.hpp",
                         "app/InteriorWindowLook.cpp", "tests/InteriorWindowTests.cpp",
                         "assets/shaders/InteriorWindow.vsh", "assets/shaders/InteriorWindow.fsh",
                         "scripts/make_interior_atlas.py"],
    "ui": ["app/main.cpp", "app/Game.hpp", "app/GameWindow.cpp", "app/GameSelection.cpp",
           "app/GamePanels.cpp", "app/GameLookAt.cpp",
           "app/SimulationHost.hpp", "app/Platform.hpp"],
    "simulation-host": ["app/PublishPolicy.hpp", "app/SimulationHost.hpp",
                        "app/SimulationHost.cpp", "tests/PublishPolicyTests.cpp",
                        "tests/SimulationHostTests.cpp"],
    "startup": ["app/Startup.hpp", "app/Startup.cpp", "app/UserData.hpp", "app/Platform.hpp",
                "tests/UserDataTests.cpp"],
    "loading-screen": ["app/LoadingScreen.hpp", "app/LoadingScreen.cpp"],
    "menu": ["app/MainMenu.hpp", "app/MainMenu.cpp", "tests/MenuTests.cpp"],
    "pause-menu": ["app/PauseMenu.hpp", "app/PauseMenu.cpp", "app/GamePause.cpp",
                   "tests/PauseMenuTests.cpp"],
    "graphics-settings": ["app/GraphicsSettings.hpp", "app/GraphicsSettings.cpp",
                          "tests/GraphicsSettingsTests.cpp"],
    "updater": ["app/Updater.hpp", "app/Updater.cpp", "app/UpdateFiles.hpp",
                "tools/updater/UpdateApply.hpp", "tools/updater/Process.hpp",
                "tools/updater/main.cpp", "tests/UpdateVersionTests.cpp",
                "tests/UpdateFilesTests.cpp", "tests/UpdateApplyTests.cpp"],
    "ui-theme": ["app/UiTheme.hpp", "app/UiTheme.cpp", "app/UiPanels.cpp"],
    "body-lists": ["app/BodyLists.hpp", "app/BodyLists.cpp", "tests/BodyListsTests.cpp"],
    "route-lists": ["app/RouteLists.hpp", "app/RouteLists.cpp", "tests/RouteListsTests.cpp"],
    "sockets": ["app/Sockets.hpp", "tests/SocketsTests.cpp"],
    "metro-models": ["scripts/export_forma.py", "tests/MetroModelTests.cpp"],
    "view-navigation": ["app/CityView.hpp", "app/CityViewInternal.hpp", "app/CityNavigation.cpp", "app/LabVertex.hpp"],
    "metro-infra": ["app/InfraLook.hpp", "app/InfraLook.cpp", "app/CityMetroInternal.hpp", "app/ModelSet.hpp",
                    "tests/InfraLookTests.cpp"],
    "metro-look": ["app/TrainLook.hpp", "app/TrainLook.cpp", "app/CityTrains.cpp", "app/Sockets.hpp",
                   "tests/MetroModelTests.cpp"],
    "line-lists": ["app/LineLists.hpp", "app/LineLists.cpp", "tests/LineListsTests.cpp"],
    "organization-lists": ["app/OrganizationLists.hpp", "app/OrganizationLists.cpp",
                           "tests/OrganizationListsTests.cpp"],
    "project-lists": ["app/ProjectLists.hpp", "app/ProjectLists.cpp",
                      "tests/ProjectListsTests.cpp"],
    "inspector": ["app/Inspector.hpp", "app/Inspector.cpp", "app/Links.hpp",
                  "app/Links.cpp", "app/InspectorInternal.hpp",
                  "app/InspectorOrganization.cpp", "app/InspectorGang.cpp"],
    "line-pages": ["app/InspectorLine.cpp", "app/InspectorInternal.hpp", "app/Links.hpp",
                   "app/LineLists.hpp", "app/Inspector.hpp"],
    "robot-pages": ["app/InspectorRobot.cpp", "app/InspectorInternal.hpp",
                    "app/Links.hpp", "app/Inspector.hpp"],
    "project-pages": ["app/InspectorProject.cpp", "app/InspectorInternal.hpp",
                      "app/Links.hpp", "app/ProjectLists.hpp", "app/Inspector.hpp"],
    "chronicle-pages": ["app/InspectorHistory.cpp", "app/InspectorChronicle.cpp",
                        "app/ChroniclePagesInternal.hpp", "app/InspectorInternal.hpp",
                        "app/Links.hpp", "app/ChronicleLists.hpp", "app/Inspector.hpp"],
    "gangs": [I + "Gangs.hpp", "sim/src/Gangs.cpp", "sim/src/GangFounding.cpp", "tests/GangRosterTests.cpp",
              "tests/GangCrimeTests.cpp", "tests/GangGrowthTests.cpp"],
    "gang-officer": [I + "Gangs.hpp", "tests/GangOfficerTests.cpp"],
    "staged": ["tests/Staged.hpp", "tests/Staged.cpp", "tests/StagedTests.cpp"],
    "staged-crime": ["tests/Staged.hpp", "tests/StagedCrimeTests.cpp"],
    "staged-life": ["tests/Staged.hpp", "tests/StagedLifeTests.cpp"],
    "staged-city": ["tests/Staged.hpp", "tests/StagedCityTests.cpp"],
    "functional": ["tests/functional/Functional.hpp", "tests/functional/Functional.cpp",
                   "tests/functional/CityHousingClaims.cpp", "tests/functional/MetroGrowthClaims.cpp"],
    "gang-lists": ["app/GangLists.hpp", "app/GangLists.cpp", "tests/GangListsTests.cpp"],
    "chronicle-lists": ["app/ChronicleLists.hpp", "app/ChronicleLists.cpp",
                        "tests/ChronicleListsTests.cpp"],
    "chronicle": [I + "Chronicle.hpp", "sim/src/Chronicle.cpp", "tests/ChronicleTests.cpp", "tests/StagedCityTests.cpp",
                  I + "World.hpp"],
    "construction-rules": ["sim/src/ConstructionRules.hpp", "sim/src/ConstructionRules.cpp"],
    "zoning": [I + "Construction.hpp", "sim/src/Zoning.cpp",
               "tests/StagedCityTests.cpp"],
    "construction": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp",
                     I + "World.hpp", "tests/ConstructionTests.cpp"],
    "construction-plots": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp",
                           I + "World.hpp", "tests/ConstructionPlotsTests.cpp"],
    "construction-demand": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp",
                            I + "World.hpp", "tests/ConstructionDemandTests.cpp"],
    "site-office": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp",
                    I + "World.hpp", "tests/SiteOfficeTests.cpp"],
    "site-supplies": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp",
                      I + "World.hpp", "tests/SiteSuppliesTests.cpp"],
    "construction-counters": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp",
                              I + "World.hpp", "tests/ConstructionCountersTests.cpp"],
    "construction-workplaces": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp",
                                I + "World.hpp", "tests/ConstructionWorkplacesTests.cpp"],
    "construction-homes": [I + "Construction.hpp", "sim/src/Construction.cpp", "sim/src/ConstructionRules.hpp",
                           I + "World.hpp", "tests/ConstructionHomesTests.cpp"],
    "construction-floors": [I + "Construction.hpp", "sim/src/ConstructionFloors.cpp",
                            "sim/src/ConstructionRules.hpp", I + "World.hpp",
                            "tests/ConstructionTests.cpp"],
    "construction-demolition": [I + "Construction.hpp", "sim/src/ConstructionDemolition.cpp",
                                "sim/src/ConstructionRules.hpp", I + "World.hpp",
                                "tests/StagedCityTests.cpp"],
    "construction-redevelopment": [I + "Construction.hpp", "sim/src/ConstructionRedevelopment.cpp",
                                   "sim/src/ConstructionRules.hpp", I + "World.hpp",
                                   "tests/ConstructionRedevelopmentTests.cpp"],
    "construction-sites": [I + "Construction.hpp", "sim/src/ConstructionSites.cpp",
                           "sim/src/ConstructionRules.hpp", I + "World.hpp"],
    "construction-workplace-redevelopment": [I + "Construction.hpp",
                                             "sim/src/ConstructionWorkplaceRedevelopment.cpp",
                                             "sim/src/ConstructionRules.hpp", I + "World.hpp",
                                             "tests/ConstructionWorkplaceRedevelopmentTests.cpp"],
    "robot-assets": ["app/RobotAssets.hpp", "app/RobotAssets.cpp",
                     "tests/RobotAssetsTests.cpp"],
    "robot-crowds": ["app/RobotCrowds.hpp", "app/RobotCrowds.cpp",
                     "tests/RobotCrowdsTests.cpp"],
    "robot-pack": ["scripts/pack_robot_parts.py"],
    "robot-trial": ["tools/robot_trial/main.cpp", "tools/robot_trial/Figures.hpp",
                    "tools/robot_trial/Figures.cpp", "app/RobotCrowds.hpp"],
}
SOURCE_DIRS = ["sim", "app", "tests", "tools"]


def tokens(path: pathlib.Path) -> int:
    # Line endings as git stores them: a checkout with CRLF is no bigger.
    data = path.read_bytes()
    return round((len(data) - data.count(b"\r")) / BYTES_PER_TOKEN)


def main() -> int:
    root = pathlib.Path(__file__).resolve().parent.parent
    problems = []
    sources = sorted(
        p.relative_to(root).as_posix()
        for d in SOURCE_DIRS
        for p in (root / d).rglob("*")
        if p.suffix in (".cpp", ".hpp") and "fixtures" not in p.parts)
    listed = {f for files in MODULES.values() for f in files}
    for source in sources:
        if source not in listed:
            problems.append(f"{source} is in no module: add it to MODULES")
        size = tokens(root / source)
        if size > FILE_BUDGET:
            problems.append(f"{source} has about {size} tokens, over {FILE_BUDGET}: split it")
    rows = []
    for name, files in MODULES.items():
        missing = [f for f in files if not (root / f).exists()]
        for f in missing:
            problems.append(f"module {name}: {f} does not exist")
        total = sum(tokens(root / f) for f in files if f not in missing)
        rows.append((name, total, files))
        if total > MODULE_BUDGET:
            problems.append(f"module {name} has about {total} tokens, over {MODULE_BUDGET}")
    if "--markdown" in sys.argv:
        print("| Module | Tokens | Files |")
        print("|---|---:|---|")
        for name, total, files in rows:
            names = ", ".join(f"`{f.split('/')[-1]}`" for f in files)
            print(f"| {name} | {total // 1000}k | {names} |")
    else:
        for name, total, _ in rows:
            print(f"{total:7d}  {name}")
    for problem in problems:
        print("PROBLEM:", problem, file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
