find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(sim_tests
    BodyTests.cpp
    GuidewayTests.cpp
    ItemTests.cpp
    TrackLayingTests.cpp
    TrackPathsTests.cpp
    DepotTrackTests.cpp
    TrackExtensionTests.cpp
    TimetableTests.cpp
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
    ConstructionHomesTests.cpp
    ConstructionMoveOutTests.cpp
    ConstructionRedevelopmentTests.cpp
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
    LandTests.cpp
    SeedTownTests.cpp
    StreetsTests.cpp
    TransitGrowthTests.cpp
    MetroAuthorityTests.cpp
    BanksTests.cpp
    GangGrowthTests.cpp
    GrowthChronicleTests.cpp
    EconomyTests.cpp
    HousingTests.cpp
    VenueTests.cpp
    LifeCycleTests.cpp
    MetroTests.cpp
    RandomTests.cpp
    SaveTests.cpp
    SaveFixtureTests.cpp
    SettingsTests.cpp
    SocialTests.cpp
    TransitTests.cpp
    WeatherTests.cpp
    WorldTests.cpp
    ZoningTests.cpp
)
target_link_libraries(sim_tests PRIVATE mechapunk::sim GTest::gtest_main)
target_compile_definitions(sim_tests PRIVATE
    MECHAPUNK_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
)
gtest_discover_tests(sim_tests)

# The game's floor plans, without a window or renderer.
add_executable(
    layout_tests
    BodyListsTests.cpp
    RouteListsTests.cpp
    ChronicleListsTests.cpp
    FigureTests.cpp
    GangListsTests.cpp
    LineListsTests.cpp
    LayoutTests.cpp
    BuildingKitTests.cpp
    BuildingPlanTests.cpp
    InteriorCutTests.cpp
    FloorRoomsTests.cpp
    PlanWaysTests.cpp
    LabInteriorTests.cpp
    LabWorkInteriorTests.cpp
    OrganizationListsTests.cpp
    ProjectListsTests.cpp
    RouteWalksTests.cpp
    SocketsTests.cpp
    MetroModelTests.cpp
    InfraLookTests.cpp
    InteriorWindowTests.cpp
)
target_link_libraries(layout_tests PRIVATE mechapunk_layout GTest::gtest_main)
target_compile_definitions(layout_tests PRIVATE
    MECHAPUNK_MODEL_DIR="${CMAKE_SOURCE_DIR}/assets/models"
)
gtest_discover_tests(layout_tests)

# Every module must fit a small model's context: see docs/MODULES.md.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME ContextBudget
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/context_budget.py)
endif()
