# Data Model: Open Arrivals

| Field | Change |
|---|---|
| `PopulationSettings.immigrantsPerNight` | Removed, with its range |
| `PopulationSettings.immigration` | Unchanged: 0 or 1. With 1, newcomers come beyond the replacements |
| `WorldState.expected` | Unchanged in form; may now hold a whole day's seats beyond the replacements |

Worked out each midnight and never saved: free dorm beds, free jobs left over (`research.md` R1), and seats nobody has on the coming day's trains.

Save version 95, game version 0.95.0.
