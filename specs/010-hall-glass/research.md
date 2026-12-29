# Research: Hall Glass

## R1. How a pane knows its hall

**Decision**: A pane carries its hall: which picture, where the hall's middle and floor are, how wide and high it is. The window shader traces one box of that size for every pane of the hall.

**Rationale**: Today a pane's room is made from the pane's own size, so a hall is cut into storeys. With the hall's own box, neighbouring panes meet by themselves, and a pane cut by a door or an open floor still shows the right part.

**Alternatives**: one pane over all floors (an open floor could not cut it; doors would not fit); the real inside behind clear glass (the user chose painted halls only).

## R2. Cost

**Decision**: One wide pane a floor, with the bars before it, and one more only for each further door.

**Rationale**: A hall's place is a property of the material, and each material is a draw of its own. One pane for each bar would make dozens a building; this makes 2 to 6.

## R3. The pictures

**Decision**: A picture of its own, `assets/textures/halls.png`, drawn by `scripts/make_hall_atlas.py`: a row a hall, a bay for the middle and a bay for the sides (mirrored on the other side), 256 texels a face. Two layers stand in the hall, one near the glass and one half way in.

**Rationale**: Lots differ in width, so an odd number of bays about 8 to 15 m wide keeps the middle in the middle without stretching. Two layers give depth when the camera moves.

## R4. Far buildings

**Decision**: The simple form draws a hall's panes by themselves, a little before the wall, as it does the panes of City Hall's panels.

**Rationale**: The wall tiles know only rooms; the same material shows the same hall at any distance.
