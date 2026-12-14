#version 460 core

// Rain streaks (rain.gsh): one colour, fading with their distance.
uniform vec3 color;
uniform float opacity;

in float gFade;

out vec4 fColor;

void main()
{
    fColor = vec4(color, opacity * gFade);
}
