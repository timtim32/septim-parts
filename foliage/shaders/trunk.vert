#version 450
#extension GL_GOOGLE_include_directive : require
// Trunk and branches in the picture. trunk.frag is the pixel half.
#include "numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "wind.glsl"
#include "bark.glsl"
#include "light.glsl"

// The directions in which the bump picture is meant. Not always square to each other or 1 long, and it must stay so: the
// picture was made for them.
layout(location = 1) in vec2 picturePlace;
layout(location = 3) in vec3 facing;
layout(location = 4) in vec3 right;
layout(location = 5) in vec3 up;

layout(location = 0) out vec2 at;
layout(location = 1) out vec2 shadeAndFog;
layout(location = 2) out vec3 spot;
layout(location = 3) out vec3 barkRight;
layout(location = 4) out vec3 barkUp;
layout(location = 5) out vec3 barkFacing;

void main()
{
    spot = BarkSpot();
    gl_Position = ToScreen(spot);
    at = picturePlace;
    shadeAndFog = vec2(bark.z, FogAt(gl_Position));
    barkRight = right;
    barkUp = up;
    barkFacing = facing;
}
