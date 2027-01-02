find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(sim_tests
    BodyTests.cpp
    GuidewayTests.cpp
    ItemTests.cpp
    TradeStockTests.cpp
    OfficeSuppliesTests.cpp
    ShopStockTests.cpp
    TradeUseTests.cpp
    TradeCustomsTests.cpp
    TradeMakingTests.cpp
    TradeOrdersTests.cpp
    WarehousesTests.cpp
    TradeExportsTests.cpp
    StatisticsGoodsTests.cpp
    TradeCouriersTests.cpp
    CourierFirmsTests.cpp
    WardrobeTests.cpp
    DressingTests.cpp
    TrackLayingTests.cpp
    TrackPathsTests.cpp
    DepotTrackTests.cpp
    TrackExtensionTests.cpp
    TimetableTests.cpp
    TimetableRideTests.cpp
    RideMemoryTests.cpp
    TrackMarksTests.cpp
    OpeningsTests.cpp
    CivicOfficesTests.cpp
    FreeHomesTests.cpp
    CareersHomesTests.cpp
    RouteTests.cpp
    ElevatorTests.cpp
    BoardingTests.cpp
    NavigationTests.cpp
    ValidationTests.cpp
    ValidationRouteTests.cpp
    GangRosterTests.cpp
    GangCrimeTests.cpp
    GangOfficerTests.cpp
    CareersTests.cpp
    CareersWagesTests.cpp
    CareersSitesTests.cpp
    ChronicleTests.cpp
    ConstructionTests.cpp
    ConstructionPlotsTests.cpp
    ConstructionDemandTests.cpp
    SiteOfficeTests.cpp
    SiteStyleTests.cpp
    SiteSuppliesTests.cpp
    ConstructionCountersTests.cpp
    ConstructionWorkplacesTests.cpp
    ConstructionVenuesTests.cpp
    ConstructionHomesTests.cpp
    ConstructionRedevelopmentTests.cpp
    ConstructionWorkplaceRedevelopmentTests.cpp
    CityTests.cpp
    CityHomesTests.cpp
    CityRoomsTests.cpp
    Staged.cpp
    StagedTests.cpp
    StagedCrimeTests.cpp
    StagedLifeTests.cpp
    StagedCityTests.cpp
    PlanFitsShellTests.cpp
    CityStreetTests.cpp
    CityStyleTests.cpp
    CityVenueStyleTests.cpp    CityWorkplacesTests.cpp
    CentreTests.cpp
    DeckHeightTests.cpp
    SquareLifeTests.cpp
    SquareMusicTests.cpp
    IntercityTests.cpp
    LandTests.cpp
    SeedTownTests.cpp
    StreetsTests.cpp
    TransitGrowthTests.cpp
    MetroAuthorityTests.cpp
    BanksTests.cpp
    GangGrowthTests.cpp
    EconomyTests.cpp
    CentralBankTests.cpp
    HousingTests.cpp
    OutingTests.cpp
    VenueTests.cpp
    HospitalTests.cpp
    VenueFirmsTests.cpp
    LifeCycleTests.cpp
    ArrivalLimitsTests.cpp
    NewcomersTests.cpp
    LifeRulesTests.cpp
    CityRulesTests.cpp
    MetroTests.cpp
    RandomTests.cpp
    SaveTests.cpp
    SaveFixtureTests.cpp
    SettingsTests.cpp
    SocialTests.cpp
    TransitTests.cpp
    WeatherTests.cpp
    WorldTests.cpp
    SpeedReportTests.cpp
    ${CMAKE_SOURCE_DIR}/tools/sim_runner/SpeedReport.cpp
)
target_link_libraries(sim_tests PRIVATE mechapunk::sim GTest::gtest_main)
# The runner's speed report is tested without the runner.
target_include_directories(sim_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/sim_runner
    ${CMAKE_SOURCE_DIR}/sim/src)
