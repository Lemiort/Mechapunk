# Economy and banks

Money and the closed economy: newcomers' savings, founding, banks, corporations, the price index and the central bank's policy rate.

REQ coverage: REQ-046, REQ-047, REQ-052..REQ-054.

## Implemented rules

- REQ-046 | Newcomers arrive with poor-to-rich savings (population.wealthSpread/richPercent/richMultiplier), drawn on the fixed kWealthStream, never the city random stream. | sim/src/Generation.cpp, tests/SeedTownTests.cpp
- REQ-047 | Seed-town founding: city hall, central bank, one bank, housing trust, and one corporation per sector with a room; share-sale capital via Pay; central bank lending is the only money created. | sim/src/Founding.cpp, tests/SeedTownTests.cpp
- REQ-052 | Banks are founded when robots per bank exceed economy.robotsPerBank, and corporations when a sector's corporations own economy.workplacesPerCorporation workplaces; capital comes from shares and the central bank lends the shortfall. | sim/src/Banks.cpp, tests/BanksTests.cpp
- REQ-053 | A price index (DailyStats.priceIndex) plots in the Economy tab; the central bank steps the policy rate to keep inflation near economy.inflationTargetPermille within its band. | sim/src/Settlement.cpp, tests/CentralBankTests.cpp
- REQ-054 | Gangs form as the town grows (crime.robotsPerGang/minGangs/maxGangs, symmetric stances); StationOpened, BankFounded, CorporationFounded and GangFormed events are notable in the chronicle. | sim/src/Chronicle.cpp, tests/GangGrowthTests.cpp

## Balance observations

- Inflation ran about 10%/yr against the 1% target in the 2026-11 town runs: the policy rate moves only one step a night and small towns with few venues swing; a 365-day run reached a price index of 1582 with the central bank stuck at its maximum rate.
