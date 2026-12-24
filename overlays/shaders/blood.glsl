// What blood on a body brings along: `BloodNumbers` in septim/overlays/Overlays.h.
layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    uint firstBone;
    float strength;
    uint quarter;
};
