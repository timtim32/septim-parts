// One buffer for a whole frame, in rows of four numbers, for all that is drawn in it. A draw says at which row its own begin.
#ifndef SEPTIM_ROWS
#define SEPTIM_ROWS
layout(std430, set = 0, binding = 0) readonly buffer Rows
{
    vec4 rows[];
};
#endif
