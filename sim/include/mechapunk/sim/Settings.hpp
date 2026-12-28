#pragma once

// The settings of a simulation: the numbers that decide how a city behaves
// and that a test may want to change to reach a corner case quickly. A city
// is made from a seed *and* a set of settings (`WorldParams`), and every
// default below is the value the game has always used, so `SimSettings{}`
// plays exactly as before.
//
// The settings are part of the saved state (`WorldState::settings`, save
// version 28): a city keeps the knobs it was made with after a save and a
// load, so a saved experiment repeats.
//
// Every field is an int64 so one table can name and range-check them all
// (`ApplySetting`, used by `mechapunk-sim --set name=value`); the code that
// reads a setting converts it to the type it needs.

#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>

#include "mechapunk/sim/CentreSettings.hpp"

namespace mechapunk::sim {

// How crime and its policing run: the knobs a test turns to reach a corner
// case fast (every pair robs, no gang hangs out at venues, officers never
// patrol).
struct CrimeSettings {
    // B4: percent of the eligible pairs that try a robbery at all. An officer on
    // shift in the room turns such an attempt into an arrest (B5).
    std::int64_t robberyPercent{3};

    // Percent of the meetings of two rival gang members, in one room at one
    // check, that come to a fight. A test raises it to see fights in a small
    // town instead of running a big one for weeks.
    std::int64_t fightPercent{1};

    // L6: what a fight between rival gang members costs each fighter: lasting
    // wear, condition of the upkeep need (the one repair shops restore), and
    // condition of one body part.
    std::int64_t fightWear{20};

    std::int64_t fightConditionLoss{100};

    std::int64_t fightPartDamage{150};

    // L13: what a robbery takes from one part of the victim's body.
    std::int64_t robberyDamage{60};

    // B14b: percent of a member's outings that hang round a gang. Members used to
    // pick their outing out of the city's ~484 venues as if they were not in a
    // gang, so two rival members shared a room barely at all and the 1% fight roll
    // had almost nothing to act on (24 fights in 40 days at 10000 robots).
    std::int64_t gangOutingPercent{50};

    // How near a gang's turf counts as the neighbourhood it hangs round, in street
    // meters: 40 of them is the turf's own street corner, where up to four
    // buildings stand and where its ground floor venues are. Narrow on purpose:
    // it is what crowds a gang's members into a handful of venues, so the members
    // of the gang it fights turn up in the same rooms.
    std::int64_t turfReachMeters{40};

    // Officers patrol venues within this walk of the station, and look round
    // each for this long before walking back.
    std::int64_t patrolReachMinutes{10};

    // How long an officer looks round a venue before walking back.
    std::int64_t patrolStayMinutes{15};

    // B14: how far back the chronicle is searched for robberies when an officer
    // picks the venue to patrol. A uniform pick out of the city's ~484 venues
    // left B13's arrest rule invisible at 9 arrests in 40 days, because an
    // officer almost never stood where the robbers were standing; robbers of a
    // fresh crime still are at its venue, so the officer goes to a venue the
    // city robbed within this many minutes instead, when one is within reach.
    std::int64_t crimeLookbackMinutes{60};

    // One gang for this many robots, but at least `minGangs` and at most `maxGangs`:
    // a city is founded with that many, and a growing town founds one more each
    // time its robots pass another multiple (step K18). A town sets `minGangs` 0.
    std::int64_t robotsPerGang{1500};

    std::int64_t minGangs{2};

    std::int64_t maxGangs{6};

    bool operator==(const CrimeSettings&) const = default;
};

// When the city raises a building and what a site is: a test sets the streak
// to one night to see a site go up at once, or the shares to 0 or 100 to
// force or forbid one.
struct ConstructionSettings {
    // Nights of the same shortage before the city raises another building. One
    // tight night is weather; a week of it is the city running short of homes
    // or of jobs.
    std::int64_t streakNights{7};

    // Floors a new site raises above its ground floor, one of them a night, so
    // `daysLeft` is also the floors still to come. A habitat site rises higher
    // where its land holds more (`LeastHabitatFloors`, ConstructionRules.hpp):
    // this is the least it builds. The ground floor stands from
    // the first night and holds only the site office (step D3b): `ReviewUnits`,
    // which only works on ground-floor units, branches that loop by kind - a venue,
    // a workspace, an empty unit - and so leaves the office alone.
    std::int64_t habitatFloors{6};

