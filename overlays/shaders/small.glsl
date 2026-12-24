// What a small thing brings along: `SmallNumbers` in septim/overlays/Overlays.h.
layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    uint light;    // Light, or NONE.
    uint small;    // Small.
    uint has;      // Which of the things below it has.
    float cutOff;  // With HOLES only.
};

const uint CORNER_COLOURS = 1u, LIT = 2u, PICTURE_TURNED = 4u, NONE = 0xFFFFFFFFu;
bool Has(uint what) { return (has & what) != 0u; }
