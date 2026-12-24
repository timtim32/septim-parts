// What a draw brings along, the same for all shapes: `Numbers` in septim/shadows/Shadows.h.
layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen;     // Row by row.
    float cutOff;      // Only with holes.
    uint firstBoneRow; // Only for bodies.
};