    // Floors above the ground floor of a new workplace (a habitat: see above).
    std::int64_t workplaceFloors{4};

    // Zoning: 1 raises workplaces on the free plots nearest the middle of the
    // city and homes only beyond its farthest workplace, so robots commute from
    // the homes round the edge into a district of work; 0 puts every new
    // building on the plot nearest the middle, homes and work mixed.
    std::int64_t zoning{1};

    // Builders a site's office holds: the crew that raises its floors while the
    // project is up, the jobs step D3c gives out. Until that step lands nobody
    // works there, and the capacity only has to be the non-zero number
    // `ValidateWorldState` asks of every room.
    std::int64_t siteBuilders{6};

    // Credits a night the site asks for. `PaySupplies` (Money.cpp) moves the
    // owner's sector's share of them into the supply market: half for the
    // housing trust, and nothing for an industry corporation, whose supplies
    // are what every other sector buys from it.
    std::int64_t siteSuppliesNight{200};

    // Floors a demolition takes down a night: a demolition project's
    // `daysLeft` is ceil(floors / this) at its start (Construction.cpp), and
    // each night the building loses this many floors' rooms until none stands
    // and the plot is free again (task S7).
    std::int64_t demolishFloorsPerNight{4};

    // Credits a demolition costs a night, the same price as a site's supplies
    // (`siteSuppliesNight` above), paid through `PaySupplies` like the
    // supplies and counted into the project's `costSoFar`.
    std::int64_t demolitionCostNight{200};

    // Nights of notice a redevelopment project gives its building before
    // floors come down (task S7b): a Demolish project starts with
    // `Project::noticeLeft` at this, and each notice night its move-out
    // closes the building's venue rooms and moves its residents out the way
    // an eviction does (CareersHomes.cpp). At 0 the notice has no nights:
    // a project made with it moves its tenants out the night it is made and
    // demolishes when the building stands empty.
    // REQ-141 REQ-142 REQ-146
    std::int64_t noticeNights{3};

    // Nights of extra rent a redevelopment must pay back before the owner
    // pulls the trigger (task S7c): the nightly rule in ReviewConstruction
    // redevelops a habitat when (new rent - current rent) x this exceeds
    // the demolition, supplies and lost rent it costs. A longer number waits
    // for a fatter gain; 0 would redevelop on any gain at all, so the range
    // starts above it.
    std::int64_t paybackNights{120};

    // The share of the market's homes that may stand empty before homes are short.
    // The market's homes are the ones `SetPrices` (Units.cpp) counts class by class
    // when it moves market rents: every apartment but a government dorm room, that
    // is the homes a robot can afford and move into. A quarter of them standing
    // empty is room enough to live in; under that for a week the city is running
    // out of homes. Measured: a young city leaves 75 to 85 per cent of them empty
    // around its twelfth night (most robots still live in a dorm bed) and fills
    // them by its thirtieth, so this bites when the market really runs out.
    // Free dorm beds (beds no robot sleeps in, in finished dormitories) under this
    // share of all dorm beds, for `streakNights` nights, make the city raise a
    // dormitory: a habitat of dorm rooms on every floor, owned by the housing trust.
    // 0 turns the rule off, as in a full city, whose dorms start about full and
    // empty as robots move out; a growing town sets 10.
    std::int64_t freeBedsPercent{0};

    std::int64_t marketVacancyPercent{25};

    // The share of the population out of work above which jobs are short: the
    // same share at which `ReviewUnits` (Units.cpp) reopens an empty unit as a
    // workspace. Below it the city has work for everyone it needs; above it for a
    // week it needs more, and a workplace is raised when no empty unit is left.
    // Measured: a young city has 0 to 3 per cent of its robots out of work, so
    // this bites only in a city whose jobs really have gone.
    std::int64_t unemploymentPercent{5};

