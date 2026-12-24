#version 450
#extension GL_GOOGLE_include_directive : require
// A corner of the far ground. hills.frag is the pixel half.
#include "hills.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "../../common/shaders/light.glsl"

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;

layout(location = 0) out vec3 atAndFog; // The place in the pictures, and the share of fog.
layout(location = 1) out vec3 spot;

void main()
{
    // Under the ground that exists in full a corner hangs far below it. The skirt from there to the first corner outside closes
    // the edge.
    const vec4 square = LoadedSquare();
    vec3 there = place;
    if (all(lessThan(abs(place.xy - square.xy), square.zw)))
        there.z -= LoweredBy();
    gl_Position = ToScreen(there);
    atAndFog = vec3(picturePlace, (has & FOG) != 0u ? FogAt(gl_Position) : 0.0);
    spot = there;
}
