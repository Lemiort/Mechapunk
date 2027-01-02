# Implementation Plan: Hospitals and Malls on Demand

**Branch**: `023-care-and-malls` | **Date**: 2027-01-02 | **Spec**: [spec.md](spec.md)

## Summary

Hospitals get treatment wards that robots visit, and take over every repair. Repair shops disappear, clinics only fit parts, and the black market only sells them. Then hospitals are built for the patients who found no bed, and malls for the money they would earn, both near the robots who need them.

## What was measured

Cities after five days and 20 hours, and the user's own city (day 1128):

| City | Repair shops: number, places, visits that day | Clinics: number, places, visits that day | Hospitals | Mean price, shops and clinics |
|---|---|---|---|---|
| 300 robots, seed 3 | 2, 32, 61 | 2, 26, 84 | 1 | 99%, 100% |
| 2,000 robots, seed 2 | 14, 247, 341 | 14, 207, 469 | 2 | 99%, 100% |
| 10,000 robots, seed 1 | 52, 979, 1,984 | 53, 985, 2,236 | 10 | 100%, 100% |
| The user's, 22,987 robots | 114, 989, not counted | 111, 1,007, not counted | 12 | 208%, 192% |

- About 0.42 repair visits a robot a day. At 10,000 robots, with 45 minutes at a repair shop and 90 at a clinic, that is some 4,800 hours in bed a day: 200 beds if they were always full, so an estimated 300 to 500 with the rush and the empty hours.
- A hospital today has about 280 to 330 places, all of them jobs. None are for patients.
- The user's city is short of repair places: its prices have about doubled.

## Decisions

1. **A treatment ward is a venue in a hospital** (new room kind). Some of a hospital's floors are treatment wards with beds for patients and staff of their own; the others stay workplaces. It is open day and night.
2. **Two kinds of repair, as today's prices have it**, so that poor robots are not shut out: a small one (30 credits, 30 to 60 minutes) for condition, hands and legs, and a treatment (100 credits, 60 to 120 minutes) that also takes wear away and mends head and torso. Torso surgery stays as it is. Each takes a bed. The robot chooses by need and purse.
3. **Parts are carried.** A bought part is an item in the robot's keeping, with its quality. It takes no hand, so that a robot without hands can carry one. It goes with a robot that moves away; when its owner is scrapped the black market gets it.
4. **Clinics** fit a carried part for a fee, or one from their reserve (one of each, as now) for more than a hospital's new part. They neither mend nor do surgery.
5. **A robot without legs** crawls to a hospital or a clinic, whichever it can pay and reach.
6. **Every new city and seed town has a hospital**, sized to its robots, so nobody is without repair on the first day.
7. **When a hospital is built**: each night the robots that wanted a repair, could pay, and found no free bed in reach are counted, with their homes. When that has gone on for several nights and would fill a good part of a new hospital, one is raised. Lack of jobs no longer raises hospitals.
8. **When a mall is built**: each night the earnings of a mall are estimated from crowded and dear venues near each lot. The richest company that can afford it raises the size that pays best, if it repays in the time set. The rule of one mall for 1,500 robots goes.
9. **Where**: the free lot with the shortest ways, metro included, for the robots counted. Hospitals count those the others serve worst; malls lose what a mall nearby already takes. Only one of each kind is in building for the same need.
10. **Empty ones**: a ward that stays quiet closes as any venue does and becomes a workplace ward again, but never the last one of the city.

Numbers named "several", "a good part" and "the time set" become settings, tuned in the long runs.

## Constitution Check

- **Determinism**: counts and choices go in id order and use the world's own random numbers. Same-seed test.
- **Money adds up**: every fee and part is a sale through `Sell`. The ledger tests cover the new ways to pay.
- **Saves**: the version goes from 104 to 105 with a new fixture. Older cities do not load. Everything that changes the format is made in step 1, so that it changes once.
- **No teleporting**: patients walk to the ward and its beds as guests do today.
- **Small modules**: new rules go into new files (`Care`, `Parts carried`, `Demand for buildings`).

## As built, step 1

- The two kinds of repair are two room kinds, `RepairWard` and `Ward`, not a choice at one bed: each has its own price, staff and demand, as every venue has.
- Five in seven of a hospital's rooms are wards, every third for outpatients; a bed for seven robots. Chosen by 40 day runs at 10,000 robots, seeds 1 to 3: a bed for ten with more outpatients than treatment lost 10 to 19% more robots than before, this loses 6 to 25% fewer. Three rooms in seven saved more still, but took twice the jobs, so that cities of 4,000 had no factory.
- Towns of 120 days (seeds 1 to 20) grew to 1,050 robots, 1,125 before: a hospital gives fewer jobs than it did and was still raised for jobs. Now a hospital is raised for beds (one for seven robots), jobs are raised by the other kinds, and a town counts as stalled under 4% growth in seven nights instead of 1%: 1,149.
- A quiet ward with night staff cannot close, for nobody is turned out of a room. No ward was quiet in 23 long runs; step 2, which decides when hospitals open, decides this too.
- A carried part cannot be robbed: a robber takes credits, and parts are next to never lost.
- No limb was lost in any of the runs, before or after, so clinics have next to no patients. Whether worn limbs should be replaced too is for the user to say.

## Order

Each step is tested, reviewed, committed and pushed on its own.

1. **Hospitals repair, clinics fit, the market sells** (stories 1 and 2), with the new save format. The city must live without repair shops before anything else changes. Gate: the 40 day run at 10,000 robots, against today's: deaths, wear, condition, unemployment.
2. **Hospitals where they are needed** (story 3). Gate: the long run, and a growing town.
3. **Malls that pay** (story 4). Gate: the same.

## Risks

- Robots in far districts have a longer way than to the repair shop round the corner. Step 1 founds enough hospitals, and step 2 corrects it. Watch: condition and deaths.
- The staff of some 50 repair shops at 10,000 robots lose their jobs. Their units reopen as other venues, and the wards need staff.
- Every robot weighs every ward when it goes out: fewer, larger venues than today, so this should not cost speed. Measured with the speed check.
