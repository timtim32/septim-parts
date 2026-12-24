// What a draw brings along: `Numbers` in septim/foliage/Foliage.h. All else stands in one buffer for the whole frame, in rows
// of four numbers; a draw says at which row its own begin.
layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    uint wind;     // Wind, one for each tree.
    uint card;     // Card, one for each view.
    uint corners;  // Corners, one for each kind of tree.
    float cutOff;  // Leaves only.
    uint light;    // Light, for the picture only: one for all leaves and one for all trunks.
    uint tree;     // TreeLight, for the picture only: one for each tree.
};

layout(std430, set = 0, binding = 0) readonly buffer Rows
{
    vec4 rows[];
};
