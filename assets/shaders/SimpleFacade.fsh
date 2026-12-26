#version 460 core
// REQ-285
// A wall of a simple building: a tile repeated over the wall's window cells
// (specs/005-building-lod/contracts/facade-tiles.md), its colours averaged as a
// picture's are. Where the tile shows a pane, the room behind it is drawn as
// InteriorWindow.fsh draws it, from the same dice, which the window map holds:
// the same curtains, furniture and light, as bright as on the real building.
// Which pane a pixel shows is read without averaging, so a window smaller than
// a pixel is lit or dark as a real one is, and a far wall shows points of
// light. Writes the G-buffer as DSGeometryPass.fsh does.

in vec3 fN;
in vec4 Position;
in vec2 cell;
// tile + 1024 * way + 4096 * room, first cell in the maps, cells across and cells up, each
// + 4096 * a cell's size that way in centimetres
flat in vec4 wall;

uniform sampler2D gSampler5;         // the room atlas
uniform sampler2DArray gSampler6;    // the wall's colour
uniform sampler2DArray gSampler7;    // normal right and up, metallic, roughness
uniform usampler2DArray gSampler8;   // which pane, and where in it (PaneHere)
uniform usampler2D gSampler9;        // a cell a texel, a pane a byte: its light
uniform usampler2D gSampler10;       // four texels a cell, one a pane: its dice
uniform vec3 emissiveColor;          // .x: the glow of the city's windows
uniform vec3 cameraPosition;
uniform float exposureScale;
uniform vec4 atlas;                  // InteriorWindow.fsh's
// x: 1 writes the pane's light alone, to compare windows.
uniform vec4 compare = vec4(0.0);

layout(location = 0) out vec4 fColor0;
layout(location = 1) out vec4 fColor1;
layout(location = 2) out vec4 fColor2;
layout(location = 3) out vec4 fColor3;
layout(location = 4) out vec4 fColor4;

const float kTileCells = 4.0;
const float kMeter = 0.05;  // World units.
const uint kSteps = 42u;
// InteriorWindows.hpp's room, in metres: type, depth, least width, sill.
vec4 room = vec4(0.0, 4.0, 3.5, 0.9);

// InteriorWindow.fsh's functions

// A pane's byte, for the comparison: 0 dark, else its light's colour and
// 0.8 to 1.2 of brightness.
vec3 LightOf(uint pane) {
    const vec3 kLights[6] = vec3[](vec3(0.6, 0.22, 0.5), vec3(0.25, 0.4, 0.62), vec3(0.55, 0.42, 0.25),
                                   vec3(0.5, 0.48, 0.42), vec3(0.38, 0.47, 0.56), vec3(0.42, 0.27, 0.13));
    if (pane == 0u) {
        return vec3(0.0);
    }
    uint code = pane - 1u;
    return kLights[code / kSteps] * (0.8 + 0.4 * float(code % kSteps) / float(kSteps - 1u));
}

