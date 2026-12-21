# AG. Sign ads: the posters of the city's signs

Status: done 2026-12-19; user to check in the game.

The user asked for ads of the Ozon671 universe (Brepsi and friends) on the
city's signs: every `PieceKind::Sign` piece in the building kit - the
rooftop billboards, the panels on the beacon beams, the blade signs, the
storefront and factory bands - wears a poster instead of a plain glow. The
street-level stands of the first plan (design A) were dropped; the stands'
mesh and textures are gone with it. Afterwards the user did not like that
every building carried a billboard on its roof: billboards now stand on some
roofs only, ~10% of them by default (AG4).

### - [x] AG1. Which poster a sign wears (sign-ads) [REQ-213] [REQ-215] [REQ-216]
**Depends on:** nothing. **Save change:** no - a `KitPiece` is built for the
view and the lab from the building's saved params, never saved itself.
**Open:** `app/SignAds.hpp`, `app/SignAds.cpp`,
`app/BuildingKitInternal.hpp` (`Builder::Add`), `app/BuildingFeatures.cpp`
(the hospital's cross), `app/BuildingKit.hpp` (`KitPiece::ad`),
`app/KitLook.hpp`, `app/KitLook.cpp` (`KitDraw`, `LookOf`).
**Do:**
1. `SignAd(seed, n, a, b)` picks one of 16 posters - four artworks in four
   shapes - from the piece's face (its widest horizontal side over its
   height: blade, panel, board, band) and the lab's `Hash` of the building's
   seed and the sign's number, so the same building always wears the same
   ads and the pick is deterministic.
2. `Builder::Add` assigns it to every Sign piece through the sign counter;
   the hospital's lit cross clears it again - the cross is the hospital's
   own sign, not an ad.
3. `KitDraw` carries the piece's `ad` through `LookOf` to the consumers.

### - [x] AG2. The posters as materials (rendering) [REQ-217]
**Depends on:** AG1. **Save change:** no.
**Open:** `app/GameRenderer.hpp`, `app/GameRenderer.cpp`
(`MaterialPalette`), `app/CityMassing.cpp`, `app/CityInteriors.cpp`,
`app/BuildingLab.cpp`.
**Do:**
1. `LoadSignAds` reads `assets/textures/ads/<SignAdName>` as sRGB at setup;
   a file that did not load leaves no poster and its signs keep their glow.
2. Each poster is a lit material of its own: the poster its base colour and
   its emissive (a backlit panel glowing in its own colours), metallic 0,
   roughness 0.4, the plain geometry pass set outdoors so the rain wets it;
   `SetGlow` scales the posters' emissive with the night's glow.
3. `GetPoster(index)` hands it to the three draw consumers - the exterior
   batches, the cutaway and the lab - each falling back to the pane or the
   piece's own glow when there is no poster.

### - [x] AG3. The artwork (sign-ads) [REQ-214]
**Depends on:** nothing. **Open:** `scripts/make_ad_textures.py`,
`assets/textures/ads/`.
**Do:**
1. Four brands of the Ozon671 universe - Brepsi (standard and merch
   flavour), the Колхоз vodka, the Тихий Дэн audiobook - drawn in code as
   placeholder art, real artwork to replace the files in the same layout.
2. Each brand in the four shapes of its signs: blade 512x1024, panel
   640x800, board 1000x400, band 2048x256, the words stacked on a tall
   poster and set beside the picture on a wide one.

### - [x] AG4. Billboards on some roofs only (building-features) [REQ-218]
**Depends on:** AG1. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/architect/KitPlan.hpp`
(`KitParams::billboardChance`), `app/BuildingFeatures.cpp`
(`Builder::CityMarks`), `app/BuildingLab.cpp`, `tests/BuildingKitTests.cpp`.
**Do:**
1. `KitParams` gains `billboardChance` (0 to 1, 0.1 by default): the share
   of roofs that carry a billboard. `CityMarks` rolls the building's seed
   against it, so most roofs stay clear - the dishes and the antennas stay
   on every roof - and the lab gets a slider for the chance.
2. A test: no chance leaves the roof clear, all of it puts one billboard up.

**Check:** build, `ctest -LE functional`, the budget, the quick sim run, and
the game: every sign kind wears a poster in its own shape; the hospital's
cross stays neon; a poster glows in its own colours at night and wets in the
rain; the same building wears the same ads in every session.