    // Daily rent of a new habitat's lowest floor, a credit more a floor up,
    // as generation asks of its own habitats (City.cpp).
    std::int64_t baseRent{30};

    bool operator==(const ConstructionSettings&) const = default;
};

// How robots spend their day: outings, breaks at home, wear and repairs, the
// weights of the choice of where to go next, and an officer's patrol.
struct BehaviourSettings {
    // Daily variation added to a robot's punctuality.
    std::int64_t maxDailyExtraMinutes{10};

    // A day off starts no earlier than this and may start up to two hours later.
    std::int64_t outingEarliestMinute{540};

    std::int64_t outingSpreadMinutes{120};

    // No new outings from home after this minute of the day.
    std::int64_t lastOutingMinute{1320};

    // A break at home between outings on a free day.
    std::int64_t minHomeBreak{90};

    std::int64_t maxHomeBreak{240};

    // A shorter break at home after work before thinking about going out.
    std::int64_t minEveningBreak{30};

    std::int64_t maxEveningBreak{90};

    // An outing needs at least this long before the robot must be back.
    std::int64_t minOutingMinutes{60};

    std::int64_t wearPerClinicPoint{3};

    // Chance in percent that a black market part turns out dodgy, and the wear
    // it causes.
    std::int64_t badPartPercent{10};

    std::int64_t badPartWear{60};

    // Arriving late costs this much performance.
    std::int64_t latePerformance{3};

    // Weights of the evening decision. Going home is judged by an hour of rest.
    std::int64_t homePeriods{6};

    std::int64_t homeComfort{120};

    std::int64_t bedtimeUrge{400};

    std::int64_t bedtimeWindow{120};

    std::int64_t walkCostPerMinute{6};

    std::int64_t priceCostPerCredit{3};

    std::int64_t maxWhim{80};

    // Going straight from one venue to another of the same kind is less
    // appealing than trying something different.
    std::int64_t sameKindPenalty{150};

    // Below this condition a robot pays for repairs from its savings.
    std::int64_t repairUrgentCondition{400};

    // A robot at a clinic loses this much wear every ten minutes, and values a
    // clinic visit by a third of its wear.
    std::int64_t clinicWearRepair{2};

    bool operator==(const BehaviourSettings&) const = default;
};

// Jobs: raises, promotions, firing, hiring, moving up and sharing a home.
struct CareersSettings {
    // Nights of rent owed that get a tenant evicted, or an owner of upkeep
    // owed that make it sell its home.
    std::int64_t evictionNights{5};

    // Performance below this gets a robot fired.
    std::int64_t firingPerformance{-12};

    // A shift earns 0 to 2 points of performance, less for a robot that turned
    // up worn down or miserable.
    std::int64_t bestShift{2};

    std::int64_t wornDownPenalty{3};

    std::int64_t miserablePenalty{1};

    std::int64_t fitCondition{300};

    std::int64_t fitCharge{150};

    std::int64_t contentNeed{200};

    // Chance in percent that a robot out of work is hired on a given night, if
    // there is an opening.
    std::int64_t hirePercent{50};

    // Owing this many nights of rent gets a robot evicted.
    // Robots with this much saved sometimes move to a nicer, pricier apartment
    // they can pay for this many nights from savings.
    std::int64_t moveUpSavings{500};

    std::int64_t moveUpPercent{10};

    std::int64_t affordNights{12};

    // Each night, the chance in percent that a robot living alone in a rented
    // home asks its closest friend to move in together.
    std::int64_t shareHomePercent{10};

    // Sharing is how robots afford more sooner: each needs only this many
    // nights of its share saved, where moving alone takes kAffordNights.
    std::int64_t shareAffordNights{10};

    bool operator==(const CareersSettings&) const = default;
};

// How a new city is laid out: street gaps, building heights, rents, stores,
// jobs per building and the metro stations.
struct CitySettings {
    // One candidate street segment in this many is considered for removal.
    std::int64_t streetRemovalOdds{10};

    // Habitats at the city's edge have five to ten floors of homes; toward the
    // middle they rise to fifteen to thirty.
    std::int64_t minFloors{5};

    std::int64_t maxFloors{10};

    std::int64_t minCentralFloors{15};

    std::int64_t maxCentralFloors{30};

