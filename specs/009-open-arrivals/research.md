# Research: Open Arrivals

Trials on 2026-12-29 with 20 towns (seeds 1 to 20, `--town --days 120`), averages at day 120 unless said otherwise.

| Rule | Robots (least to most) | Out of work | Broke | Towns where City Hall owed (days, most) |
|---|---|---|---|---|
| 3 a night (today) | 357.8 (356 to 358) | 4.8 | 44 | 1 (2 days, 51) |
| 100 a night | 1241.7 (876 to 1595) | 50.9 | 215 | 2 (16 days, 7179) |
| no number, today's job check | 1251.8 (876 to 1617) | 46.0 | 206 | 2 (16 days, 8094) |
| no number, the jobless counted | 1037.7 (535 to 1513) | 41.9 | 200 | 0 |
| the same, builders' places not counted | 1013.1 (498 to 1513) | 31.2 | 171 | 0 |

## R1: What a free job is

**Decision**: All open places on all shifts, the builders' included, less residents and expected newcomers without a job.

**Rationale**: Today's check asks only whether the next robot's shift has an opening. That stays true with hundreds out of work: seed 17 took 56 newcomers on a day with 181 jobless, up to 314, and City Hall borrowed 8,094 credits for their support. With the jobless counted no town owed anything.

**Alternatives considered**: A share of the population a night (a number again, which the user declined); leaving out the builders' places (little gained, and builders are what a growing town needs).

## R2: Shifts without an opening

**Decision**: The next id whose shift has an opening is used; ids passed over are never given to anybody.

**Rationale**: A robot's shift follows from its id. Today the night ends at the first id whose shift is full, though another shift may have work. In the 20 towns this never happened - the figures are the same with and without it - so it is a safeguard for FR-004, not a cure for anything seen. The days on which nobody comes are days without a free bed or job. Ids only ever grow and gaps in them mean nothing.

**Alternatives considered**: Bringing the robot without a job (against FR-004); letting the shift be chosen (changes every robot's shift).

## R3: The setting

**Decision**: `population.immigrantsPerNight` goes; `population.immigration` stays as the switch. Save version 95.

**Rationale**: The user chose no fixed number. A setting nobody needs would have to be explained and tested, and 0 for "no limit" reads as "nobody".

## R4: Speed

**Decision**: The openings (`Openings`, REQ-274), the free homes and the banks' accounts are looked up once a night and kept in step as newcomers are chosen.

**Rationale**: Before, every newcomer went through all robots and homes several times: about 13 ms for 114 newcomers in a city of 3000. Two towns took up to 480 newcomers in a day. Now a full day's 684 cost 2 to 5 ms in cities of 3000 to 6000. Saves of a full city and of two towns after 200 days are the same byte for byte.

## R5: Years later

Two towns run on: 4061 and 4317 robots on day 300, 8186 and 8448 on day 500, some 10,500 on day 600, and City Hall never in debt. Out of work: 7 to 8% on day 300 and 11% on day 600; with 3 a night 2 to 5% on day 300 and up to 12% on day 1000. The claim that ran 20 towns for 1000 days took over 25 minutes, so it runs 300 days.
