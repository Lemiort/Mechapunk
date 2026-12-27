# Gangs and crime

Gangs, joining, robbery, arrests, officers, gang fights, crime statistics and the gang page.

REQ coverage: REQ-007..REQ-018.

## Implemented rules

- REQ-007 | Save format v18 adds gangs, each robot's gang and arrests, crime day counters and the gangMembers statistic. | sim/include/mechapunk/sim/World.hpp, tests/GangRosterTests.cpp
- REQ-008 | Gangs exist in new and old cities: one per 1500 robots (2 to 6), with fixed names and colours, a turf habitat, and pairwise friendly/neutral/rival relations, deterministic from the save's seed. | sim/src/GangFounding.cpp, tests/GangRosterTests.cpp
- REQ-009 | Robots join a gang when out of work, in debt, broke, or young in a dorm; a close friend raises the chance; officers never join; employed robots leave, and three arrests expel a member. | sim/src/Gangs.cpp, tests/GangRosterTests.cpp, tests/StagedCrimeTests.cpp
- REQ-010 | Gang members rob robots who are neither friend nor gang-mate at night (3% per pair per 10 minutes); loot stays in the members' credits. | sim/src/Gangs.cpp, tests/GangCrimeTests.cpp, tests/GangOfficerTests.cpp, tests/StagedCrimeTests.cpp
- REQ-011 | An officer on shift turns a robbery into an arrest; a member who robbed in the last hour is arrested when an officer arrives; the fine goes to City Hall. | sim/src/Gangs.cpp, tests/GangOfficerTests.cpp, tests/StagedCrimeTests.cpp
- REQ-012 | Officers patrol venues the city was robbed in over the last hour, so arrests follow the crime's geography. | sim/src/BehaviourPatrols.cpp, tests/StagedCrimeTests.cpp
- REQ-013 | Rival gang members in one room lose 30 affinity and fight at 1%; gang outings concentrate near own or rival turf so rivals actually meet. | sim/src/Gangs.cpp, tests/GangOfficerTests.cpp, tests/StagedCrimeTests.cpp
- REQ-014 | [visual] The Statistics Crime tab plots robberies, robbed credits, arrests, fights and gang members, with a linked gang table. | app/Statistics.cpp
- REQ-015 | The gang inspector page shows colour, turf, relations, members, recent crimes and rivals in turf; a gang link opens the page and moves the camera to its turf. | app/InspectorGang.cpp, tests/GangListsTests.cpp
- REQ-016 | Each robot's frame carries its gang's colour (`gangColor`, 0 for none) for the city view. Not shown for now: robots drawn from parts (REQ-284) have no colour of their own yet. | app/SimulationHost.cpp, app/SimulationHost.hpp
- REQ-017 | Save format v20: arrests name the arresting officer - the chronicle reads "X arrested Y", the officer remembers "arrested <robber>" and the robber "arrested by X". | sim/src/Gangs.cpp, tests/GangOfficerTests.cpp, tests/SocialTests.cpp, tests/StagedCrimeTests.cpp, tests/WorldTests.cpp
- REQ-018 | Robots keep two memory shares (12 ordinary, 12 crime) so arrest memories outlive the card. | sim/src/Social.cpp, tests/StagedCrimeTests.cpp

## Pending user checks

- User to check the Crime tab, the gang page and the gang colours in the game.