    // Tall habitats get one more store, and bigger stores, so there is as much
    // room in venues for each resident as in a habitat of kTypicalResidents
    // with an average number of stores.
    std::int64_t residentsForExtraStore{100};

    // Daily rent of a habitat's lowest studios; each floor up costs a credit
    // more. Other classes cost a multiple, in percent; dorm rooms are cheap
    // whatever the floor.
    std::int64_t minBaseRent{25};

    std::int64_t maxBaseRent{40};

    std::int64_t dormRent{8};

    // A new city has a dorm bed for every robot, and homes on the market for
    // this share of them, in percent.
    std::int64_t marketHomesPercent{60};
    // How dense a generated city is (task X, step X8c2): the most of its
    // street frontage (`FrontageMeters`) its buildings' lots may take, a lot
    // taking its width and a metre's margin each side. Generation grows the
    // street grid until its buildings fit within this share.
    // REQ-171
    std::int64_t builtFrontagePercent{60};

    std::int64_t minStores{2};

    std::int64_t maxStores{3};

    // Workplaces grow toward the middle the same way.
    std::int64_t minWorkplaceJobs{15};

    std::int64_t maxWorkplaceJobs{40};

    std::int64_t minCentralJobs{60};

    std::int64_t maxCentralJobs{160};

    std::int64_t minWorkspaceSize{5};

    std::int64_t maxWorkspaceSize{10};

    // The floor area a workspace's desk takes, in square metres: a plan
    // zone's area over this gives its places (task S5c).
    std::int64_t deskAreaSquareMeters{8};

    std::int64_t stationSpacing{2};

    // Only for a grid too small for a centre: with one, the pattern of
    // stations passes the crossing at the square (REQ-302).
    std::int64_t stationOffset{1};

    // 1: a generated city is laid without a metro, and its City Hall plans one
    // night by night (NetworkPlan.hpp), as a growing town does; 0: the
    // generated grid of lines.
    std::int64_t plannedMetro{0};

    // 1 generates a seed town instead of a full city: one dormitory and one
    // workshop on a small grid, with no metro. It grows on its own (task K).
    std::int64_t seedTown{0};

    // Intersections per side of a seed town's grid: the square is its middle
    // block, so there are at least four. REQ-302
    std::int64_t seedGridSize{4};

    // Floors of homes in the seed town's dormitory (twelve beds a floor).
    std::int64_t seedDormFloors{4};

    // Workspaces of the seed town's workshop.
    std::int64_t seedWorkspaces{2};

    // When fewer free plots than this remain, a ring of streets is added around
    // the grid (task K, step K9), until the grid is `maxGridSize` intersections
    // a side. 0 turns it off, as in a full city, which is laid out once; a town
    // sets 4.
    std::int64_t freePlotsMin{0};

    std::int64_t maxGridSize{30};

    bool operator==(const CitySettings&) const = default;
};

// Money: taxes, benefits, rents, supply shares, the central bank, savings,
// mortgages and the floors banks and corporations keep.
struct EconomySettings {
    std::int64_t minPolicyRate{2};

    std::int64_t maxPolicyRate{50};

    std::int64_t bankMargin{5};

    // City Hall's taxes, in percent: of every wage, withheld on payday; of a
    // home's rent each night, paid by its owner; and of a day's profit, paid by
    // corporations and banks. It pays kBenefit credits a night to every robot
    // out of work.
    std::int64_t wageTaxPercent{10};

    std::int64_t propertyTaxPercent{5};

    std::int64_t profitTaxPercent{20};

    std::int64_t benefit{40};

    // The price of an apartment: so many nights of its rent.
    std::int64_t priceNights{100};

    // Owners of a lived-in apartment pay this much of its rent each night for
    // power and water, in percent.
    std::int64_t upkeepPercent{50};

    // Robots sell to the housing trust at this much of the price, in percent.
    std::int64_t sellPercent{90};

    // What a bank keeps before lending or paying out, plus a share of what it
    // has lent, in percent.
    std::int64_t bankFloor{1000};

    std::int64_t corporationFloor{200};

    std::int64_t utilitySupplyPercent{95};

