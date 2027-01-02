cmake_minimum_required(VERSION 3.21 FATAL_ERROR)
project(Mechapunk LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED YES)
set(CMAKE_CXX_EXTENSIONS NO)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The release version (task AJ): it names the bundle and is compiled into
# the game, which shows it and compares it with GitHub Releases.
set(MECHAPUNK_VERSION "0.1.0" CACHE STRING "Release version")

# The engine is the Conan package nee/0.1.0 and brings GLFW, spdlog, GLM and
# Dear ImGui with it. The simulation writes its saves with glaze.
find_package(nee REQUIRED CONFIG)
find_package(glaze CONFIG REQUIRED)
# The update's zip extraction (decision 14): miniz carries the zip the
# release serves, where decision 11 named the tar.exe Windows ships. The
# download (decision 15) is libcurl in-process: Schannel on Windows, the
# OS' own TLS; openssl elsewhere.
find_package(miniz CONFIG REQUIRED)
# The conan package is libcurl; its CMake config file and target carry the
# upstream names (CURLConfig.cmake, CURL::libcurl).
find_package(CURL CONFIG REQUIRED)

include(CTest)

# Headless simulation library and its command-line runner.
add_subdirectory(sim)
add_executable(mechapunk-sim tools/sim_runner/main.cpp tools/sim_runner/SpeedReport.cpp)
target_link_libraries(mechapunk-sim PRIVATE mechapunk::sim)

# Floor plans and prop models: geometry only, shared by the game and tests.
add_library(mechapunk_layout STATIC
    app/BodyLists.cpp
    app/GoodsLists.cpp
    app/RouteLists.cpp
    app/ChronicleLists.cpp
    app/GangLists.cpp
    app/LineLists.cpp
    app/TrainLists.cpp
    app/BuildingKit.cpp
    app/BuildingBatches.cpp
    app/BuildingDistricts.cpp
    app/BuildingLevel.cpp
    app/FacadeLook.cpp
    app/ParkPlan.cpp
    app/WindowMap.cpp
    app/TrackCells.cpp
    app/FacadeExamples.cpp
    app/FacadeKinds.cpp
    app/FacadeTiles.cpp
    app/SimpleBuilding.cpp
    app/SignAds.cpp
    app/KitCorners.cpp
    app/InteriorCut.cpp
    app/FloorRooms.cpp
    app/SpotTasks.cpp
    app/PlanWays.cpp
    app/LiftShafts.cpp
    app/LiftQueue.cpp
    app/StepWays.cpp
    app/RobotPace.cpp
    app/PlanDetours.cpp
    app/StreetDoor.cpp
    app/KitLook.cpp
    app/FurnitureLook.cpp
    app/InteriorWindows.cpp
    app/BuildingFeatures.cpp
    app/KitCivic.cpp
    app/KitHalls.cpp
    app/BuildingOrnaments.cpp
    app/BuildingDoors.cpp
    app/StreetFront.cpp
    app/ShopSigns.cpp
    app/BuildingWindows.cpp
    app/LabInteriorWalls.cpp
    app/LabInteriorRooms.cpp
    app/LabInteriorShops.cpp
    app/LabInteriorCivicRooms.cpp
    app/LabInteriorOfficeRooms.cpp
    app/LabInteriorWorkRooms.cpp
    app/CartonRooms.cpp
    app/CartonShelves.cpp
    app/ShelfGoods.cpp
    app/StoredBoxes.cpp
    app/OrganizationLists.cpp
    app/ProjectLists.cpp
    app/Props.cpp
    app/ObjectList.cpp
    app/ObjectDraws.cpp
    app/MetroDraws.cpp
    app/Underground.cpp
    app/PlaceholderItems.cpp
    app/ViewerOptions.cpp
    app/TrainLook.cpp
    app/JoinedCopies.cpp
    app/ShadowReach.cpp
    app/InfraLook.cpp
    app/CentreLook.cpp
    app/SquareSpots.cpp
    app/SquareCrowd.cpp
    app/RoomSpots.cpp
    app/IntercityTrain.cpp
    app/IntercityWay.cpp
    app/StationHall.cpp)
target_include_directories(mechapunk_layout PUBLIC app)
target_link_libraries(mechapunk_layout PUBLIC nee::nee mechapunk::sim)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

