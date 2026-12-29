# Contract: geometry of the centre

What the simulation lays and the view draws must agree on these numbers. They stand in one header, `sim/include/mechapunk/sim/Centre.hpp`. Metres; x east, z south.

## Blocks (middle of street to middle of street)

| Gap | Metres |
| --- | --- |
| the square, both ways | 134 |
| the columns west and east of it | 190 |
| City Hall's row, north of it | 230 |
| the station's row, south of it | 134 |
| the row beyond the station's | 230 |

In a town the last one is the first ring, so the first ring is 230 on all sides. All other gaps are drawn as before.

The four streets round the square, and the streets the two interchange lines run on from one level stretch to the next, are never left out by `streetRemovalOdds`.

## Lots

| | Width | Depth | Place |
| --- | --- | --- | --- |
| Square | 110 | 110 | the whole block |
| City Hall | 70 to 90 | 40 to 60 | north, in the middle of its street |
| Central station | 60 | 110 | south, in the middle of its street |
| Strip | 16 | 4000 | from the station's back southward, about its middle |

In a town the dormitory stands on the west side and the workshop on the east, each in the middle of its street.

## Heights of metro track at crossings (`DeckAt`)

| Crossing | East-west | North-south |
| --- | --- | --- |
| the interchange | -8 | -14 |
| the square's south-east corner | -8 | no line |
| the square's north-west corner | no line | -6, no station |
| the crossing south of the interchange | no line | -6, no station |
| everywhere else | 8 | 14 |

- Track is level for 15 m either side of every crossing: past the crossing street, along half a platform, and to where a curve begins. Between two of these stretches of different height it slopes, eased over 20 m at both ends, never steeper than 12%.
- Track at a crossing is above 5 m or below -6 m, or at -6 m.
- A depot stands only on a street whose both ends are at 8 or 14 m: no track branches off a ramp. A line whose streets are all ramps, in a new town or a very small city, waits for the next ring of streets.
- "No line": the planner and the generated pattern keep off that street there.
- A line may pass the interchange but not end at it, and always stops there. The distance between stations (`metro.stationSpacingMeters`, 240) is counted outward from the interchange. The column west of the square is only 190 m wide: its far crossing gets a station only when the line would have none on that side otherwise.
- Two tracks count as crossing only when they are less than 3 m apart in height where they meet.

## Intercity

- Track at 14 m. Platforms of 80 m inside the hall. The train is 78 m long and has a cab at both ends.
- Time from the tunnel mouth to the platform follows from the distance to the station; the simulation starts a train 4 km out, where the strip ends.
- The tunnel mouth stands at the edge of the ground, but never beyond the end of the 4 km track less the length of a train, however large the city grows. The view hides every car beyond it.
