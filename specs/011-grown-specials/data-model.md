# Data Model: Special Buildings in Growing Towns

| Field | Constraint |
|---|---|
| `CitySettings.residentsPerVenue` | integer, default 2500, 10 to 1000000 |
| `CitySettings.residentsPerMall` | integer, default 1500, 10 to 1000000 |
| `Project.reason` | gains `VenuesShort`, saved as "venuesShort" |

Save version 96; older saves are not read. A site's `Building.style` is set the night it starts, as before; `Building.shift` is the site's until it ends and its kind's afterwards.