    std::int64_t transitSupplyPercent{95};

    std::int64_t housingSupplyPercent{50};

    // A robot with a job may owe up to this many shifts' wages.
    std::int64_t robotDebtShifts{5};

    // A robot's daily budget for outings: this share of its average day's pay,
    // plus 1/kSavingsSpendDays of what it has saved beyond kSavingsTargetNights
    // of its bills (savings put by for a rainy day), plus a little.
    std::int64_t budgetPercent{80};

    std::int64_t savingsSpendDays{10};

    std::int64_t savingsTargetNights{30};

    std::int64_t baseBudget{10};

    std::int64_t workDaysPerWeek{5};

    // Robots with more saved than this spend a quarter of what is left of
    // their budget on every visit, on better drinks, parts and service.
    std::int64_t comfortableSavings{1000};

    // When robots outnumber this many to a bank, a new bank is founded: robots
    // with credits over `comfortableSavings` buy its shares and the central bank
    // lends what it still lacks for `bankFloor`. Newcomers then bank where there
    // are fewest accounts. 0 turns it off, as in a full city, whose banks are all
    // founded at the start; a town sets 400.
    std::int64_t robotsPerBank{0};

    // A corporation of industry owns at most this many workplaces: a site that
    // would be one more is given to a new corporation, whose capital robots buy as
    // shares. 0 turns it off (the first corporation owns every new workplace), as in
    // a full city; a town sets 3.
    std::int64_t workplacesPerCorporation{0};

    // 1 makes the central bank steer by the price index (`DailyStats::priceIndex`):
    // it compares the index now with 30 days ago, scaled to a year (365 days), and
    // raises the policy rate a step when that is over `inflationTargetPermille` plus
    // `inflationBandPermille`, lowers it a step when under the target minus the
    // band, always between the minimum and maximum rate. 0 keeps the rule on how
    // much money the central bank created, as in a full city; a town sets 1.
    std::int64_t inflationTarget{0};

    // The target, in per mille of the index a year (10 is one percent).
    std::int64_t inflationTargetPermille{10};

    std::int64_t inflationBandPermille{5};

    // Each night, the chance in percent that a robot able to buy an apartment
    // does, and the nights of rent it keeps after paying.
    std::int64_t buyPercent{3};

    std::int64_t buyReserveNights{20};

    // A mortgage needs this much of the price down, and lends at most this many
    // shifts' pay.
    std::int64_t depositPercent{20};

    std::int64_t mortgageShifts{60};

    // Each night, the chance a robot sells an apartment nobody lives in.
    std::int64_t sellVacantPercent{20};

    std::int64_t bankReservePercent{10};

    // Of every credit a sector takes, this much buys supplies from industry.
    std::int64_t minSupplyPercent{20};

    std::int64_t maxSupplyPercent{95};

    std::int64_t minPayPercent{50};

    std::int64_t maxPayPercent{150};

    // Of what a corporation has beyond twice its reserve, the share paid out
    // each night.
    std::int64_t dividendPercent{50};

    bool operator==(const EconomySettings&) const = default;
};

// The robots a city starts with and the newcomers who arrive later: their
// needs, credits, ages, punctuality, and how they wear with time.
struct PopulationSettings {
    std::int64_t minPunctualityMinutes{5};

    std::int64_t maxPunctualityMinutes{20};

    std::int64_t minStartingNeed{550};

    std::int64_t maxStartingNeed{950};

    std::int64_t minStartingCredits{40};

    std::int64_t maxStartingCredits{200};

    // Robots in a new city are up to about a year old.
    std::int64_t maxStartingAge{360};

    // Robots start somewhere between junior and senior.
    std::int64_t highestStartingLevel{2};

    std::int64_t interestsPerRobot{2};

    std::int64_t neglectWear{5};

    std::int64_t neglectedCondition{150};

    // Robots moving to the city are fairly new.
    std::int64_t minNewcomerAge{10};

    std::int64_t maxNewcomerAge{120};

    std::int64_t minNewcomerNeed{550};

    std::int64_t maxNewcomerNeed{950};

    std::int64_t minNewcomerCredits{40};

    std::int64_t maxNewcomerCredits{200};

