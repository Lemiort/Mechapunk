#version 460 core
// REQ-285
// A wall of a simple building (SimpleFacade.fsh). Its texture coordinates count
// window cells, from the wall's lower left corner. The tangent of the vertex is
// free, as it follows from the normal, and says which wall it is: its tile, the
// place of its first cell in the window map, and its cells across and up.

uniform mat4 gVC;

in vec3 s_vPosition;
in vec4 s_vNormal;
in vec2 s_vUV;
in vec4 s_vTangent;

#include "instancing.glsl"

out vec3 fN;
out vec4 Position;
out vec2 cell;
flat out vec4 wall;

void main() {
    Position = WorldMatrix() * vec4(s_vPosition, 1.0);
    gl_Position = gVC * Position;
    fN = (NormalMatrix() * vec4(s_vNormal.xyz, 0.0)).xyz;
    cell = s_vUV;
    wall = s_vTangent;
}
