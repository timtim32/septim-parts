#version 450
// The second half of the waves: their height at the four neighbours of a dot, folded, and from those how it leans.
#include "leaning.glsl"
#include "waves.glsl"

layout(set = 1, binding = 0) uniform sampler2D across; // From waves_across.frag. Not smoothed.

layout(push_constant) uniform Waves { uint dots; };

layout(location = 0) out vec4 leaning;

void main()
{
    const ivec2 at = ivec2(gl_FragCoord.xy);
    const int side = int(dots), beside = side / 128; // As far away in a finer picture.
    const int left = (at.x + side - beside) % side, right = (at.x + beside) % side;
    float w = 0.0, e = 0.0, s = 0.0, n = 0.0;
    for (int i = 0; i <= 2 * MOST; ++i)
    {
        const int y = i - MOST;
        const float here = float(y * at.y) / float(dots), more = float(y * beside) / float(dots);
        const vec2 middle = texelFetch(across, ivec2(at.x, i), 0).xy;
        w += Turned(texelFetch(across, ivec2(left, i), 0).xy, here).x;
        e += Turned(texelFetch(across, ivec2(right, i), 0).xy, here).x;
        s += Turned(middle, here - more).x;
        n += Turned(middle, here + more).x;
    }
    // What is below 0 is turned up: round hills, with sharp creases between them.
    leaning = Leaning(vec2(abs(e) - abs(w), abs(n) - abs(s)) * (128.0 / (2.0 * 4096.0 / 3.0)));
}
