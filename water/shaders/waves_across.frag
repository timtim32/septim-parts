#version 450
// The first half of the waves: for each column of the picture, and for each number of waves in y, all waves in x together.
// Half the work of a sum over all waves at each dot is a square root of it this way: 33 steps here and 65 in waves.frag, for 2,145.
#include "../../common/shaders/rows.glsl"
#include "waves.glsl"

layout(push_constant) uniform Across
{
    uint firstRow; // WaveRows.
    uint dots;
    float now; // WaveTime.
};

layout(location = 0) out vec2 across;

void main()
{
    const ivec2 at = ivec2(gl_FragCoord.xy); // y: the number of waves, from -MOST on.
    const float y = float(at.y - MOST);
    vec2 sum = vec2(0.0);
    for (int x = 0; x <= MOST; ++x)
    {
        const vec4 both = rows[firstRow + uint(at.y * (MOST + 1) + x)]; // To the right, and to the left.
        // Long waves are faster: with the root of their length. A whole number of times in a loop of WaveTime.
        const float ran = fract(floor(100.0 * sqrt(length(vec2(x, y))) + 0.5) * now), way = float(x * at.x) / float(dots);
        sum += Turned(both.xy, way - ran) + Turned(both.zw, -way - ran);
    }
    across = sum;
}
