// What a draw of trees that are one flat picture brings along: `FlatNumbers` in septim/foliage/Foliage.h.
#include "../../common/shaders/rows.glsl"

layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    vec3 sunWay;   // Toward the sun, 1 long, in the space that toScreen begins in.
    float cutOff;
    uint light;      // Light.
    uint woods;      // Woods, for far trees only.
    float sizeShift; // Added to the size of the picture that the card picks. The card keeps it inside what it can do.
};
