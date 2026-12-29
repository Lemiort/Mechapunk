#version 460 core
// A window pane with a room behind it (interior mapping). The ray from the
// camera through the pane goes on into a box behind it - the room - on the
// side away from the camera; the face it meets (the back wall, a side wall, the
// floor or the ceiling) is read from the room atlas, and a furniture layer
// standing part way in is read before it where it is not transparent. Behind
// panorama glass (pane.x = 1) the room is a hall with no side walls, running on
// behind the next panes: its back wall, floor and furniture repeat in bays
// measured along the facade, so neighbouring panes look into the same hall.
// At an outside corner (pane.z for the pane's low end, pane.w its high end)
// the hall ends where the glass turns: the next wall's glazing seen from
// inside - its mullions, slab and blinds - and clear where it is glass, so the
// city behind shows through; a corner pane seen from inside is clear too.
// Curtains, blinds or a roller shade may hang at the glass, in front of it
// all. The pane's thin edges are its frame. Writes the G-buffer as
// DSGeometryPass.fsh does (NEE's metallic-roughness G-buffer): the room lit a
// little by the daylight, its own light (emissiveColor's strength, in one of a
// few colours a window) on top, and the glass's reflection by Fresnel. The
// colours here are worked in as they show on screen (sRGB, as the atlas is
// read) and turned to linear light as they are written. The atlas layout is
// InteriorWindows.hpp's.

in vec3 fN;
in vec2 UV;
in vec4 Position;
in vec3 Tangent;
in vec3 localPos;
in vec3 localNormal;
flat in vec3 localEye;
flat in vec3 paneSize;
flat in vec3 paneCenter;
flat in vec3 axisX;
flat in vec3 axisZ;

uniform sampler2D gSampler5;  // The room atlas (Material's first custom unit).
uniform vec3 emissiveColor;
uniform float exposureScale;  // The camera's pre-exposure, set by the pass.
// x: the room type's row, y: a room's depth, z: its least width (a hall's bay),
// w: a sill's height over the room's floor - lengths in world units.
uniform vec4 room;
// x: variants (columns), y: room types (rows), z: texels of a face, w: where
// the furniture stands, as a share of the room's depth.
uniform vec4 atlas;
// x: 1 behind panorama glass (a hall), y: world units in a meter; z, w: 1
// where the hall ends at an outside corner at the pane's low or high end.
uniform vec4 pane;
// x: which way a panorama pane faces out along its thin axis (+1 or -1).
uniform vec4 outward;
// Before a tall hall (HallGlass.hpp), all in world units: how far the pane's
// middle stands from the hall's, its foot over the hall's floor, and the
// hall's width and height; width 0 before a room. room.z is then a bay's width.
uniform vec4 hall;

layout(location = 0) out vec4 fColor0;  // world position
layout(location = 1) out vec4 fColor1;  // linear base color, occlusion in .a
layout(location = 2) out vec4 fColor2;  // normal
layout(location = 3) out vec4 fColor3;  // metallic in .r, roughness in .g
layout(location = 4) out vec4 fColor4;  // emissive, linear and pre-exposed

const vec3 kGlass = vec3(0.6, 0.8, 0.92);
const vec3 kFrame = vec3(0.07, 0.07, 0.08);
const float kRoomLight = 2.2;
const float kDaylight = 0.55;
// kKitWindowLight's luminance: emissiveColor's strength is measured against it.
const float kLightLuminance = 0.425;
// InteriorWindows.hpp's: simple buildings roll the same dice on the processor.
const float kDiceNudge = 0.0137;
// Room types: home, dorm, office, shop, leisure, empty. How often a window has
// curtains, blinds or a roller shade.
const float kCurtains[6] = float[](0.45, 0.35, 0.05, 0.05, 0.25, 0.0);
const float kBlinds[6] = float[](0.15, 0.2, 0.55, 0.15, 0.1, 0.0);
const float kShade[6] = float[](0.15, 0.2, 0.15, 0.1, 0.1, 0.25);

uint Hash(uvec3 v) {
    uint h = v.x * 2654435761u ^ v.y * 2246822519u ^ v.z * 3266489917u;
    h ^= h >> 15u;
    h *= 2246822519u;
    h ^= h >> 13u;
    h *= 3266489917u;
    h ^= h >> 16u;
    return h;
}