add_executable(mechapunk
    app/CityView.cpp
    app/CityDrivers.cpp
    app/CityCartons.cpp
    app/CityInteriors.cpp
    app/CityLifts.cpp
    app/CityLiftQueue.cpp
    app/CityInteriorsLights.cpp
    app/CityLights.cpp
    app/CitySky.cpp
    app/CityMassing.cpp
    app/KitPlans.cpp
    app/CityMetro.cpp
    app/CityTrains.cpp
    app/TrainModels.cpp
    app/CityRoutes.cpp
    app/CityTracks.cpp
    app/CityUnderground.cpp
    app/CityDepots.cpp
    app/CityRobots.cpp
    app/CityStatic.cpp
    app/CityStationRoofs.cpp
    app/CityIntercity.cpp
    app/CitySquare.cpp
    app/CityNavigation.cpp
    app/CityPicking.cpp
    app/LabLines.cpp
    app/BootAssets.cpp
    app/RobotAssets.cpp
    app/RobotCast.cpp
    app/RobotCrowds.cpp
    app/RobotMotion.cpp
    app/RobotWork.cpp
    app/RobotTalks.cpp
    app/RobotLook.cpp
    app/RobotPictures.cpp
    app/RobotHand.cpp
    app/RobotStore.cpp
    app/GameRenderer.cpp
    app/SelectionOutline.cpp
    app/GraphicsSettings.cpp
    app/MaterialPalette.cpp
    app/InteriorWindowLook.cpp
    app/Inspector.cpp
    app/InspectorGang.cpp
    app/InspectorLine.cpp
    app/InspectorTrain.cpp
    app/InspectorSquare.cpp
    app/InspectorGoods.cpp
    app/InspectorHistory.cpp
    app/InspectorChronicle.cpp
    app/InspectorOrganization.cpp
    app/InspectorProject.cpp
    app/InspectorRobot.cpp
    app/Links.cpp
    app/LoadingScreen.cpp
    app/MainMenu.cpp
    app/PauseMenu.cpp
    app/StatisticsChronicle.cpp
    app/StatisticsConstruction.cpp
    app/StatisticsTransport.cpp
    app/StatisticsGoods.cpp
    app/Statistics.cpp
    app/Updater.cpp
    app/Rain.cpp
    app/SimulationHost.cpp
    app/GameWindow.cpp
    app/GameSelection.cpp
    app/GamePanels.cpp
    app/GamePause.cpp
    app/GameLookAt.cpp
    app/main.cpp
    app/Startup.cpp
    app/UiPanels.cpp
    app/UiTheme.cpp
)
# miniz: the update's zip extraction (decision 14); libcurl: the update's
# download (decision 15), in-process - Schannel on Windows, openssl else.
target_link_libraries(mechapunk PRIVATE mechapunk_layout nee::nee mechapunk::sim miniz::miniz CURL::libcurl)
# The version the game shows (task AJ2), read of MECHAPUNK_VERSION above.
target_compile_definitions(mechapunk PRIVATE MECHAPUNK_RELEASE_VERSION="${MECHAPUNK_VERSION}")

