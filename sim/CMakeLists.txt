# Headless city simulation. Pure C++ with no engine or OpenGL dependency, so
# it runs in tools and tests without a window.
add_library(mechapunk_sim STATIC
    src/Careers.cpp
    src/CareersHomes.cpp
    src/Body.cpp
    src/BodyRepairs.cpp
    src/Chronicle.cpp
    src/Construction.cpp
    src/ConstructionDemolition.cpp
    src/ConstructionFloors.cpp
    src/ConstructionRedevelopment.cpp
    src/ConstructionWorkplaceRedevelopment.cpp
    src/ConstructionSites.cpp
    src/Corporations.cpp
    src/ConstructionRules.cpp
    src/Economy.cpp
    src/EconomyStatistics.cpp
    src/Founding.cpp
    src/Gangs.cpp
    src/GangFounding.cpp
    src/HousingDemand.cpp
    src/Banks.cpp
    src/Money.cpp
    src/Property.cpp
    src/Settlement.cpp
    src/Units.cpp
    src/VenueFirms.cpp
    src/City.cpp
    src/CityCentre.cpp
    src/Intercity.cpp
    src/CityGrid.cpp
    src/CityApartments.cpp
    src/CityBuildings.cpp
    src/CityLookups.cpp
    src/CityPlacement.cpp
    src/CityRouting.cpp
    src/CityStocking.cpp
    src/CityStyle.cpp
    src/GameTime.cpp
    src/Guideway.cpp
    src/Items.cpp
    src/Land.cpp
    src/TrackLaying.cpp
    src/TrackPaths.cpp
    src/TrackExtension.cpp
    src/TrackEdits.cpp
    src/DepotTrack.cpp
    src/LifeCycle.cpp
    src/Metro.cpp
    src/Timetable.cpp
    src/TimetableQueries.cpp
    src/RideMemory.cpp
    src/Openings.cpp
    src/CivicOffices.cpp
    src/FreeHomes.cpp
    src/Route.cpp
    src/Elevators.cpp
    src/Boarding.cpp
    src/Random.cpp
    src/Migrations.cpp
    src/Save.cpp
    src/Settings.cpp
    src/Social.cpp
    src/Streets.cpp
    src/Zoning.cpp
    src/MetroAuthority.cpp
    src/Transit.cpp
    src/TransitGrowth.cpp
    src/NetworkPlan.cpp
    src/Venues.cpp
    src/Wardrobe.cpp
    src/Dressing.cpp
    src/Weather.cpp
    src/World.cpp
    src/Behaviour.cpp
    src/Arrivals.cpp
    src/Outings.cpp
    src/BehaviourPatrols.cpp
    src/Walks.cpp
    src/Describe.cpp
    src/Generation.cpp
    src/Residents.cpp
    src/Validation.cpp
    src/ValidationCentre.cpp
    src/ValidationGuideway.cpp
    src/ValidationItems.cpp
    src/ValidationRecords.cpp
    src/ValidationRoutes.cpp
    # The architect (task S3): the styles' tables and the floor plans, moved
    # from app/ so the sim can take its rooms from them (namespace mechapunk).
    src/architect/BuildingStyles.cpp
    src/architect/BuildingPlan.cpp
    src/architect/LabInteriorPlan.cpp
    src/architect/LabInteriorCivic.cpp
    src/architect/LabInteriorOffices.cpp
    src/architect/LabInteriorWork.cpp
    src/architect/MegaTower.cpp
    src/architect/LabInteriorTower.cpp
    src/architect/LabInteriorMall.cpp
    src/architect/LabInteriorHomes.cpp
    src/architect/PlanRooms.cpp
)
add_library(mechapunk::sim ALIAS mechapunk_sim)
target_include_directories(mechapunk_sim PUBLIC include)
target_compile_features(mechapunk_sim PUBLIC cxx_std_23)
# Save.hpp exposes the glaze JSON tree that migrations edit.
target_link_libraries(mechapunk_sim PUBLIC glaze::glaze)