// A number from 0 to 1 from the hash and a salt.
float Roll(uint h, uint salt) {
    return float(Hash(uvec3(h, salt, 7u)) & 65535u) / 65535.0;
}

// Faces of a cell: back, left, right, floor, ceiling, furniture, and the
// corner glazing (InteriorWindows.hpp: four across, two down).
const int kGlazing = 6;

// A face of variant 'variant' of this room type at (u, v), v up.
vec4 Face(int face, vec2 uv, int variant, float lod) {
    float texels = atlas.z;
    vec2 inset = clamp(uv, vec2(1.5 / texels), vec2(1.0 - 1.5 / texels));
    int across = face == kGlazing ? 3 : face % 3;
    int down = face == kGlazing ? 0 : face / 3;
    float column = float(variant * 4 + across) + inset.x;
    float fromTop = float(int(room.x) * 2 + down) + (1.0 - inset.y);
    vec2 size = vec2(atlas.x * 4.0, atlas.y * 2.0);
    // The texture is loaded flipped: its first row is at v = 1.
    return textureLod(gSampler5, vec2(column / size.x, 1.0 - fromTop / size.y), lod);
}

// The colour of a window's light, from its hash: warm bulbs mostly, some
// neutral or cold tubes, a dim lamp; bars and arcades have coloured light.
vec3 LightColor(uint h, int type) {
    float r = Roll(h, 11u);
    if (type == 4 && r < 0.5) {
        return r < 0.25 ? vec3(0.6, 0.22, 0.5) : vec3(0.25, 0.4, 0.62);
    }
    if (r < 0.5) return vec3(0.55, 0.42, 0.25);
    if (r < 0.7) return vec3(0.5, 0.48, 0.42);
    if (r < 0.88) return vec3(0.38, 0.47, 0.56);
    return vec3(0.42, 0.27, 0.13);
}

const vec3 kFabrics[6] = vec3[](vec3(0.55, 0.12, 0.1), vec3(0.85, 0.8, 0.68), vec3(0.15, 0.25, 0.45),
                                vec3(0.25, 0.4, 0.22), vec3(0.6, 0.45, 0.2), vec3(0.45, 0.2, 0.45));
const vec3 kBlindColors[4] = vec3[](vec3(0.85, 0.85, 0.82), vec3(0.75, 0.7, 0.6), vec3(0.4, 0.42, 0.45),
                                    vec3(0.6, 0.55, 0.45));

// What hangs at the glass at (s across 0 to 1, t up 0 to 1, in meters across
// and down from the top): rgb, and a = 1 where it hides the room; 0 for none.
vec4 Hanging(uint h, int type, float s, float acrossMeters, float downMeters, float height) {
    float pick = Roll(h, 21u);
    float t = 1.0 - downMeters / height;
    if (pick < kCurtains[type]) {
        vec3 fabric = kFabrics[Hash(uvec3(h, 22u, 1u)) % 6u];
        // Each side drawn from 5 % to 50 % of the way; sometimes both shut.
        float left = mix(0.05, 0.5, Roll(h, 23u));
        float right = mix(0.05, 0.5, Roll(h, 24u));
        if (Roll(h, 25u) < 0.15) { left = 0.5; right = 0.5; }
        bool covered = s < left || s > 1.0 - right;
        // A rail along the top.
        if (downMeters < 0.04) return vec4(vec3(0.12), 1.0);
        if (!covered) return vec4(0.0);
        // Folds every 12 cm, bunched tighter when drawn back.
        float bunch = s < 0.5 ? 0.5 / max(left, 0.05) : 0.5 / max(right, 0.05);
        float fold = 0.72 + 0.28 * sin(acrossMeters / 0.12 * 6.2832 * min(bunch, 3.0));
        return vec4(fabric * fold, 1.0);
    }
    pick -= kCurtains[type];
    if (pick < kBlinds[type]) {
        vec3 color = kBlindColors[Hash(uvec3(h, 26u, 1u)) % 4u];
        // Let down part or all of the way; slats 5 cm apart, open or shut.
        float down = mix(0.25, 1.0, Roll(h, 27u)) * height;
        if (downMeters > down) return downMeters < down + 0.04 ? vec4(color * 0.6, 1.0) : vec4(0.0);
        float gap = Roll(h, 28u) < 0.5 ? 0.0 : mix(0.15, 0.55, Roll(h, 29u));
        float slat = fract(downMeters / 0.05);
        if (slat < gap) return vec4(0.0);
        return vec4(color * (0.8 + 0.25 * (slat - gap) / (1.0 - gap)), 1.0);
    }
    pick -= kBlinds[type];
    if (pick < kShade[type]) {
        vec3 color = kBlindColors[Hash(uvec3(h, 30u, 1u)) % 4u] * 0.95;
        float down = mix(0.15, 0.9, Roll(h, 31u)) * height;
        if (downMeters > down) return vec4(0.0);
        return vec4(color * (downMeters > down - 0.05 ? 0.7 : 1.0), 1.0);
    }
    return vec4(0.0);
}

