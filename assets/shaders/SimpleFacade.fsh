#version 460 core
// REQ-285
// A wall of a simple building: a tile repeated over the wall's window cells
// (specs/005-building-lod/contracts/facade-tiles.md), its colours averaged as a
// picture's are, and in each pane the light the window map gives it. Which pane
// a pixel shows is read without averaging, so a window smaller than a pixel is
// lit or dark as a real one is, and a far wall shows points of light. Writes
// the G-buffer as DSGeometryPass.fsh does.

in vec3 fN;
in vec4 Position;
in vec2 cell;
flat in vec4 wall;  // tile, first cell in the window map, cells across, cells up

uniform sampler2DArray gSampler5;   // the wall's colour; rooms by daylight
uniform sampler2DArray gSampler6;   // normal right and up, metallic, roughness
uniform sampler2DArray gSampler7;   // the lit rooms times .a, the share of glass
uniform usampler2DArray gSampler8;  // the pane's number in its cell plus one
uniform usampler2D gSampler9;       // the window map: a cell a texel, a pane a byte
uniform vec3 emissiveColor;         // .x: the glow of the city's windows
uniform vec3 cameraPosition;
uniform float exposureScale;
// x: 1 writes the pane's light alone, to compare windows.
uniform vec4 compare = vec4(0.0);

layout(location = 0) out vec4 fColor0;
layout(location = 1) out vec4 fColor1;
layout(location = 2) out vec4 fColor2;
layout(location = 3) out vec4 fColor3;
layout(location = 4) out vec4 fColor4;

const float kTileCells = 4.0;
// InteriorWindow.fsh's.
const float kRoomLight = 2.2;
const vec3 kLights[6] = vec3[](vec3(0.6, 0.22, 0.5), vec3(0.25, 0.4, 0.62), vec3(0.55, 0.42, 0.25),
                               vec3(0.5, 0.48, 0.42), vec3(0.38, 0.47, 0.56), vec3(0.42, 0.27, 0.13));
const uint kSteps = 42u;

// A pane's byte: 0 dark, else its light's colour and 0.8 to 1.2 of brightness.
vec3 LightOf(uint pane) {
    if (pane == 0u) {
        return vec3(0.0);
    }
    uint code = pane - 1u;
    return kLights[code / kSteps] * (0.8 + 0.4 * float(code % kSteps) / float(kSteps - 1u));
}

// The sRGB curve, going on past 1.
vec3 ToLinear(vec3 c) {
    return mix(pow((c + 0.055) / 1.055, vec3(2.4)), c / 12.92, lessThanEqual(c, vec3(0.04045)));
}

void main() {
    ivec2 here = clamp(ivec2(floor(cell)), ivec2(0), ivec2(wall.zw) - 1);
    int first = int(wall.y);
    // Walls start at different places of their tile.
    vec3 at = vec3((cell + vec2(first % 4, (first / 4) % 4)) / kTileCells, wall.x);
    vec3 normal = normalize(fN);
    vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), normal));

    vec3 base = texture(gSampler5, at).rgb;
    vec4 surface = texture(gSampler6, at);
    vec4 room = texture(gSampler7, at);
    ivec2 size = textureSize(gSampler8, 0).xy;
    uint pane = texelFetch(gSampler8, ivec3(ivec2(fract(at.xy) * vec2(size)), int(wall.x)), 0).r;

    vec3 light = vec3(0.0);
    float roughness = surface.a;
    float metallic = surface.b;
    if (pane > 0u) {
        int place = first + here.y * int(wall.z) + here.x;
        int across = textureSize(gSampler9, 0).x;
        light = LightOf(texelFetch(gSampler9, ivec2(place % across, place / across), 0)[pane - 1u]);
        roughness = 0.08;
        metallic = compare.x > 0.5 ? 1.0 : 0.0;
    } else {
        vec2 bent = surface.rg * 2.0 - 1.0;
        normal = normalize(right * bent.x + vec3(0.0, bent.y, 0.0) +
                           normal * sqrt(max(1.0 - dot(bent, bent), 0.01)));
    }

    vec3 emissive = vec3(0.0);
    if (compare.x > 0.5) {
        emissive = light;
    } else if (pane > 0u) {
        float toward = max(dot(normalize(cameraPosition - Position.xyz), normal), 1e-4);
        float fresnel = 0.04 + 0.96 * pow(1.0 - toward, 5.0);
        // The game multiplies screen colours and turns the product into linear
        // light; the product of the linear colours is nearly the same.
        emissive = room.rgb / max(room.a, 0.05) *
                   ToLinear(light * emissiveColor.x * kRoomLight * (1.0 - fresnel));
        // A light brighter than 1 keeps its strength (LightToLinear).
        float strongest = max(max(emissive.r, emissive.g), emissive.b);
        if (strongest > 1.0) {
            emissive *= pow(strongest, 1.0 / 2.4 - 1.0);
        }
        emissive *= exposureScale;
    }
    fColor0 = Position;
    fColor1 = vec4(base, 1.0);
    fColor2 = vec4(normal, 1.0);
    fColor3 = vec4(metallic, roughness, 0.0, 1.0);
    fColor4 = vec4(emissive, 1.0);
}