target_compile_definitions(sim_tests PRIVATE
    MECHAPUNK_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    MECHAPUNK_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
gtest_discover_tests(sim_tests)

# The game's floor plans, without a window or renderer.
add_executable(
    layout_tests
    BodyListsTests.cpp
    GoodsListsTests.cpp
    RouteListsTests.cpp
    ChronicleListsTests.cpp
    ModelStoreTests.cpp
    GangListsTests.cpp
    LineListsTests.cpp
    TrainListsTests.cpp
    TrainPickTests.cpp
    LayoutTests.cpp
    BuildingKitTests.cpp
    BuildingBatchesTests.cpp
    BuildingLevelTests.cpp
    FacadeKindsTests.cpp
    FacadeTilesTests.cpp
    SimpleBuildingTests.cpp
    WindowMapTests.cpp
    BuildingDistrictsTests.cpp
    ParkPlanTests.cpp
    CentreLookTests.cpp
    SquareSpotsTests.cpp
    SquareCrowdTests.cpp
    RoomSpotsTests.cpp
    IntercityTrainTests.cpp
    IntercityWayTests.cpp
    StationHallTests.cpp
    CityHallInteriorTests.cpp
    OfficeFloorsTests.cpp
    CityHallKitTests.cpp
    ObjectListTests.cpp
    ObjectDrawsTests.cpp
    MetroDrawsTests.cpp
    ObjectViewTests.cpp
    PickChoiceTests.cpp
    SelectionTests.cpp
    StepSpanTests.cpp
    WorkerLoadTests.cpp
    LotBoxTests.cpp
    NeonLightsTests.cpp
    MassingTests.cpp
    FacadeRulesTests.cpp
    PlaceRulesTests.cpp
    ShopSignsTests.cpp
    KitCornerTests.cpp
    BuildingPlanTests.cpp
    InteriorCutTests.cpp
    FloorRoomsTests.cpp
    PlanWaysTests.cpp
    LiftTests.cpp
    LiftQueueTests.cpp
    RobotPaceTests.cpp
    StepWaysTests.cpp
    LabInteriorTests.cpp
    LabWorkInteriorTests.cpp
    CartonRoomsTests.cpp
    RoomBoxTests.cpp
    BusinessRoomsTests.cpp
    CartonShelvesTests.cpp
    ShelfGoodsTests.cpp
    StoredBoxesTests.cpp
    OrganizationListsTests.cpp
    ProjectListsTests.cpp
    RouteWalksTests.cpp
    RouteRidesTests.cpp
    UndergroundTests.cpp
    SocketsTests.cpp
    MetroModelTests.cpp
    JoinedCopiesTests.cpp
    ShadowReachTests.cpp
    InfraLookTests.cpp
    InteriorWindowTests.cpp
    HallGlassTests.cpp
    MenuTests.cpp
    PauseMenuTests.cpp
    FurnitureLookTests.cpp
    GraphicsSettingsTests.cpp
    UserDataTests.cpp
    SavePickupTests.cpp
    UpdateVersionTests.cpp
    UpdateFilesTests.cpp
    UpdateApplyTests.cpp
    PublishPolicyTests.cpp
    # The host stands apart from the window, so it is tested without one.
    SimulationHostTests.cpp
    SkipTests.cpp
    ../app/SimulationHost.cpp
    # The robot assets are read without a graphics card.
    RobotAssetsTests.cpp
    ../app/RobotAssets.cpp
    RobotCrowdsTests.cpp
    ../app/RobotCrowds.cpp
    RobotLookTests.cpp
    ../app/RobotLook.cpp
    ObjectLevelsTests.cpp
    ../app/ObjectLevels.cpp
    LoosePartsTests.cpp
    ../app/LooseParts.cpp
    RobotMotionTests.cpp
    RobotTalksTests.cpp
    RobotWorkTests.cpp
    ../app/RobotMotion.cpp
    ../app/RobotWork.cpp
    ../app/RobotTalks.cpp
    RobotPicturesTests.cpp
    ../app/RobotPictures.cpp
    # The boot's files are read without a graphics card too.
    BootAssetsTests.cpp
    ../app/BootAssets.cpp
    ../app/KitPlans.cpp
    RobotHandTests.cpp
    StairStepsTests.cpp
    ../app/RobotHand.cpp
    ../app/RobotStore.cpp
    ../app/MaterialPalette.cpp
)
# miniz: UpdateFiles.hpp extracts with it header-only (task AJ5, decision
# 14); the mirror tests read UpdateApply.hpp, which is plain std::filesystem.
target_link_libraries(layout_tests PRIVATE mechapunk_layout GTest::gtest_main miniz::miniz)
# The updater kit sits beside its exe: UpdateApplyTests.cpp reads its
# UpdateApply.hpp from tools/updater.
target_include_directories(layout_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/updater)
target_compile_definitions(layout_tests PRIVATE
    MECHAPUNK_MODEL_DIR="${CMAKE_SOURCE_DIR}/assets/models"
    MECHAPUNK_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"
    # The engine's assets and the game's, put together by the root CMakeLists.
    MECHAPUNK_RUNTIME_DIR="${CMAKE_BINARY_DIR}"
    # As the game gets it.
    MECHAPUNK_RELEASE_VERSION="${MECHAPUNK_VERSION}"
    MECHAPUNK_ROBOT_DIR="${CMAKE_SOURCE_DIR}/assets/robots"
    MECHAPUNK_APP_DIR="${CMAKE_SOURCE_DIR}/app"
)
gtest_discover_tests(layout_tests)

# Functional tests: claims about whole generated cities, held on a share of a
# seed sweep (tests/functional/Functional.hpp). Labelled, so the quick check
# skips them: ctest -LE functional; run them with ctest -L functional.
add_executable(functional_tests
    functional/Functional.cpp
    functional/CentreClaims.cpp
    functional/CityHousingClaims.cpp
    functional/MetroGrowthClaims.cpp
    functional/GoodsClaims.cpp
)
target_link_libraries(functional_tests PRIVATE mechapunk::sim GTest::gtest_main)
gtest_discover_tests(functional_tests PROPERTIES LABELS functional DISCOVERY_TIMEOUT 60)

# Every module must fit a small model's context: see docs/MODULES.md.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME ContextBudget
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/context_budget.py)
    # The trace report must match the registry and the code: regenerate with
    # python scripts/trace_report.py (docs/TRACE_REPORT.md). --max-gaps is the
    # number of rules still without a test (specs/007-test-coverage/plan.md):
    # lower it with every gap closed, never raise it.
    add_test(NAME TraceReport
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/trace_report.py --check --max-gaps 0)
    # What the quality checks make of a report; the checks themselves measure
    # and are run by hand (docs/requirements/quality.md).
    add_test(NAME QualityScripts
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/quality_scripts_test.py)
    # Publishing, with stand-ins for GitHub and the build; skipped without
    # Windows PowerShell.
    add_test(NAME ReleaseScript
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/release_script_test.py)
    set_tests_properties(ReleaseScript PROPERTIES SKIP_RETURN_CODE 77)
endif()