// What InteriorWindow.fsh's main does, in metres: how the pane looks by day
// and what light comes out of it, both as they show on screen.
// 'off' is how far the point is from the middle of the tile's texel, 'lod' the
// atlas's level.
void Room(uvec4 here, vec2 off, float lod, uvec2 dice, bool lit, vec3 normal, vec3 right, out vec3 diffuse, out vec3 emissive) {
    int way = (int(wall.x) / 1024) % 4;
    // The pane's own axis along the wall against 'right', and its side.
    float turn = way == 0 || way == 3 ? 1.0 : -1.0;
    float side = way == 0 || way == 2 ? -1.0 : 1.0;
    bool hall = (here.r & 256u) != 0u;
    int type = int(wall.x) / 4096;
    room.x = float(type);
    float paneWidth = float(here.a >> 8u) / 8.0;
    float height = float(here.a & 255u) / 32.0;
    float across = clamp((float(here.g) / 65535.0 - 0.5) * paneWidth + off.x, -0.5 * paneWidth, 0.5 * paneWidth) * turn;
    float y = clamp(float(here.b) / 65535.0 * height + off.y, 0.0, height);
    vec3 d = normalize(Position.xyz - cameraPosition);
    float dAcross = dot(d, right) * turn;
    float toward = max(-dot(d, normal), 1e-4);

    float depth = hall ? room.y * 1.6 : room.y;
    float width = hall ? 1e9 : max(paneWidth, room.z);
    float floorY = height > room.w * 2.4 ? -0.05 * room.w : -room.w;
    float ceilingY = floorY + max(room.w * 3.4, height - floorY + room.w * 0.4);
    float toBack = depth / toward;
    float toSide = hall || dAcross == 0.0 ? 1e9 : (sign(dAcross) * width * 0.5 - across) / dAcross;
    float toFlat = d.y > 0.0 ? (ceilingY - y) / d.y : d.y < 0.0 ? (floorY - y) / d.y : 1e9;
    float hit = max(min(toBack, min(toSide, toFlat)), 0.0);

    uint h = dice.x;
    uint storey = (dice.y >> 20u) + 99000u;
    uint face = dice.y & 0xFFFFFu;
    float view = side * (((h >> 8u) & 1u) == 1u ? -1.0 : 1.0);
    float along = dot(Position.xyz, right) * turn / kMeter;  // Of this point, not of the pane.
    float inward = hit * toward / depth;
    float v = (y + d.y * hit - floorY) / (ceilingY - floorY);
    int variant = int(h % uint(atlas.x));
    float u = ((across + dAcross * hit) * view) / width + 0.5;
    if (hall) {
        float x = (along + dAcross * hit) / room.z;
        variant = int(Hash(uvec3(uint(int(floor(x)) + 100000), storey, face)) % uint(atlas.x));
        u = side > 0.0 ? fract(x) : 1.0 - fract(x);
    }
    vec4 color;
    if (hit == toBack) {
        color = Face(0, vec2(u, v), variant, lod);
    } else if (hit == toSide) {
        color = Face(dAcross * view < 0.0 ? 1 : 2, vec2(inward, v), variant, lod);
    } else {
        color = Face(d.y < 0.0 ? 3 : 4, vec2(u, inward), variant, lod);
    }
    float toFurniture = atlas.w * depth / toward;
    if (toFurniture < hit) {
        int stands = variant;
        float fu = ((across + dAcross * toFurniture) * view) / width + 0.5;
        if (hall) {
            float x = (along + dAcross * toFurniture) / room.z;
            stands = int(Hash(uvec3(uint(int(floor(x)) + 100000), storey, face)) % uint(atlas.x));
            fu = side > 0.0 ? fract(x) : 1.0 - fract(x);
        }
        vec2 at = vec2(fu, (y + d.y * toFurniture - floorY) / (ceilingY - floorY));
        if (all(greaterThanEqual(at, vec2(0.0))) && all(lessThanEqual(at, vec2(1.0)))) {
            vec4 furniture = Face(5, at, stands, lod);
            color = furniture.a > 0.5 ? furniture : color;
        }
    }
    uint lamp = hall ? Hash(uvec3(storey, face, 3u)) : h;
    vec3 light = lit ? LightColor(lamp, type) * emissiveColor.x : vec3(0.0);
    vec3 roomColor = color.rgb * (0.8 + 0.4 * Roll(lamp, 12u));
    float fresnel = 0.04 + 0.96 * pow(1.0 - toward, 5.0);
    diffuse = roomColor * kDaylight;
    emissive = roomColor * light * kRoomLight;
    vec4 hanging = Hanging(Hash(uvec3(h, 40u, 1u)), type, across / paneWidth + 0.5, across + paneWidth * 0.5, height - y, height);
    if (hanging.a > 0.5) {
        diffuse = hanging.rgb * 0.8;
        emissive = hanging.rgb * light * kRoomLight * 0.45;
    }
    diffuse = mix(diffuse, kGlass * 0.25, fresnel);
    emissive *= 1.0 - fresnel;
}

void main() {
    ivec2 cells = ivec2(wall.zw) % 4096;
    ivec2 here = clamp(ivec2(floor(cell)), ivec2(0), cells - 1);
    int first = int(wall.y);
    // Walls start at different places of their tile.
    int tile = int(wall.x) % 1024;
    vec3 at = vec3((cell + vec2(first % 4, (first / 4) % 4)) / kTileCells, tile);
    vec3 normal = normalize(fN);
    vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), normal));

    vec3 base = texture(gSampler6, at).rgb;
    vec4 surface = texture(gSampler7, at);
    ivec2 size = textureSize(gSampler8, 0).xy;
    uvec4 spot = texelFetch(gSampler8, ivec3(ivec2(fract(at.xy) * vec2(size)), tile), 0);
    uint pane = spot.r & 15u;
    vec2 off = (fract(fract(at.xy) * vec2(size)) - 0.5) * kTileCells / vec2(size) * vec2(ivec2(wall.zw) / 4096) * 0.01;
    float lod = log2(max(length(dFdx(Position.xyz)), length(dFdy(Position.xyz))) / kMeter * atlas.z / room.z + 1e-6);

    vec3 emissive = vec3(0.0);
    float roughness = surface.a;
    float metallic = surface.b;
    if (pane > 0u) {
        int place = first + here.y * cells.x + here.x;
        int across = textureSize(gSampler9, 0).x;
        ivec2 texel = ivec2(place % across, place / across);
        uint light = texelFetch(gSampler9, texel, 0)[pane - 1u];
        roughness = 0.08;
        metallic = 0.0;
        if (compare.x > 0.5) {
            metallic = 1.0;
            emissive = LightOf(light);
        } else {
            uvec2 dice = texelFetch(gSampler10, ivec2(texel.x * 4 + int(pane) - 1, texel.y), 0).rg;
            vec3 diffuse;
            Room(spot, off, lod, dice, light > 0u, normal, right, diffuse, emissive);
            base = ToLinear(diffuse);
            emissive = LightToLinear(emissive) * exposureScale;
        }
    } else {
        vec2 bent = surface.rg * 2.0 - 1.0;
        normal = normalize(right * bent.x + vec3(0.0, bent.y, 0.0) +
                           normal * sqrt(max(1.0 - dot(bent, bent), 0.01)));
    }
    fColor0 = Position;
    fColor1 = vec4(base, 1.0);
    fColor2 = vec4(normal, 1.0);
    fColor3 = vec4(metallic, roughness, 0.0, 1.0);
    fColor4 = vec4(emissive, 1.0);
}
