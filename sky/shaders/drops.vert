#version 450
#extension GL_GOOGLE_include_directive : require
// Rain, snow and mist: small flat shapes in a box around the eye, all in one draw. drops.frag is the pixel half.
#include "../../common/shaders/rows.glsl"
layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // DropsNumbers in septim/sky/Sky.h.
    uint drops;    // Drops, one for each layer.
};
#include "../../common/shaders/to_screen.glsl"

layout(location = 0) in vec3 place; // Right, towards the eye, up.
layout(location = 1) in vec2 picturePlace;
layout(location = 3) in vec3 start; // The same for all corners of a shape.
layout(location = 0) out vec2 at;
layout(location = 1) flat out float shown; // What the alpha of the picture is scaled by.

void main()
{
    const vec4 edge = rows[drops], size = rows[drops + 1u], moved = rows[drops + 2u];
    const vec3 up = rows[drops + 3u].xyz, eye = rows[drops + 4u].xyz;

    // Where the drop is, in boxes: what leaves on one side comes in on the other.
    const vec3 inBox = fract(start / abs(size.xyz) + moved.xyz);
    const vec3 drop = edge.xyz + size.xyz * inBox;

    // How it stands. What is upright only turns round its own axis.
    vec3 toEye = eye - drop;
    toEye -= moved.w * dot(toEye, up) * up;
    toEye *= inversesqrt(max(dot(toEye, toEye), 1e-8));
    vec3 right = cross(up, toEye);
    right *= inversesqrt(max(dot(right, right), 1e-8));

    // A flake turns in its own plane, and begins somewhere by its start.
    const float angle = edge.w + size.w * start.x, c = cos(angle), s = sin(angle);
    gl_Position = ToScreen(drop + right * (place.x * c + place.z * s) + toEye * place.y + up * (place.z * c - place.x * s));
    at = picturePlace;
    const float left = max(1.0 - distance(inBox, vec3(0.5)), 0.0);
    shown = left * left;
}
