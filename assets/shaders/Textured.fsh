#version 460 core
// A surface with a scanned PBR texture set (assets/textures/pbr): base colour,
// a GL normal map and the packed occlusion-roughness-metal map, projected from
// the three axes of the mesh's scaled frame (triplanar), `tiling` times per
// world unit. The look's colour stays the surface's colour: the texture is
// divided by its own mean (its smallest mip), so it only adds grain. The same
// for roughness, around the finish's. Writes the G-buffer as DSGeometryPass.fsh.

in vec4 Position;
in vec3 localPos;
in vec3 localNormal;
flat in mat3 normalMatrix;

uniform sampler2D colTexSampler;         // 0: base colour, sRGB
uniform sampler2D normTexSampler;        // 1: normal map (GL)
uniform sampler2D metalRoughTexSampler;  // 2: occlusion .r, roughness .g, metal .b
uniform vec4 baseColorFactor = vec4(1.0);
uniform vec4 metallicRoughnessFactor = vec4(0.0, 0.5, 0.0, 0.0);
uniform vec3 emissiveColor;
uniform float exposureScale;
// x: texture repeats per world unit; y: how much of the texture's own hue
// shows (0: its lightness alone, as grain under the surface's colour);
// z: 1 outdoors, where rain wets it, 0 indoors; w: 1 turns the texture a
// quarter, so that a grain along the width runs up instead (REQ-360).
uniform vec4 tiling = vec4(1.0);
// How wet the city is from rain, 0 dry to 1 soaked (MaterialPalette).
uniform float wetness = 0.0;

layout(location = 0) out vec4 fColor0;
layout(location = 1) out vec4 fColor1;
layout(location = 2) out vec4 fColor2;
layout(location = 3) out vec4 fColor3;
layout(location = 4) out vec4 fColor4;

const float kMeanLod = 16.0;  // past the 1x1 mip of any texture we load

void main() {
    vec3 n = normalize(localNormal);
    // The projection follows the face, not the mesh's smoothed normals: on a
    // thin box those lean sideways over a whole face and would smear it.
    vec3 face = normalize(cross(dFdx(localPos), dFdy(localPos)));
    vec3 weights = pow(abs(face), vec3(8.0));
    weights /= max(weights.x + weights.y + weights.z, 1e-5);
    vec3 p = localPos * tiling.x;
    bool turned = tiling.w > 0.5;
    vec2 uvX = turned ? p.yz : p.zy;
    vec2 uvY = turned ? p.zx : p.xz;
    vec2 uvZ = turned ? p.yx : p.xy;

    vec3 color = texture(colTexSampler, uvX).rgb * weights.x + texture(colTexSampler, uvY).rgb * weights.y +
                 texture(colTexSampler, uvZ).rgb * weights.z;
    vec3 arm = texture(metalRoughTexSampler, uvX).rgb * weights.x +
               texture(metalRoughTexSampler, uvY).rgb * weights.y +
               texture(metalRoughTexSampler, uvZ).rgb * weights.z;
    vec3 meanColor = textureLod(colTexSampler, vec2(0.5), kMeanLod).rgb;
    vec3 meanArm = textureLod(metalRoughTexSampler, vec2(0.5), kMeanLod).rgb;

    // Whiteout blend of the three tangent-space normals (Golus), in the
    // scaled frame, then into the world.
    vec3 tX = texture(normTexSampler, uvX).xyz * 2.0 - 1.0;
    vec3 tY = texture(normTexSampler, uvY).xyz * 2.0 - 1.0;
    vec3 tZ = texture(normTexSampler, uvZ).xyz * 2.0 - 1.0;
    if (turned) {
        tX = tX.yxz;
        tY = tY.yxz;
        tZ = tZ.yxz;
    }
    tX = vec3(tX.xy + n.zy, abs(tX.z) * n.x);
    tY = vec3(tY.xy + n.xz, abs(tY.z) * n.y);
    tZ = vec3(tZ.xy + n.xy, abs(tZ.z) * n.z);
    vec3 bumped = normalize(tX.zyx * weights.x + tY.xzy * weights.y + tZ.xyz * weights.z);
    vec3 normal = normalize(normalMatrix * bumped);

    vec3 tint = color / max(meanColor, vec3(0.02));
    float lightness = dot(color, vec3(0.2126, 0.7152, 0.0722)) /
                      max(dot(meanColor, vec3(0.2126, 0.7152, 0.0722)), 0.02);
    vec3 grain = mix(vec3(lightness), tint, tiling.y);
    vec3 base = clamp(baseColorFactor.rgb * grain, 0.0, 1.0);
    float roughness = clamp(metallicRoughnessFactor.y * arm.g / max(meanArm.g, 0.02), 0.045, 1.0);
    float metallic = clamp(metallicRoughnessFactor.x * arm.b / max(meanArm.b, 0.5), 0.0, 1.0);

    // Rain (MaterialPalette::SetWetness): water soaks in and darkens - a
    // third on what faces the sky, a quarter of that on walls, less rain
    // landing on them head-on - and a water film turns every outdoor face
    // glossy, rain driving onto walls too. The film drops a wet wall under
    // the screen-space reflections' gate (kMirrorWhole in app/Finish.hpp)
    // and mirrors the city; a drizzle stays near matte. Indoors stays dry.
    // REQ-203
    // REQ-205
    float sky = smoothstep(0.3, 0.9, normal.y);
    float wet = wetness * tiling.z * mix(0.25, 1.0, sky);
    // A drizzle mirrors nothing, a usual rain about half, a heavy one all.
    float film = pow(clamp(wetness * tiling.z / 0.62, 0.0, 1.0), 0.8);
    base *= 1.0 - 0.35 * wet * (1.0 - metallic);
    roughness = mix(roughness, min(roughness, 0.2), film);

    fColor0 = Position;
    fColor1 = vec4(base, arm.r);
    fColor2 = vec4(normal, 1.0);
    fColor3 = vec4(metallic, roughness, 0.0, 1.0);
    fColor4 = vec4(emissiveColor * exposureScale, 1.0);
}
