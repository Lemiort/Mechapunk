#version 460 core

// A plain surface (MaterialPalette): NEE's DSGeometryPass.fsh, wet in the rain.

in vec3 fN;
in vec2 UV;
in vec4 Position;
in vec3 Tangent;
in float BitangentSign;

uniform sampler2D colTexSampler;         // 0: base colour, sRGB
uniform sampler2D normTexSampler;        // 1: normal map
uniform sampler2D metalRoughTexSampler;  // 2: roughness .g, metal .b
uniform sampler2D occlusionTexSampler;   // 4: occlusion .r
uniform sampler2D emissiveTexSampler;

uniform vec4 baseColorFactor = vec4(1.0);
uniform vec4 metallicRoughnessFactor = vec4(0.0, 0.5, 0.0, 0.0);
uniform vec3 emissiveColor;
uniform float exposureScale;
// x: 1 outdoors, where rain wets it, 0 indoors.
uniform vec4 shelter = vec4(1.0);
// How wet the city is from rain, 0 dry to 1 soaked (MaterialPalette).
uniform float wetness = 0.0;

layout(location = 0) out vec4 fColor0;
layout(location = 1) out vec4 fColor1;
layout(location = 2) out vec4 fColor2;
layout(location = 3) out vec4 fColor3;
layout(location = 4) out vec4 fColor4;

vec3 CalcBumpedNormal() {
    vec3 normal = normalize(fN);
    vec3 tangent = Tangent - dot(Tangent, normal) * normal;
    if (dot(tangent, tangent) < 1e-12) {
        return normal;
    }
    vec3 t = normalize(tangent);
    vec3 b = cross(normal, t) * BitangentSign;
    vec3 bump = 2.0 * texture(normTexSampler, UV).xyz - vec3(1.0);
    return normalize(mat3(t, b, normal) * bump);
}

void main() {
    vec3 normal = CalcBumpedNormal();
    vec3 base = texture(colTexSampler, UV).rgb * baseColorFactor.rgb;
    vec4 metalRough = texture(metalRoughTexSampler, UV);
    float metallic = clamp(metalRough.b * metallicRoughnessFactor.x, 0.0, 1.0);
    float roughness = clamp(metalRough.g * metallicRoughnessFactor.y, 0.0, 1.0);

    // Rain (MaterialPalette::SetWetness): water soaks in and darkens - a
    // third on what faces the sky, a quarter of that on walls, less rain
    // landing on them head-on - and a water film turns every outdoor face
    // glossy, rain driving onto walls too. The film drops a wet wall under
    // the screen-space reflections' gate (kMirrorWhole in app/Finish.hpp)
    // and mirrors the city; a drizzle stays near matte. Indoors stays dry.
    // REQ-203
    // REQ-205
    float sky = smoothstep(0.3, 0.9, normal.y);
    float wet = wetness * shelter.x * mix(0.25, 1.0, sky);
    // A drizzle mirrors nothing, a usual rain about half, a heavy one all.
    float film = pow(clamp(wetness * shelter.x / 0.62, 0.0, 1.0), 0.8);
    base *= 1.0 - 0.35 * wet * (1.0 - metallic);
    roughness = mix(roughness, min(roughness, 0.2), film);

    fColor0 = Position;
    fColor1 = vec4(base, texture(occlusionTexSampler, UV).r);
    fColor2 = vec4(normal, 1.0);
    fColor3 = vec4(metallic, roughness, 0.0, 1.0);
    fColor4 = vec4(texture(emissiveTexSampler, UV).rgb * emissiveColor * exposureScale, 1.0);
}