// A screen colour in linear light (the sRGB curve, as NEE's SrgbToLinear).
vec3 ToLinear(vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(pow((c + 0.055) / 1.055, vec3(2.4)), c / 12.92, lessThanEqual(c, vec3(0.04045)));
}

// As the game's LinearColor: a light brighter than 1 keeps its strength.
vec3 LightToLinear(vec3 c) {
    float strongest = max(max(c.r, c.g), c.b);
    return strongest > 1.0 ? ToLinear(c / strongest) * strongest : ToLinear(c);
}

void Write(vec3 diffuse, vec3 emissive, float roughness) {
    fColor0 = Position;
    fColor1 = vec4(ToLinear(diffuse), 1.0);
    fColor2 = vec4(normalize(fN), 1.0);
    fColor3 = vec4(0.0, roughness, 0.0, 1.0);
    fColor4 = vec4(LightToLinear(emissive) * exposureScale, 1.0);
}

// Too rough for the screen-space reflections, in which columns before big
// glass break up.
const float kHallRoughness = 0.7;
const float kHallLight = 2.1;
// What light each hall has: City Hall, mall, cinema, theater.
const vec3 kHallLights[4] = vec3[](vec3(0.54, 0.48, 0.38), vec3(0.48, 0.47, 0.44), vec3(0.54, 0.46, 0.54),
                                   vec3(0.56, 0.47, 0.34));

// Where in the hall's picture a point 'x' from its middle is, as seen from
// outside: across its bay, and the bay's column - the middle one, or one
// beside it, mirrored right of the middle. 'right' is 1 where x grows to the
// viewer's right, else -1.
vec2 HallAt(float x, float right) {
    float bays = hall.z / room.z;
    float s = clamp((x / hall.z + 0.5) * bays, 0.0, bays - 1e-3);
    s = right > 0.0 ? s : bays - 1e-3 - s;
    float middle = floor(bays * 0.5 + 0.01);
    float bay = floor(s);
    return vec2(bay > middle ? 1.0 - fract(s) : fract(s), bay == middle ? 0.0 : 1.0);
}

// REQ-319
// A tall hall: one box behind all of its panes, with a layer standing near the
// glass (the spare face) and one half way in (the furniture's).
void TallHall(vec3 d, float dAcross, float across, float toward, float right) {
    float depth = room.y;
    float x = across + hall.x;
    float y = localPos.y + hall.y;
    float toBack = depth / toward;
    float toSide = dAcross == 0.0 ? 1e9 : max((sign(dAcross) * hall.z * 0.5 - x) / dAcross, 0.0);
    float toFlat = d.y > 0.0 ? (hall.w - y) / d.y : d.y < 0.0 ? -y / d.y : 1e9;
    float hit = max(min(toBack, min(toSide, toFlat)), 0.0);
    float lod = log2(max(length(dFdx(localPos)), length(dFdy(localPos))) * atlas.z / min(room.z, hall.w) + 1e-6);
    vec2 at = HallAt(x + dAcross * hit, right);
    float inward = hit * toward / depth;
    float v = (y + d.y * hit) / hall.w;
    vec4 color = hit == toBack ? Face(0, vec2(at.x, v), int(at.y), lod)
               : hit == toSide ? Face(dAcross * right < 0.0 ? 1 : 2, vec2(inward, v), 0, lod)
                               : Face(d.y < 0.0 ? 3 : 4, vec2(at.x, inward), int(at.y), lod);
    for (int layer = 0; layer < 2; ++layer) {
        float to = (layer == 0 ? 0.18 : atlas.w) * depth / toward;
        float up = (y + d.y * to) / hall.w;
        if (to < hit && up > 0.0 && up < 1.0) {
            vec2 here = HallAt(x + dAcross * to, right);
            vec4 stands = Face(layer == 0 ? kGlazing : 5, vec2(here.x, up), int(here.y), lod);
            if (stands.a > 0.5) {
                color = stands;
                break;
            }
        }
    }
    float strength = dot(emissiveColor, vec3(0.3, 0.5, 0.2)) / kLightLuminance;
    float fresnel = 0.04 + 0.96 * pow(1.0 - toward, 5.0);
    vec3 emissive = color.rgb * kHallLights[int(room.x + 0.5)] * strength * kHallLight;
    Write(mix(color.rgb * kDaylight, kGlass * 0.25, fresnel), emissive * (1.0 - fresnel), kHallRoughness);
}

