#version 460 core
// A window pane with a room behind it (InteriorWindow.fsh): DSGeometryPass.vsh,
// and the pane's own frame for the fragment shader - the point on the pane box
// and the camera, both in the box's axes scaled to its size (world units), so
// the room can be traced as an axis-aligned box - and the pane's axes in the
// world, so a hall behind a strip of panes lines up from pane to pane.

uniform mat4 gWorld;
uniform mat4 gVC;
uniform mat4 mRotate;
in mat4 instanceWorld;
in mat4 instanceRotation;
uniform bool instanced;
uniform vec3 cameraPosition;

in vec3 s_vPosition;
in vec4 s_vNormal;
in vec2 s_vUV;
in vec3 s_vTangent;

out vec3 Tangent;
out vec2 UV;
out vec3 fN;
out vec4 Position;
out vec3 localPos;
out vec3 localNormal;
flat out vec3 localEye;
flat out vec3 paneSize;
flat out vec3 paneCenter;
flat out vec3 axisX;  // The box's x and z axes in the world, unit length.
flat out vec3 axisZ;

void main() {
    mat4 world = instanced ? instanceWorld : gWorld;
    mat4 normalMatrix = instanced ? instanceRotation : mRotate;
    gl_Position = gVC * world * vec4(s_vPosition, 1.0);
    fN = (normalMatrix * vec4(s_vNormal.xyz, 0.0)).xyz;
    UV = s_vUV;
    Position = world * vec4(s_vPosition, 1.0);
    Tangent = normalize((world * vec4(s_vTangent, 0.0)).xyz);
    // The unit box (x and z from -0.5 to 0.5, y from 0 to 1) scaled to the pane.
    paneSize = vec3(length(world[0].xyz), length(world[1].xyz), length(world[2].xyz));
    axisX = world[0].xyz / paneSize.x;
    axisZ = world[2].xyz / paneSize.z;
    paneCenter = (world * vec4(0.0, 0.5, 0.0, 1.0)).xyz;
    localPos = s_vPosition * paneSize;
    localNormal = s_vNormal.xyz;
    localEye = (inverse(world) * vec4(cameraPosition, 1.0)).xyz * paneSize;
}
