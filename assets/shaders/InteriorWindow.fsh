#version 460 core
// A window pane with a room behind it (interior mapping). The ray from the
// camera through the pane goes on into a box behind it - the room - on the
// side away from the camera; the face it meets (the back wall, a side wall, the
// floor or the ceiling) is read from the room atlas, and a furniture layer
// standing part way in is read before it where it is not transparent. The
// pane's thin edges are its frame. Writes the G-buffer as DSGeometryPass.fsh
// does: the room lit a little by the daylight through the pane, its own light
// (emissiveColor, a lit window) on top, and the glass's reflection by Fresnel.
// The atlas layout is InteriorWindows.hpp's.

in vec3 fN;
in vec2 UV;
in vec4 Position;
in vec3 Tangent;
in vec3 localPos;
in vec3 localNormal;
flat in vec3 localEye;
flat in vec3 paneSize;
flat in vec3 paneCenter;

uniform sampler2D specTexSampler;
uniform sampler2D gSampler4;  // The room atlas.
uniform vec3 emissiveColor;
// x: the room type's row, y: a room's depth, z: its least width, w: a sill's
// height over the room's floor - lengths in world units.
uniform vec4 room;
// x: variants (columns), y: room types (rows), z: texels of a face, w: where
// the furniture stands, as a share of the room's depth.
uniform vec4 atlas;

layout(location = 0) out vec4 fColor0;  // world position
layout(location = 1) out vec4 fColor1;  // diffuse
layout(location = 2) out vec4 fColor2;  // normal
layout(location = 3) out vec4 fColor3;  // texture coordinates
layout(location = 4) out vec4 fColor4;  // specular
layout(location = 5) out vec4 fColor5;  // emissive

const vec3 kGlass = vec3(0.6, 0.8, 0.92);
const vec3 kFrame = vec3(0.07, 0.07, 0.08);
const float kRoomLight = 2.2;
const float kDaylight = 0.55;

uint Hash(uvec3 v) {
    uint h = v.x * 2654435761u ^ v.y * 2246822519u ^ v.z * 3266489917u;
    h ^= h >> 15u;
    h *= 2246822519u;
    h ^= h >> 13u;
    return h;
}

// Face 0 to 5 of variant 'variant' of this room type at (u, v), v up.
vec4 Face(int face, vec2 uv, int variant, float lod) {
    float texels = atlas.z;
    vec2 inset = clamp(uv, vec2(1.5 / texels), vec2(1.0 - 1.5 / texels));
    float column = float(variant * 3 + face % 3) + inset.x;
    float fromTop = float(int(room.x) * 2 + face / 3) + (1.0 - inset.y);
    vec2 size = vec2(atlas.x * 3.0, atlas.y * 2.0);
    // The texture is loaded flipped: its first row is at v = 1.
    return textureLod(gSampler4, vec2(column / size.x, 1.0 - fromTop / size.y), lod);
}

void Write(vec3 diffuse, vec3 emissive, float specular) {
    fColor0 = Position;
    fColor1 = vec4(diffuse, 1.0);
    fColor2 = vec4(normalize(fN), 1.0);
    fColor3 = vec4(UV, 0.0, 1.0);
    fColor4 = vec4(texture(specTexSampler, UV).xyz * specular, 1.0);
    fColor5 = vec4(emissive, 1.0);
}

void main() {
    // The pane's thin axis is whichever of x and z it is thinner along.
    bool thinX = paneSize.x < paneSize.z;
    float facing = thinX ? localNormal.x : localNormal.z;
    if (abs(facing) < 0.5) {
        Write(kFrame, vec3(0.0), 0.3);
        return;
    }
    vec3 d = normalize(localPos - localEye);
    float dThin = thinX ? d.x : d.z;
    float dAcross = thinX ? d.z : d.x;
    float across = thinX ? localPos.z : localPos.x;
    float side = dThin >= 0.0 ? 1.0 : -1.0;
    float toward = max(abs(dThin), 1e-4);

    // The room: as deep as room.y, at least room.z wide, its floor a sill
    // below the pane (or at its foot for a shop window) and its ceiling a
    // storey over the floor.
    float depth = room.y;
    float width = max(thinX ? paneSize.z : paneSize.x, room.z);
    float height = paneSize.y;
    float floorY = height > room.w * 2.4 ? -0.05 * room.w : -room.w;
    float ceilingY = floorY + max(room.w * 3.4, height - floorY + room.w * 0.4);

    float toBack = depth / toward;
    float toSide = dAcross > 0.0 ? (width * 0.5 - across) / dAcross
                 : dAcross < 0.0 ? (-width * 0.5 - across) / dAcross : 1e9;
    float toFlat = d.y > 0.0 ? (ceilingY - localPos.y) / d.y
                 : d.y < 0.0 ? (floorY - localPos.y) / d.y : 1e9;
    float hit = max(min(toBack, min(toSide, toFlat)), 0.0);

    // Which of the room type's variants, mirrored or not, by the pane's place.
    uint h = Hash(uvec3(ivec3(floor(paneCenter * 3.0))));
    int variant = int(h % uint(atlas.x));
    float mirror = ((h >> 8u) & 1u) == 1u ? -1.0 : 1.0;
    // Across the room as seen from the camera's side, 0 at one side, 1 at the other.
    float view = side * mirror;
    float lod = log2(max(length(dFdx(localPos)), length(dFdy(localPos))) * atlas.z / width + 1e-6);

    float hereAcross = across + dAcross * hit;
    float hereY = localPos.y + d.y * hit;
    float inward = hit * toward / depth;
    float u = (hereAcross * view) / width + 0.5;
    float v = (hereY - floorY) / (ceilingY - floorY);
    vec4 color;
    if (hit == toBack) {
        color = Face(0, vec2(u, v), variant, lod);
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
        vec2 fUV = vec2((fAcross * view) / width + 0.5, (fY - floorY) / (ceilingY - floorY));
        if (all(greaterThanEqual(fUV, vec2(0.0))) && all(lessThanEqual(fUV, vec2(1.0)))) {
            vec4 furniture = Face(5, fUV, variant, lod);
            if (furniture.a > 0.5) {
                color = furniture;
            }
        }
    }
    // Rooms differ a little in how bright they are.
    vec3 roomColor = color.rgb * (0.85 + 0.3 * float((h >> 12u) & 255u) / 255.0);
    float fresnel = 0.04 + 0.96 * pow(1.0 - toward, 5.0);
    vec3 diffuse = mix(roomColor * kDaylight, kGlass * 0.25, fresnel);
    vec3 emissive = roomColor * emissiveColor * kRoomLight * (1.0 - fresnel);
    Write(diffuse, emissive, 0.3 + 0.7 * fresnel);
}