    std::int64_t minPunctuality{5};

    std::int64_t maxPunctuality{20};

    std::int64_t newcomerInterests{2};

    // 1 gives robots poor-to-rich savings: `richPercent` of them (in percent)
    // start, or arrive, with `richMultiplier` times the usual credits. 0 gives
    // everyone a draw from the usual range, as a full city always did.
    std::int64_t wealthSpread{0};

    std::int64_t richPercent{10};

    std::int64_t richMultiplier{20};

    // 1 lets newcomers arrive beyond the ones that replace scrapped robots: each
    // night up to `immigrantsPerNight` of them, while the city has a free dorm
    // bed and a job with a free place. 0 is a full city, whose population only
    // replaces scrapped robots.
    std::int64_t immigration{0};

    std::int64_t immigrantsPerNight{3};

    bool operator==(const PopulationSettings&) const = default;
};

// Talking, friendships, rivalries and memories.
struct SocialSettings {
    // Chance in percent that a robot starts a talk in ten minutes.
    std::int64_t venueTalkPercent{40};

    std::int64_t workTalkPercent{5};

    // Affinity a talk adds: shared interests make talks go well; without any,
    // talks tend to turn into arguments.
    std::int64_t talkSpread{8};

    std::int64_t sharedTalkBase{-3};

    std::int64_t perSharedInterest{2};

    std::int64_t strangerTalkBase{-5};

    // Beyond friendship or rivalry, each talk moves feelings half as far.
    // A good talk lifts social, more with a friend; an argument costs fun.
    std::int64_t talkSocial{6};

    std::int64_t affinityPerExtraSocial{10};

    std::int64_t argumentFun{4};

    // Partners are picked with weight kPartnerWeight plus affinity / 10.
    std::int64_t partnerWeight{2};

    std::int64_t affinityPerWeight{10};

    std::int64_t forgettable{10};

    // Bonds fade by kFadePerDay each night once the two have not talked for
    // kFadeAfter.
    std::int64_t fadeAfter{2880};

    std::int64_t fadePerDay{2};

    // How much robots want to be where their friends are, or not where their
    // rivals are, when picking a venue.
    std::int64_t friendPull{250};

    std::int64_t closeFriendPull{500};

    std::int64_t rivalPush{200};

    bool operator==(const SocialSettings&) const = default;
};

// Venues and workspaces: prices, rents, vacancies, opening and closing.
struct VenuesSettings {
    // Venue prices move a step a night between these, in percent of base;
    // a venue counts as busy when it had kBusyTurns times its places in guests.
    std::int64_t priceStep{1};

    std::int64_t minPricePercent{50};

    std::int64_t maxPricePercent{300};

    std::int64_t busyTurns{3};

    // Market rents move a point a night while fewer homes than the tight share
    // stand empty, or more than the loose share; within these bounds.
    std::int64_t tightVacancyPercent{5};

    std::int64_t looseVacancyPercent{15};

    std::int64_t minRentPercent{50};

    std::int64_t maxRentPercent{300};

    // A venue closes after this many nights in a row with fewer guests than
    // half its places, its prices already cut to kQuietPricePercent or less; a
    // workspace after as many under half staffed, while under the low share of
    // robots, in percent, is out of work.
    std::int64_t closeAfterNights{10};

    std::int64_t quietPricePercent{80};

    std::int64_t lowUnemploymentPercent{2};

    // Each night an empty unit may open, with this chance in percent: as a
    // workspace in a workplace while over the high share of robots is out of
    // work, otherwise as the venue the city is most short of.
    std::int64_t openUnitPercent{10};

    std::int64_t highUnemploymentPercent{5};

    // Venues of a kind count as in demand while their prices average this, in
    // percent of usual.
    std::int64_t inDemandPercent{105};

    std::int64_t minWorkspaceStaff{5};

    std::int64_t maxWorkspaceStaff{10};

    bool operator==(const VenuesSettings&) const = default;
};

// How the metro grows with a town (task K, step K11).
struct MetroSettings {
    // A town plans its metro (NetworkPlan.hpp) once it has this many
    // buildings. 0 turns it off, as in a full city, whose stations are all laid
    // out at the start; a town sets 6.
    std::int64_t minBuildings{0};

