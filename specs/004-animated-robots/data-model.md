# Data Model: Animated Robots

## Saved (version 84)

### Item, extended

| Field | Change |
| --- | --- |
| `kind` | new values `BodyPart`, `Garment`; neither stacks |
| `material` | new value `Fabric` for garments; body parts are `Steel` |
| `design` | new; which body part or garment. `None` for all other kinds. Saved by name |
| `place` | new value `Worn`: `where` is the robot it is on |

An item on a robot has `count` 1, full `condition`, and the robot as `owner`. The robot's `held` list and free hands ignore it.

### Rules checked on load

1. `where` of a `Worn` item is a living robot.
2. Only `BodyPart` and `Garment` items are `Worn`, and they have a design of their kind; other kinds have none.
3. Each robot has exactly one of each needed slot, at most one hair, and its body slots are of one style.
4. The robot's body and garments together are an outfit in the table.
5. Item ids are unique and in order.

## Tables in the simulation (not saved)

**Design**: name, kind, slot, style, base price.

- Body slots: Face, Jaw, Ears, Torso, Arms, LeftHand, RightHand, Legs; Hair is optional.
- Styles: Standard, Heavy, Light, Feminine. The head slots have no style.

**Suit**: name, garments, whether hair is allowed, whether new robots get it.

**Outfit**: a style and a suit that fit together. From the export: 15 suits on all 4 styles, and Detective (Standard), Diva (Feminine), Qipao with bomber (Feminine), Qipao (Light): 64 outfits. The raincoat's 4 are not given to new robots, which leaves 60.

Four faces, four jaws, two pairs of ears and four hairs multiply this to a few thousand looks.

## Life of an item on a robot

| Event | What happens |
| --- | --- |
| New city | every robot gets its items after the city is stocked |
| Arrival | the newcomer gets its items after its plates and cups |
| Scrapping | the items on the robot are removed with it |
| Later features | an item moves between `Worn`, a room, a hand or a bag, and changes owner |

## In the view (not saved)

- **Look**: the list of part and fit numbers for one robot, worked out from its items through the outfit table. Rebuilt when the population changes, shared between frames.
- **Crowd**: one part in one fit, with its model, material and instances; refilled every frame.
- **Clip**: Walk, Stand, Sit, Lie.
- **Level heights** and **drop heights**: see [research.md](./research.md) R2 and R3.
