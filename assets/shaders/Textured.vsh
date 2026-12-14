#version 460 core
// A surface with a scanned texture set (Textured.fsh): DSGeometryPass.vsh, and
// the point and normal in the mesh's own axes scaled to its size (world units),
// so the textures are projected on it at their real size whatever the box is
// stretched to, and stay on it as it moves.

uniform mat4 gWorld;
uniform mat4 gVC;
uniform mat4 mRotate;
in mat4 instanceWorld;
in mat4 instanceRotation;
uniform bool instanced;
// The mesh's turn alone, its axes without their scale: takes a normal of the
// scaled frame into the world.

in vec3 s_vPosition;
in vec4 s_vNormal;
in vec2 s_vUV;
in vec3 s_vTangent;

out vec4 Position;
out vec3 localPos;
out vec3 localNormal;
flat out mat3 normalMatrix;

void main() {
    mat4 world = instanced ? instanceWorld : gWorld;
    mat4 rotation = instanced ? instanceRotation : mRotate;
    gl_Position = gVC * world * vec4(s_vPosition, 1.0);
    Position = world * vec4(s_vPosition, 1.0);
    vec3 scale = vec3(length(world[0].xyz), length(world[1].xyz), length(world[2].xyz));
    localPos = s_vPosition * scale;
    // A normal in the scaled frame: the mesh's normal divided by the scale.
    localNormal = s_vNormal.xyz / max(scale, vec3(1e-6));
    // A flattened mesh has no axes to take: its normal matrix instead. (The
    // pass draws batches only with a shader that reads instanceRotation.)
    bool flattened = min(scale.x, min(scale.y, scale.z)) < 1e-6;
    normalMatrix = flattened ? mat3(rotation)
                        : mat3(world[0].xyz / scale.x, world[1].xyz / scale.y, world[2].xyz / scale.z);
}