    // About this far apart a line's stations stand, and at least this far a new
    // line keeps from a parallel one.
    std::int64_t stationSpacingMeters{240};
    std::int64_t lineSpacingMeters{240};

    // City Hall builds the planner's best step only if it saves the commutes at
    // least this many minutes a day for every thousand credits it costs.
    std::int64_t minutesPerThousandCredits{2};

    // REQ-082
    // The places of a train car (task O, step O8): seats, then standing
    // places, at most 64 together; at most 30 seats, the 15 slots a row the
    // car of task T has between its doors. A car with none takes nobody and robots
    // walk. A robot that finds a train full waits for the next of its line,
    // up to this many runs, and then walks.
    std::int64_t seatsPerCar{16};
    std::int64_t standingPerCar{24};
    std::int64_t maxRunsWaited{6};

    // A line whose platforms left robots behind by full trains more than this
    // many times a train in a day gets one more train that night, while its
    // headway stays above 1.5 minutes, and City Hall pays the supply market
    // this much for it.
    std::int64_t crowdedPerTrain{20};
    std::int64_t trainCost{3000};

    // Credits City Hall pays the supply market for each station it opens.
    std::int64_t stationCost{2000};

    // Credits City Hall pays the supply market for each street block of track
    // it lays to join a new station to a line (task N, step N7c).
    std::int64_t trackCostPerBlock{500};

    bool operator==(const MetroSettings&) const = default;
};

// How a robot's body parts wear and what they cost (task L).
// How robots move inside buildings (task O, step O5): the stairs, the
// elevators' sweep and the indoor walk between a room and its core.
struct NavSettings {
    // A building of at least this many floors has an elevator car, and from
    // `floorsPerElevator` + 1 floors up it has two.
    std::int64_t minElevatorFloors{4};
    std::int64_t floorsPerElevator{10};
    // Riders a car holds at once between any two floors.
    std::int64_t elevatorPlaces{8};
    // A car's speed, and how long its doors stay open at every floor.
    std::int64_t elevatorFloorsPerMinute{20};
    std::int64_t elevatorStopSeconds{6};
    // Floors a robot climbs a minute on foot (before its legs' factor).
    std::int64_t stairFloorsPerMinute{3};
    // Seconds from a room to the core of its floor, or back.
    std::int64_t indoorSeconds{20};

    bool operator==(const NavSettings&) const = default;
};

struct BodySettings {
    // Condition the legs lose for every hundred minutes a robot is on a walk
    // (a ride on the metro is part of the walk). Nothing reads leg condition
    // before step L8.
    std::int64_t legWearPerHundredMinutes{1};

    // Condition the hands lose together at the end of every shift, and the
    // share of it, in percent and rounded up, that the dominant hand takes.
    // The other hand takes the rest. Nothing reads hand condition before L10.
    std::int64_t handWearPerShift{2};

    std::int64_t dominantHandPercent{70};

    // Condition a dodgy part from the black market takes from one part of
    // the body, besides the wear it causes (step L6).
    std::int64_t badPartDamage{100};

    // Legs at or above this condition walk at full speed; between it and the
    // broken condition walks take up to three times as long. At or below the
    // broken condition a robot can only go by metro (and a walk of more than
    // ten minutes is out of the question), and with legs lost it crawls, a
    // walk taking this many percent of the minutes (steps L7 and L8).
    std::int64_t slowLegsCondition{500};

    std::int64_t brokenLegsCondition{100};

    std::int64_t crawlFactor{500};

    // A hand in this condition or worse cannot hold anything (step L9).
    std::int64_t brokenHandCondition{100};

    // A shift worked with fewer working hands than the job needs loses this
    // much performance (step L11).
    std::int64_t missingHandPenalty{5};

    // A talk's change in affinity falls by (1000 - the partner's head
    // condition) / this, and a robot with a worn head is that many hundredths
    // of the way late for every point it lacks (steps L11).
    std::int64_t headTalkDivisor{500};

    std::int64_t headLateDivisor{100};

