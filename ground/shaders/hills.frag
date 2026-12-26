#version 450
#extension GL_GOOGLE_include_directive : require
// The far ground: hills with one large picture. All light is in its bump picture, seen from above. With -DMIRROR, for the mirror of
// water, the middle of the loaded square is left out, because the real ground is drawn there. With -DLIGHT_STOPS the light of the sun
// stops at 1, and then all light together.
#include "hills.glsl"
#include "../../common/shaders/light.glsl"
#include "pictures.glsl"

layout(location = 0) in vec3 atAndFog;
layout(location = 1) in vec3 spot;
layout(location = 0) out vec4 colour;
#include <openings.glsl>

void main()
{
    Begin();
    const At at = AtPlace(atAndFog.xy);
#ifdef MIRROR
    if (all(lessThan(abs(spot.xy - LoadedSquare().xy), vec2(LeftOut()))))
        discard;
#endif
    // The mesh is too coarse to say how the ground lies there. The bump picture knows.
    const vec3 faces = Faces(farBumps, at);
    const vec3 left = SunLeft(spot, SunLight());
    const vec3 bySun = STOPPED(SunLight() * left * max(dot(faces, SunWay()), 0.0));
    const vec3 light = STOPPED(max(SkyOn(faces, spot, SkyLight()) + MoreLight(faces, spot) + bySun, 0.0));
    colour = vec4(InFog(light * FarColour(at), atAndFog.z), 1.0);
    End(bySun, light, left, 1.0 / gl_FragCoord.w);
}
