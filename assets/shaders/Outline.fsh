#version 460 core

// A line round what the mask shows (SelectionOutline.cpp), drawn over the
// finished picture: the pixels outside it that are at most `radius` away. It is
// hidden where something stands in front.
uniform sampler2D maskDepth;   // 1 where there is nothing
uniform sampler2D sceneDepth;
uniform vec2 planes;           // near and far
uniform float radius;          // pixels
uniform float slack;           // world units
uniform vec3 color;

out vec4 fragColor;

float Distance(float depth) {
    return planes.x * planes.y / (planes.y - (depth * (planes.y - planes.x)));
}

void main() {
    ivec2 here = ivec2(gl_FragCoord.xy);
    if (texelFetch(maskDepth, here, 0).r < 1.0) {
        discard;
    }
    ivec2 last = textureSize(maskDepth, 0) - 1;
    int reach = int(ceil(radius));
    float nearest = radius + 1.0;
    float shown = planes.y;
    for (int y = -reach; y <= reach; ++y) {
        for (int x = -reach; x <= reach; ++x) {
            float away = length(vec2(x, y));
            float depth = texelFetch(maskDepth, clamp(here + ivec2(x, y), ivec2(0), last), 0).r;
            if (depth < 1.0 && away < radius + 0.5) {
                nearest = min(nearest, away);
                shown = min(shown, Distance(depth));
            }
        }
    }
    // The ground just before its feet is a little nearer than they are.
    if (nearest > radius + 0.5 || Distance(texelFetch(sceneDepth, here, 0).r) < (0.99 * shown) - slack) {
        discard;
    }
    fragColor = vec4(color, clamp(radius + 0.5 - nearest, 0.0, 1.0));
}
