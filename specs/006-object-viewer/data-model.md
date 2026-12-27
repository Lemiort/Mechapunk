# Data Model: Object Viewer

All of this belongs to the viewer. Nothing is saved except the window layout and the panel's settings of today's lab; the simulation does not change.

## Object (one entry of the list)

| Field | Meaning |
| --- | --- |
| group | buildings, furniture, building parts, street, metro, robots, robot parts and clothes, other items, old box props |
| name | everyday name, unique in its group; the full name `group/name` is unique |
| source | which one: a building style, ornament, prop kind, wardrobe design, outfit, item kind, or a composed object (park, sign, train, platform, viaduct, buffer stop, depot) |
| used | whether the game ever shows it, by the rule of its group below (R3) |
| hasModel | false for the 16 other items; shown as "no model yet" |

- Every style, ornament except `None`, prop kind, design, outfit and other item kind has exactly one entry.
- `used` and `hasModel` are separate marks. An item without a model is not called unused.
- Each of the 64 outfits is an entry of the group robots and opens the robot editor with that look. The four clear-raincoat ones are unused.

| Group | Used when |
| --- | --- |
| Building styles | the simulation can give a building that style |
| Furniture and building parts | a generated building has it |
| Old box props | the game's drawing code names it |
| Outfits | new robots can get it |
| Garments | an outfit that new robots can get has it |
| Body parts | new robots can get it |
| Street and metro objects | the city view draws it |
| Other items | not marked; they are "no model yet" |

## State (by kind of object)

| Object | Choices | At the start |
| --- | --- | --- |
| Building | today's controls; finished, open at floor n, site with n floors | finished |
| Furniture | upholstery colour, from the game's | the game's first |
| Park | size, seed | middle size |
| Sign | poster | first |
| Train | one or two cars; doors 0 to 1 and side; lamps none, head, tail; rolling | two cars, closed, standing |
| Depot | at the edge or on a roof; number of sidings | edge |
| Robot | Look, movement (stand, walk, sit, lie), playing or held at a moment | the outfit picked, standing |

- Picking an object sets the camera; changing a state never does.
- States of an object are kept while the program runs, so going from a robot to a part and back finds the robot as it was.

## Look (a robot)

| Field | Meaning |
| --- | --- |
| slots | one design or none for face, jaw, ears, torso, arms (the pair), left hand, right hand, legs, hair |
| garments | any set of the 43 |
| verdict | the game has it, or the reasons it does not |

Reasons: mixed styles; a part missing; the clothes are no suit; hair under a suit that hides it; a suit new robots do not get.

## Draw (shared with the game)

Mesh name (empty for the unit box), transform in metres, colour, glow, finish, pattern, glass and opacity, poster. An object's box is the box round its draws.

## Level choice

| Choice | Drawn |
| --- | --- |
| as in the game | the level of the game's own rule at the camera's distance |
| held level n | level n at every distance |

| Object | Levels |
| --- | --- |
| Finished building | full, medium, simple (simple only if each wall has a tile) |
| Viaduct | near, far |
| Robot | 0 to 5 |
| Body part or garment | those in its file, up to 0 to 5 |
| Everything else, open building, site | one |

The key L goes from "as in the game" through the levels and round again.

## Placeholder

Item kind and size in metres. Box on the ground like any item, neutral colour, viewer only.