# The game's start in a hidden window (tests/BootTests.cpp): the game's own
# sources without main. It needs a graphics card, hence the label.
if(BUILD_TESTING)
    find_package(GTest REQUIRED)
    get_target_property(GAME_SOURCES mechapunk SOURCES)
    list(REMOVE_ITEM GAME_SOURCES app/main.cpp)
    add_executable(gl_tests tests/BootTests.cpp ${GAME_SOURCES})
    target_link_libraries(gl_tests PRIVATE mechapunk_layout nee::nee mechapunk::sim miniz::miniz CURL::libcurl
                          GTest::gtest GTest::gtest_main)
    target_compile_definitions(gl_tests PRIVATE MECHAPUNK_RELEASE_VERSION="${MECHAPUNK_VERSION}")
    add_test(NAME GameStart COMMAND gl_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    set_tests_properties(GameStart PROPERTIES LABELS gl TIMEOUT 300)
endif()

# The tiny updater exe (decision 14): the update's last step. The game
# spawns it detached at clean exit when the marker stands; it waits for the
# game's process to exit, mirrors the staging payload over its own folder
# and clears the marker. Plain std::filesystem plus Platform.hpp's process
# line - no engine, no simulation, nothing to load. The kit is self-contained
# beside its exe (tools/updater/, README.md): UpdateApply.hpp's plain
# std::filesystem and Process.hpp's wait and own-exe path - liftable into
# another game as it stands, so nothing of the game reaches into it.
add_executable(mechapunk-update tools/updater/main.cpp)
# The updater links statically (decision 19): the mirror overwrites the
# install folder - the folder the updater exe runs from - and a dynamically
# linked exe holds libc++.dll and libunwind.dll, loaded from its own folder,
# as mapped images the mirror cannot overwrite: every apply failed with the
# real install. Static leaves no mapped image but its own exe, which the
# mirror skips by name and the replacement renames.
if(WIN32 AND NOT MSVC)
    target_link_options(mechapunk-update PRIVATE -static)
endif()

# The exes' icons: the resource compiler folds resources/<name>.ico into the
# exe, so the bundle's game and updater carry their mark in Explorer and on
# the taskbar. Windows only - ubuntu's CI never sees the resource - and the
# .rc names the .ico relative to itself, which windres resolves against the
# script's own folder.
if(WIN32)
    target_sources(mechapunk PRIVATE resources/game_icon.rc)
    target_sources(mechapunk-update PRIVATE resources/updater_icon.rc)
endif()

# The building lab: one building of the building kit, every parameter of its
# generation in the UI.
add_executable(mechapunk-buildings
    app/BuildingLab.cpp
    app/ViewerMain.cpp
    app/ModelCache.cpp
    app/LabBuilding.cpp
    app/LabLevels.cpp
    app/ObjectView.cpp
    app/ObjectPanels.cpp
    app/RobotEditor.cpp
    app/LooseParts.cpp
    app/ObjectLevels.cpp
    app/RobotAssets.cpp
    app/RobotCrowds.cpp
    app/RobotLook.cpp
    app/RobotMotion.cpp
    app/RobotWork.cpp
    app/RobotTalks.cpp
    app/RobotPictures.cpp
    app/RobotHand.cpp
    app/RobotStore.cpp
    app/CitySky.cpp
    app/LabLines.cpp
    app/LabPanels.cpp
    app/GameRenderer.cpp
    app/SelectionOutline.cpp
    app/MaterialPalette.cpp
    app/InteriorWindowLook.cpp
    app/Rain.cpp
    app/UiTheme.cpp)
target_link_libraries(mechapunk-buildings PRIVATE mechapunk_layout nee::nee mechapunk::sim)
if(WIN32)
    target_sources(mechapunk-buildings PRIVATE resources/game_icon.rc)
endif()

# The robot trial: times a city of robots in a hidden window.
add_executable(mechapunk-robot-trial
    tools/robot_trial/main.cpp
    tools/robot_trial/Figures.cpp
    app/RobotAssets.cpp
    app/RobotCrowds.cpp
    app/RobotLook.cpp
    app/RobotMotion.cpp
    app/RobotWork.cpp
    app/RobotTalks.cpp
    app/RobotPictures.cpp
    app/RobotHand.cpp
    app/RobotStore.cpp
    app/GameRenderer.cpp
    app/SelectionOutline.cpp
    app/MaterialPalette.cpp
    app/InteriorWindowLook.cpp
    app/Rain.cpp)
target_link_libraries(mechapunk-robot-trial PRIVATE mechapunk_layout nee::nee mechapunk::sim)

# The building trial: times a saved city with levels of detail in a hidden
# window and compares its pictures.
add_executable(mechapunk-building-trial
    tools/building_trial/main.cpp
    tools/building_trial/Boxes.cpp
    tools/building_trial/Buildings.cpp
    tools/building_trial/Changes.cpp
    tools/building_trial/Costs.cpp
    tools/building_trial/Centre.cpp
    tools/building_trial/Draws.cpp
    tools/building_trial/Pictures.cpp
    tools/building_trial/Stage.cpp
    tools/building_trial/Tiles.cpp
    tools/building_trial/Trains.cpp
    tools/building_trial/Rush.cpp
    tools/building_trial/Talks.cpp
    tools/building_trial/Work.cpp
    app/CityView.cpp
    app/CityDrivers.cpp
    app/CityCartons.cpp
    app/CityInteriors.cpp
    app/CityLifts.cpp
    app/CityLiftQueue.cpp
    app/CityInteriorsLights.cpp
    app/CityLights.cpp
    app/CitySky.cpp
    app/CityMassing.cpp
    app/KitPlans.cpp
    app/CityMetro.cpp
    app/CityTrains.cpp
    app/TrainModels.cpp
    app/CityRoutes.cpp
    app/CityTracks.cpp
    app/CityUnderground.cpp
    app/CityDepots.cpp
    app/CityRobots.cpp
    app/CityStatic.cpp
    app/CityStationRoofs.cpp
    app/CityIntercity.cpp
    app/CitySquare.cpp
    app/CityNavigation.cpp
    app/CityPicking.cpp
    app/LabLines.cpp
    app/BootAssets.cpp
    app/RobotAssets.cpp
    app/RobotCast.cpp
    app/RobotCrowds.cpp
    app/RobotMotion.cpp
    app/RobotWork.cpp
    app/RobotTalks.cpp
    app/RobotLook.cpp
    app/RobotPictures.cpp
    app/RobotHand.cpp
    app/RobotStore.cpp
    app/GameRenderer.cpp
    app/SelectionOutline.cpp
    app/MaterialPalette.cpp
    app/InteriorWindowLook.cpp
    app/Rain.cpp
    app/SimulationHost.cpp)
target_link_libraries(mechapunk-building-trial PRIVATE mechapunk_layout nee::nee mechapunk::sim)

# Makes the facade tiles of far buildings (REQ-287); run by hand when a test
# says they are outdated.
add_executable(mechapunk-facade-bake
    tools/facade_bake/main.cpp
    tools/facade_bake/Photograph.cpp
    tools/building_trial/Buildings.cpp
    app/CityView.cpp
    app/CityDrivers.cpp
    app/CityCartons.cpp
    app/CityInteriors.cpp
    app/CityLifts.cpp
    app/CityLiftQueue.cpp
    app/CityInteriorsLights.cpp
    app/CityLights.cpp
    app/CitySky.cpp
    app/CityMassing.cpp
    app/KitPlans.cpp
    app/CityMetro.cpp
    app/CityTrains.cpp
    app/TrainModels.cpp
    app/CityRoutes.cpp
    app/CityTracks.cpp
    app/CityUnderground.cpp
    app/CityDepots.cpp
    app/CityRobots.cpp
    app/CityStatic.cpp
    app/CityStationRoofs.cpp
    app/CityIntercity.cpp
    app/CitySquare.cpp
    app/CityNavigation.cpp
    app/CityPicking.cpp
    app/LabLines.cpp
    app/BootAssets.cpp
    app/RobotAssets.cpp
    app/RobotCast.cpp
    app/RobotCrowds.cpp
    app/RobotMotion.cpp
    app/RobotWork.cpp
    app/RobotTalks.cpp
    app/RobotLook.cpp
    app/RobotPictures.cpp
    app/RobotHand.cpp
    app/RobotStore.cpp
    app/GameRenderer.cpp
    app/SelectionOutline.cpp
    app/MaterialPalette.cpp
    app/InteriorWindowLook.cpp
    app/Rain.cpp
    app/SimulationHost.cpp)
target_link_libraries(mechapunk-facade-bake PRIVATE mechapunk_layout nee::nee mechapunk::sim miniz::miniz)

# While the engine is the editable checkout in external/NEE, rebuild it
# before the game, so engine edits reach the game in one build.
set(NEE_EDITABLE_BUILD "${CMAKE_CURRENT_SOURCE_DIR}/external/NEE/build/Release")
if(EXISTS "${NEE_EDITABLE_BUILD}/CMakeCache.txt")
    # Listing the libraries as byproducts makes the game relink when they
    # change.
    set(NEE_LIBRARIES)
    foreach(library nee nee_imgui_backends)
        list(APPEND NEE_LIBRARIES
            "${NEE_EDITABLE_BUILD}/${CMAKE_STATIC_LIBRARY_PREFIX}${library}${CMAKE_STATIC_LIBRARY_SUFFIX}")
    endforeach()
    add_custom_target(nee_engine
        COMMAND ${CMAKE_COMMAND} --build "${NEE_EDITABLE_BUILD}" --target nee
        BYPRODUCTS ${NEE_LIBRARIES}
        COMMENT "Building the NEE engine checkout"
        USES_TERMINAL)
    add_dependencies(mechapunk nee_engine)
    add_dependencies(mechapunk-buildings nee_engine)
    add_dependencies(mechapunk-robot-trial nee_engine)
    add_dependencies(mechapunk-building-trial nee_engine)
    add_dependencies(mechapunk-facade-bake nee_engine)
endif()

# Engine assets come from the package's resource directory: the checkout's
# root when editable, `res` in an installed package.
set(NEE_ASSET_CANDIDATES)
foreach(config RELEASE RELWITHDEBINFO MINSIZEREL DEBUG)
    list(APPEND NEE_ASSET_CANDIDATES ${nee_RES_DIRS_${config}})
endforeach()
find_path(NEE_ASSET_DIR shaders/DSPointLight.fsh
    PATHS ${NEE_ASSET_CANDIDATES} NO_DEFAULT_PATH NO_CACHE)
if(NOT NEE_ASSET_DIR)
    message(FATAL_ERROR "NEE assets not found in the nee package")
endif()

# Runtime assets: engine assets first, then game assets (when present) so the
# game can override engine files with the same name.
# Editing an asset, such as an engine shader, re-runs CMake to copy it again.
foreach(dir shaders fonts models textures)
    file(GLOB_RECURSE asset_files CONFIGURE_DEPENDS
        ${NEE_ASSET_DIR}/${dir}/* ${CMAKE_CURRENT_SOURCE_DIR}/assets/${dir}/*)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${asset_files})
    file(COPY ${NEE_ASSET_DIR}/${dir} DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/assets/${dir})
        file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/assets/${dir}
             DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
    endif()
endforeach()
# The robot parts, clips and pictures are the game's alone (REQ-280).
file(GLOB_RECURSE robot_files CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/robots/*)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${robot_files})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/assets/robots
     DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# UI font from the imgui package (Roboto, Apache License 2.0).
find_file(MECHAPUNK_UI_FONT Roboto-Medium.ttf
    PATHS
        "${imgui_PACKAGE_FOLDER_RELEASE}/res/fonts"
        "${imgui_PACKAGE_FOLDER_RELWITHDEBINFO}/res/fonts"
        "${imgui_PACKAGE_FOLDER_DEBUG}/res/fonts"
    NO_DEFAULT_PATH NO_CACHE)
if(NOT MECHAPUNK_UI_FONT)
    message(FATAL_ERROR "Roboto-Medium.ttf not found in the imgui package")
endif()
file(COPY "${MECHAPUNK_UI_FONT}" DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/fonts)

# ---- Release bundle -------------------------------------------------------
# `cmake --build <dir> --target bundle` makes <dir>/dist/Mechapunk-<version>/
# (game, updater, assets, compiler runtime DLLs) and a .zip beside it. The
# game loads assets relative to its working directory, and the double-click
# path is covered inside: when the working directory holds none, startup
# runs the game from its own exe's folder (decision 14).
set(MECHAPUNK_BUNDLE_NAME "Mechapunk-${MECHAPUNK_VERSION}")
set(MECHAPUNK_BUNDLE_DIR "${CMAKE_BINARY_DIR}/dist/${MECHAPUNK_BUNDLE_NAME}")

# REQ-296: the object viewer ships beside the game, without a menu entry.
install(TARGETS mechapunk mechapunk-update mechapunk-sim mechapunk-buildings RUNTIME DESTINATION .)
foreach(dir shaders fonts models textures robots)
    install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${dir}" DESTINATION .)
endforeach()

# Compiler runtime DLLs (LLVM-MinGW: libc++, libunwind; GCC: libstdc++ ...)
# live next to the compiler. Ship the ones that exist.
get_filename_component(MECHAPUNK_COMPILER_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
set(MECHAPUNK_RUNTIME_DLLS)
foreach(dll libc++.dll libunwind.dll libwinpthread-1.dll libstdc++-6.dll
            libgcc_s_seh-1.dll)
    if(EXISTS "${MECHAPUNK_COMPILER_DIR}/${dll}")
        list(APPEND MECHAPUNK_RUNTIME_DLLS "${MECHAPUNK_COMPILER_DIR}/${dll}")
    endif()
endforeach()
if(MECHAPUNK_RUNTIME_DLLS)
    install(FILES ${MECHAPUNK_RUNTIME_DLLS} DESTINATION .)
endif()

# The updater exe (decision 14) rides along: the game spawns it at clean
# exit when a staged update stands, and it mirrors the staging payload over
# this folder while skipping its own running exe. The bundle ships no
# launcher and no scripts - a double-click starts mechapunk.exe and the
# working-directory guard inside reads the game's assets from its folder.
install(FILES docs/PLAYER_README.md DESTINATION . RENAME README.md)
install(FILES "${NEE_ASSET_DIR}/LICENSE" DESTINATION . OPTIONAL)

# The bundle target's working directory must exist before its shell enters
# it, so configure creates it rather than the target.
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/dist")

add_custom_target(bundle
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${MECHAPUNK_BUNDLE_DIR}"
    COMMAND ${CMAKE_COMMAND} --install "${CMAKE_BINARY_DIR}"
            --prefix "${MECHAPUNK_BUNDLE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E tar cf
            "${CMAKE_BINARY_DIR}/dist/${MECHAPUNK_BUNDLE_NAME}.zip"
            --format=zip "${MECHAPUNK_BUNDLE_NAME}"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/dist"
    DEPENDS mechapunk mechapunk-update mechapunk-sim mechapunk-buildings
    COMMENT "Packing ${MECHAPUNK_BUNDLE_NAME}"
    VERBATIM)
