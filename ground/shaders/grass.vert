#version 450
#extension GL_GOOGLE_include_directive : require
// A corner of a tuft of grass, for each copy of it. grass.frag is the pixel half. With -DOWN_FACING the light comes from how the corner
// itself faces, and without it from how the ground lies under the tuft.
#include "grass_numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "../../common/shaders/light.glsl"
#include <grass_wind.glsl>

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;
#ifdef OWN_FACING
layout(location = 4) in vec3 facing;
#endif
layout(location = 7) in vec4 cornerColour; // The alpha is how much it sways.
// The same for all corners of a copy: Copy in septim/ground/Grass.h.
layout(location = 10) in vec3 root;
layout(location = 11) in vec4 turn;
layout(location = 12) in vec4 sizeAndLate; // To its right, forward and up, as a part of MOST_SIZE.
layout(location = 13) in vec4 slopeAndBrightness;

layout(location = 0) out vec4 atAndFade; // The place in the picture, how much is left of the tuft, and the share of fog.
layout(location = 1) out vec3 bySun;
layout(location = 2) out vec3 spot;

const float MOST_SIZE = 16.0;

vec3 Turned(vec3 way) { return way + 2.0 * cross(turn.xyz, cross(turn.xyz, way) + turn.w * way); }

void main()
{
    // The whole tuft comes and goes at once, by how far away its root is.
    const float away = distance(root, Eye());
    const vec4 fade = Fade();
    const float left = min(clamp((away - fade.x) * fade.y, 0.0, 1.0), clamp((fade.z - away) * fade.w, 0.0, 1.0));

    spot = root + Turned(place * sizeAndLate.xyz * MOST_SIZE) + WindOn(root, cornerColour.a, sizeAndLate.w);
    // A tuft that is not there goes before the eye, where the card drops it before it looks for pixels.
    gl_Position = left > 0.0 ? ToScreen(spot) : vec4(0.0, 0.0, -1.0, 0.0);
    atAndFade = vec4(picturePlace, left, (has & FOG) != 0u ? FogAt(gl_Position) : 0.0);

#ifdef OWN_FACING
    const vec3 faces = Turned(facing);
#else
    const vec3 faces = slopeAndBrightness.xyz;
#endif
    bySun = SunLight() * cornerColour.rgb * (max(dot(faces, SunWay()), 0.0) * slopeAndBrightness.w);
}
