#version 450
#extension GL_GOOGLE_include_directive : require
// A tree that is one flat picture and near enough to become a real one soon. The program turns it. flat_tree.frag is the pixel half.
#include "flat_numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "../../common/shaders/light.glsl"

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;
layout(location = 3) in vec3 facing; // Up, 1 long.

layout(location = 0) out vec3 atAndFog;
layout(location = 1) flat out vec4 bySunAndCutOff;
layout(location = 2) out vec3 spot;
layout(location = 3) flat out vec3 up;

const float BRIGHTNESS = 0.85; // How much of the light of the sun it shows. A far tree says that itself.

void main()
{
    spot = place;
    up = facing;
    gl_Position = ToScreen(place);
    atAndFog = vec3(picturePlace, FogAt(gl_Position));
    bySunAndCutOff = vec4(SunLight() * (max(dot(facing, sunWay), 0.0) * BRIGHTNESS), cutOff);
}
