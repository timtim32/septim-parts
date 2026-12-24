#version 450
#extension GL_GOOGLE_include_directive : require
// Magic that runs over a thing or a body: a bright edge, and a pattern that lies around it like a sleeve. See glow.vert.
#include "over.glsl"
#include "glow.glsl"
#include "../../common/shaders/light.glsl"

layout(location = 6) in vec3 restPlace;
layout(location = 7) in vec3 toEye; // Not made 1 long again: see glow.vert.
layout(set = 1, binding = 1) uniform sampler2D bumps;
layout(set = 1, binding = 2) uniform sampler2D pattern;
layout(location = 0) out vec4 colour;

const float PI = 3.14159265;

// The pattern goes round twice in a full turn, and up once in 40 units. How fast its place moves is worked out by hand, as the place
// jumps where the sleeve closes.
vec2 Moves(vec3 step, float square)
{
    return vec2((restPlace.y * step.x - restPlace.x * step.y) / (PI * square), step.z / 40.0);
}
vec4 PatternHere()
{
    const float square = max(dot(restPlace.xy, restPlace.xy), 1e-6);
    const float around = square > 1e-6 ? atan(restPlace.x, restPlace.y) / PI : 0.0;
    return textureGrad(pattern, vec2(around, restPlace.z / 40.0) + PatternMoved(), Moves(dFdx(restPlace), square),
                       Moves(dFdy(restPlace), square));
}

void main()
{
    const vec3 bump = OneLong(2.0 * texture(bumps, atAndFog.xy).xyz - 1.0);
    const float edge = pow(max(1.0 - max(dot(bump, toEye), 0.0), 1e-6), EdgeNarrow());

    const vec4 seen = PatternHere(), fill = Fill();
    const float strong = seen.a * fill.a;
    // The colour may be below 0, and then takes light away.
    colour = vec4(InFog(Edge().rgb * edge + (seen.rgb + fill.rgb) * strong, atAndFog.z), Edge().a * edge + strong);
}
