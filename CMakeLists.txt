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

include(CTest)

# Headless simulation library and its command-line runner.
add_subdirectory(sim)
add_executable(mechapunk-sim tools/sim_runner/main.cpp)
target_link_libraries(mechapunk-sim PRIVATE mechapunk::sim)

# Floor plans and prop models: geometry only, shared by the game and tests.
add_library(mechapunk_layout STATIC
    app/BodyLists.cpp
    app/RouteLists.cpp
    app/ChronicleLists.cpp
    app/GangLists.cpp
    app/LineLists.cpp
    app/BuildingKit.cpp
    app/SignAds.cpp
    app/KitCorners.cpp
    app/InteriorCut.cpp
    app/FloorRooms.cpp
    app/PlanWays.cpp
    app/PlanDetours.cpp
    app/KitLook.cpp
    app/InteriorWindows.cpp
    app/BuildingFeatures.cpp
    app/BuildingOrnaments.cpp
    app/BuildingWindows.cpp
    app/LabInteriorWalls.cpp
    app/LabInteriorRooms.cpp
    app/LabInteriorShops.cpp
    app/LabInteriorWorkRooms.cpp
    app/OrganizationLists.cpp
    app/ProjectLists.cpp
    app/Props.cpp
    app/TrainLook.cpp
    app/InfraLook.cpp)
target_include_directories(mechapunk_layout PUBLIC app)
target_link_libraries(mechapunk_layout PUBLIC nee::nee mechapunk::sim)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

add_executable(mechapunk
    app/CityView.cpp
    app/CityDrivers.cpp
    app/CityInteriors.cpp
    app/CityInteriorsLights.cpp
    app/CityLights.cpp
    app/CitySky.cpp
    app/CityMassing.cpp
    app/CityMetro.cpp
    app/CityTrains.cpp
    app/CityRoutes.cpp
    app/CityTracks.cpp
    app/CityDepots.cpp
    app/CityRobots.cpp
    app/CityStatic.cpp
    app/CityStationRoofs.cpp
    app/CityNavigation.cpp
    app/CityPicking.cpp
    app/LabLines.cpp
    app/BootAssets.cpp
    app/GameRenderer.cpp
    app/MaterialPalette.cpp
    app/InteriorWindowLook.cpp
    app/Inspector.cpp
    app/InspectorGang.cpp
    app/InspectorLine.cpp
    app/InspectorHistory.cpp
    app/InspectorChronicle.cpp
    app/InspectorOrganization.cpp
    app/InspectorProject.cpp
    app/InspectorRobot.cpp
    app/Links.cpp
    app/LoadingScreen.cpp
    app/MainMenu.cpp
    app/StatisticsChronicle.cpp
    app/StatisticsConstruction.cpp
    app/StatisticsTransport.cpp
    app/Statistics.cpp
    app/Updater.cpp
    app/Rain.cpp
    app/SimulationHost.cpp
    app/GameWindow.cpp
    app/GameSelection.cpp
    app/GamePanels.cpp
    app/GameLookAt.cpp
    app/main.cpp
    app/Startup.cpp
    app/UiPanels.cpp
    app/UiTheme.cpp
)
# urlmon: the update check's URLDownloadToFile; bcrypt: the update's
# SHA256 hash (task AJ4/AJ5, decision 11).
target_link_libraries(mechapunk PRIVATE mechapunk_layout nee::nee mechapunk::sim urlmon bcrypt)
# The version the game shows (task AJ2), read of MECHAPUNK_VERSION above.
target_compile_definitions(mechapunk PRIVATE MECHAPUNK_RELEASE_VERSION="${MECHAPUNK_VERSION}")

# The building lab: one building of the building kit, every parameter of its
# generation in the UI.
add_executable(mechapunk-buildings
    app/BuildingLab.cpp
    app/LabLines.cpp
    app/LabPanels.cpp
    app/GameRenderer.cpp
    app/MaterialPalette.cpp
    app/InteriorWindowLook.cpp
    app/Rain.cpp
    app/UiTheme.cpp)
target_link_libraries(mechapunk-buildings PRIVATE mechapunk_layout nee::nee mechapunk::sim)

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
# (game, assets, compiler runtime DLLs, launcher) and a .zip beside it.
# The game loads assets relative to the working directory, so players start
# it through Mechapunk.bat, which changes to its own folder first.
set(MECHAPUNK_BUNDLE_NAME "Mechapunk-${MECHAPUNK_VERSION}")
set(MECHAPUNK_BUNDLE_DIR "${CMAKE_BINARY_DIR}/dist/${MECHAPUNK_BUNDLE_NAME}")

install(TARGETS mechapunk mechapunk-sim RUNTIME DESTINATION .)
foreach(dir shaders fonts models textures)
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

# The launcher (task AJ6, decision 10): start through it and a staged
# update applies first - the marker stands when the menu's Update button
# staged one (AJ5), and the apply script it wrote mirrors the staging
# payload over this folder and clears the marker. The game starts either
# way: an update is never forced (decision 9). Starting mechapunk.exe
# directly skips the apply.
file(WRITE "${CMAKE_BINARY_DIR}/bundle/Mechapunk.bat"
    "@echo off\r\n"
    "cd /d \"%~dp0\"\r\n"
    "if exist \"%LOCALAPPDATA%\\Mechapunk\\update\\pending\" call \"%LOCALAPPDATA%\\Mechapunk\\update\\apply-update.cmd\"\r\n"
    "start \"\" \"%~dp0mechapunk.exe\" %*\r\n")
install(FILES "${CMAKE_BINARY_DIR}/bundle/Mechapunk.bat" DESTINATION .)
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
    DEPENDS mechapunk mechapunk-sim
    COMMENT "Packing ${MECHAPUNK_BUNDLE_NAME}"
    VERBATIM)