    // The battery drains by 100 + (1000 - torso condition) / this percent of
    // what it drains today while the robot is not charging.
    std::int64_t torsoDrainDivisor{10};

    // Repairs, replacement parts and torso surgery (step L12). Every ten
    // minutes at a repair shop the worst of the hands and legs gains
    // mendPerPeriod condition; at a clinic the head and the torso do, up to
    // what the robot's wear allows.
    std::int64_t mendPerPeriod{20};

    // A lost hand or lost legs are replaced at a clinic for newPartPrice, or at
    // the black market for usedPartPrice, a part that starts with usedPartWear
    // condition lost (and may be dodgy, behaviour.badPartPercent).
    std::int64_t newPartPrice{300};

    std::int64_t usedPartPrice{80};

    std::int64_t usedPartWear{300};

    // A torso exchange: once wear passes surgeryWear and the robot can pay
    // surgeryPrice, a clinic visit of surgeryMinutes takes surgeryWearRemoved
    // wear away and gives a new torso, as good as the wear allows.
    std::int64_t surgeryWear{700};

    std::int64_t surgeryPrice{2000};

    std::int64_t surgeryMinutes{240};

    std::int64_t surgeryWearRemoved{500};

    // What a venue that would mend its body adds to a robot's liking for it.
    std::int64_t bodyUrge{300};

    bool operator==(const BodySettings&) const = default;
};

// What a venue stocks and what a home owns (task P, step P2). These are the
// targets of the nightly restock: a venue stocks up to its target times the
// share of today's supplies its owner could pay, a home its plates and cups
// per sleeper. Nothing reads them before step P2b stocks a new city and the
// steps after it let the stock run out.
// REQ-104
struct ItemSettings {
    // Cups and bottles a bar stocks per seat; one opened bottle pours
    // `drinksPerBottle` drinks before the next is opened.
    std::int64_t cupsPerSeat{1};
    std::int64_t bottlesPerSeat{2};
    std::int64_t drinksPerBottle{5};

    // Plates and meals a diner or noodle bar stocks per seat.
    std::int64_t platesPerSeat{1};
    std::int64_t mealsPerSeat{3};

    // Of each kind a shop stocks (snacks, coolant, batteries, plates and
    // cups), scaled by its capacity.
    std::int64_t shopGoods{20};

    // Plates and cups per sleeper of an apartment, owned by the apartment's
    // owner.
    std::int64_t homePlates{2};
    std::int64_t homeCups{2};

    // Every `fineEvery`-th item, counted by its id, is stocked fine instead
    // of plain.
    std::int64_t fineEvery{10};

    bool operator==(const ItemSettings&) const = default;
};

struct SimSettings {
    CrimeSettings crime;
    ConstructionSettings construction;
    BehaviourSettings behaviour;
    CareersSettings careers;
    CitySettings city;
    EconomySettings economy;
    PopulationSettings population;
    SocialSettings social;
    VenuesSettings venues;
    CivicSettings civic;
    MetroSettings metro;
    NavSettings nav;
    BodySettings body;
    ItemSettings items;

    bool operator==(const SimSettings&) const = default;
};

// The settings of a growing town (task K): a seed town that takes newcomers, builds
// dormitories, spreads its streets, metro, banks, corporations and gangs, and has a
// central bank that steers by prices. Everything else stays at its default. The
// game and the runner start one with `--town`.
[[nodiscard]] SimSettings TownSettings();

// Robots a new town starts with.
inline constexpr std::uint32_t kTownRobots = 30;

// Sets the setting called `name` ("crime.robberyPercent") to `value`. Fails
// on an unknown name or a value outside the range that setting makes sense in.
[[nodiscard]] std::expected<void, std::string> ApplySetting(SimSettings& settings,
                                                            std::string_view name,
                                                            std::int64_t value);

// Fails when any setting is outside the range `ApplySetting` allows; a
// loaded save is checked with it (`ValidateWorldState`).
[[nodiscard]] std::expected<void, std::string> ValidateSettings(const SimSettings& settings);

// Every name `ApplySetting` knows, in declaration order.
[[nodiscard]] std::span<const std::string_view> SettingNames() noexcept;

}  // namespace mechapunk::sim
