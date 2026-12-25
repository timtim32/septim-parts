#version 450
#extension GL_GOOGLE_include_directive : require
// A corner of a piece of ground. ground.frag is the pixel half. Compile both with the same words; see numbers.glsl.
#include "numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "../../common/shaders/light.glsl"

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;
layout(location = 4) in vec3 facing;
layout(location = 5) in vec3 right;
layout(location = 6) in vec3 up;
layout(location = 7) in vec3 cornerColour;
#if LAYERS > 1
layout(location = 8) in vec4 weightsLow; // Of the four layers above the lowest.
#endif
#if LAYERS > 5
layout(location = 9) in vec4 weightsHigh;
#endif

layout(location = 0) out vec3 atAndFog; // The place in the pictures of the layers, and the share of fog.
layout(location = 1) out vec3 tint;
layout(location = 2) out vec3 spot;
layout(location = 3) out vec3 facingThere;
// The way toward the sun as this surface sees it: how far to its right, up, and straight out of it. It is 1 long here and gets
// shorter in between.
layout(location = 4) out vec3 sunWay;
#if LAMPS > 0
layout(location = 5) out vec3 rightThere;
layout(location = 6) out vec3 upThere;
#endif
#if LAYERS > 1
layout(location = 7) out vec4 weights[WEIGHTS];
#endif

void main()
{
    gl_Position = ToScreen(place);
    atAndFog = vec3(picturePlace, (has & FOG) != 0u ? FogAt(gl_Position) : 0.0);
    tint = cornerColour;
    spot = place;
    facingThere = facing;
    sunWay = OneLong(vec3(dot(right, SunWay()), dot(up, SunWay()), dot(facing, SunWay())));
#if LAMPS > 0
    rightThere = right;
    upThere = up;
#endif
#if LAYERS > 1
    // Some meshes of the game have weights above 1. They are held here, before they are spread over the triangle.
    weights[0] = min(weightsLow, 1.0);
#endif
#if LAYERS > 5
    weights[1] = min(weightsHigh, 1.0);
#endif
}
