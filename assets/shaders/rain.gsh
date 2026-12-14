#version 460 core

// Rain drops as streaks of one size on screen (Rain.cpp), whatever their
// distance: `width` and `stretch` are per unit of distance from the camera,
// so a drop by the lens is as thin as one down the street and the rain can
// fill the whole view, the camera inside it. Otherwise NEE's particle.gsh: a
// quad from the drop back along its velocity, facing the camera.
layout(points) in;
layout(triangle_strip, max_vertices = 4) out;

in vec3 vPosition[];
in vec3 vVelocity[];

uniform mat4 viewProjection;
uniform vec3 cameraPosition;
uniform float width;    // across a streak, per unit of distance
uniform float stretch;  // seconds of travel a streak trails, per unit of distance
// How far from the camera a streak shows at half strength (Rain.cpp): the
// streaks are one size on screen, so far ones would otherwise crowd into a
// curtain.
uniform float fadeDistance = 1.0;

out float gFade;

// Closer than this a streak would sweep across the lens in one frame.
const float kNearest = 0.05;

float fade = 1.0;

void Emit(vec3 position)
{
    gFade = fade;
    gl_Position = viewProjection * vec4(position, 1.0);
    EmitVertex();
}

void main()
{
    vec3 head = vPosition[0];
    float distance = length(cameraPosition - head);
    if (distance < kNearest) {
        return;
    }
    float far = distance / fadeDistance;
    fade = 1.0 / (1.0 + (far * far));
    vec3 toCamera = (cameraPosition - head) / distance;
    vec3 trail = vVelocity[0] * stretch * distance;
    vec3 side = cross(trail, toCamera);
    if (length(side) < 1e-6) {
        return;  // falling straight at the eye: a dot, too small to show
    }
    side = normalize(side) * (width * distance * 0.5);
    vec3 tail = head - trail;
    Emit(head - side);
    Emit(head + side);
    Emit(tail - side);
    Emit(tail + side);
    EndPrimitive();
}