void main() {
    // The pane's thin axis is whichever of x and z it is thinner along.
    bool thinX = paneSize.x < paneSize.z;
    float facing = thinX ? localNormal.x : localNormal.z;
    if (abs(facing) < 0.5) {
        Write(kFrame, vec3(0.0), 0.5);
        return;
    }
    bool tall = hall.z > 0.0;
    bool strip = pane.x > 0.5;
    float meter = max(pane.y, 1e-6);
    // Panorama glass seen from inside the building is clear: it is what a
    // ray through a corner's glazing meets on the other wall.
    if ((strip || tall) && (thinX ? localEye.x : localEye.z) * outward.x < 0.0) {
        discard;
    }
    int type = int(room.x + 0.5);
    vec3 d = normalize(localPos - localEye);
    float dThin = thinX ? d.x : d.z;
    float dAcross = thinX ? d.z : d.x;
    float across = thinX ? localPos.z : localPos.x;
    float paneWidth = thinX ? paneSize.z : paneSize.x;
    float side = dThin >= 0.0 ? 1.0 : -1.0;
    float toward = max(abs(dThin), 1e-4);
    if (tall) {
        TallHall(d, dAcross, across, toward, thinX ? side : -side);
        return;
    }
    // Along the facade in the world, the same axis and origin for every pane
    // of a wall, and which wall and storey it is.
    vec3 alongAxis = thinX ? axisZ : axisX;
    vec3 outAxis = thinX ? axisX : axisZ;
    float along = dot(paneCenter, alongAxis);
    uint wall = uint(int(floor(dot(paneCenter, outAxis) * 2.0 / meter + kDiceNudge)) + 100000);
    uint storey = uint(int(floor(paneCenter.y * 2.0 / meter + kDiceNudge)) + 100000);

    // The room: as deep as room.y (a hall deeper), at least room.z wide, its
    // floor a sill below the pane (or at its foot for tall glass) and its
    // ceiling a storey over the floor.
    float depth = strip ? room.y * 1.6 : room.y;
    float width = strip ? 1e9 : max(paneWidth, room.z);
    float height = paneSize.y;
    float floorY = height > room.w * 2.4 ? -0.05 * room.w : -room.w;
    float ceilingY = floorY + max(room.w * 3.4, height - floorY + room.w * 0.4);

    float toBack = depth / toward;
    // A hall has no side walls but the glazing where it meets a corner.
    bool cornerLow = strip && pane.z > 0.5;
    bool cornerHigh = strip && pane.w > 0.5;
    float toSide = strip ? (cornerHigh && dAcross > 0.0 ? (paneWidth * 0.5 - across) / dAcross
                           : cornerLow && dAcross < 0.0 ? (-paneWidth * 0.5 - across) / dAcross : 1e9)
                 : dAcross > 0.0 ? (width * 0.5 - across) / dAcross
                 : dAcross < 0.0 ? (-width * 0.5 - across) / dAcross : 1e9;
    float toFlat = d.y > 0.0 ? (ceilingY - localPos.y) / d.y
                 : d.y < 0.0 ? (floorY - localPos.y) / d.y : 1e9;
    float hit = max(min(toBack, min(toSide, toFlat)), 0.0);

    // The window's own dice: its room's variant, mirroring, brightness, light
    // and what hangs at its glass. A hall's bays roll their own variants.
    uint h = strip ? Hash(uvec3(uint(int(floor(along / meter * 2.0 + kDiceNudge)) + 100000), storey, wall))
                  : Hash(uvec3(ivec3(floor(paneCenter * 3.0 / meter + kDiceNudge)) + 100000));
    float lod = log2(max(length(dFdx(localPos)), length(dFdy(localPos))) * atlas.z / room.z + 1e-6);

    // Where a ray at distance 'at' is across the room: in a room, from 0 to 1
    // between its walls as seen from the camera's side (mirrored by the dice);
    // in a hall, along the facade in bays, each its own variant.
    float view = side * (((h >> 8u) & 1u) == 1u ? -1.0 : 1.0);
    int variant = int(h % uint(atlas.x));
    float hereAcross = across + dAcross * hit;
    float hereY = localPos.y + d.y * hit;
    float inward = hit * toward / depth;
    float v = (hereY - floorY) / (ceilingY - floorY);
    float u;
    if (strip) {
        // Facing the camera, increasing to its right: the pane's across
        // coordinate runs along alongAxis, seen from the outside when side < 0.
        float x = (along + hereAcross) / room.z;
        uint bay = Hash(uvec3(uint(int(floor(x)) + 100000), storey, wall));
        variant = int(bay % uint(atlas.x));
        u = fract(x);
        u = side > 0.0 ? u : 1.0 - u;
    } else {
        u = (hereAcross * view) / width + 0.5;
    }
    vec4 color;
    // Clear glass at a corner: the city shows through unless something stands
    // or hangs in front of it.
    bool clear = false;
    if (hit == toBack) {
        color = Face(0, vec2(u, v), variant, lod);
    } else if (hit == toSide && strip) {
        // The corner's glazing: clear glass shows the city behind it.
        color = Face(kGlazing, vec2(inward, v), variant, lod);
        clear = color.a < 0.5;
    } else if (hit == toSide) {
        bool left = (dAcross * view) < 0.0;
        color = Face(left ? 1 : 2, vec2(inward, v), variant, lod);
    } else if (d.y < 0.0) {
        color = Face(3, vec2(u, inward), variant, lod);
    } else {
        color = Face(4, vec2(u, inward), variant, lod);
    }
    // The furniture, standing at atlas.w of the depth, where it is solid.
    float toFurniture = atlas.w * depth / toward;
    if (toFurniture < hit) {
        float fAcross = across + dAcross * toFurniture;
        float fY = localPos.y + d.y * toFurniture;
        float fu;
        int fVariant = variant;
        if (strip) {
            float x = (along + fAcross) / room.z;
            fVariant = int(Hash(uvec3(uint(int(floor(x)) + 100000), storey, wall)) % uint(atlas.x));
            fu = side > 0.0 ? fract(x) : 1.0 - fract(x);
        } else {
            fu = (fAcross * view) / width + 0.5;
        }
        vec2 fUV = vec2(fu, (fY - floorY) / (ceilingY - floorY));
        if (all(greaterThanEqual(fUV, vec2(0.0))) && all(lessThanEqual(fUV, vec2(1.0)))) {
            vec4 furniture = Face(5, fUV, fVariant, lod);
            if (furniture.a > 0.5) {
                color = furniture;
                clear = false;
            }
        }
    }
    // Rooms differ a little in how bright they are, lights in colour.
    // A hall has one light all along a storey of the wall.
    uint lamp = strip ? Hash(uvec3(storey, wall, 3u)) : h;
    float strength = dot(emissiveColor, vec3(0.3, 0.5, 0.2)) / kLightLuminance;
    vec3 light = LightColor(lamp, type) * strength;
    vec3 roomColor = color.rgb * (0.8 + 0.4 * Roll(lamp, 12u));
    float fresnel = 0.04 + 0.96 * pow(1.0 - toward, 5.0);
    vec3 diffuse = roomColor * kDaylight;
    vec3 emissive = roomColor * light * kRoomLight;

    // At the glass: curtains, blinds or a shade, lit through from behind.
    float s = across / paneWidth + 0.5;
    vec4 hanging = Hanging(Hash(uvec3(h, 40u, 1u)), type, s, (across + paneWidth * 0.5) / meter,
                           (height - localPos.y) / meter, height / meter);
    if (hanging.a > 0.5) {
        diffuse = hanging.rgb * 0.8;
        emissive = hanging.rgb * light * kRoomLight * 0.45;
    } else if (clear) {
        discard;
    }
    diffuse = mix(diffuse, kGlass * 0.25, fresnel);
    emissive *= 1.0 - fresnel;
    // Glass is smooth: the sun and lamps show in it as sharp highlights.
    Write(diffuse, emissive, 0.08);
}
