#version 450
#extension GL_GOOGLE_include_directive : require
// A corner of a far tree, for each tree of the draw. flat_tree.frag with -DFAR is the pixel half.
#include "flat_numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "../../common/shaders/light.glsl"

layout(location = 0) in vec3 place; // To the right, nothing, and up.
layout(location = 1) in vec2 picturePlace;
// The same for all corners of a tree: FarTree in septim/foliage/Foliage.h.
layout(location = 6) in vec4 stands; // Its foot, and its size.
layout(location = 7) in float brightness;

layout(location = 0) out vec3 atAndFog;
layout(location = 1) flat out vec4 bySunAndCutOff;

void main()
{
    const vec4 eye = rows[woods];       // And from where on a tree is gone.
    const vec4 right = rows[woods + 1u]; // x and y. z and w: where its holes begin to grow, and how fast.
    const float away = distance(stands.xyz, eye.xyz);
    // Upright, and square to the way the camera looks: so all trees of a picture stand parallel.
    const vec3 spot = stands.xyz + stands.w * vec3(place.x * right.xy, place.z);
    // A tree that is not there goes before the eye, where the card drops it before it looks for pixels.
    gl_Position = away < eye.w ? ToScreen(spot) : vec4(0.0, 0.0, -1.0, 0.0);
    atAndFog = vec3(picturePlace, FogAt(gl_Position));
    // Lit as level ground is: only the height of the sun counts.
    bySunAndCutOff =
        vec4(SunLight() * (max(sunWay.z, 0.0) * brightness), mix(cutOff, 1.0, clamp((away - right.z) * right.w, 0.0, 1.0)));
}
