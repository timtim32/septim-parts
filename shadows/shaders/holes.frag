#version 450
#extension GL_GOOGLE_include_directive : require
// The pixel half of everything with holes. A pixel that is thrown away writes no depth. There is no colour.
#include "numbers.glsl"

// Which alphas stay, by `TestNumber` in septim/shadows/Shadows.h: 0 above the cut-off, 1 the same, 2 below, 3 not the
// same. Nearly every draw has 0. The others cost it nothing: a program makes a pipeline for each number.
layout(constant_id = 0) const uint HOLES_TEST = 0;

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 at;

void main()
{
    const float alpha = texture(picture, at).a;
    // The game compares whole steps of alpha, the nearest one. The border between two lies halfway, and there stands
    // the cut-off: so nothing has to be rounded here.
    const bool same = abs(alpha - cutOff) < 0.5 / 255.0;
    const bool stays = HOLES_TEST == 0 ? alpha > cutOff
        : HOLES_TEST == 1 ? same
        : HOLES_TEST == 2 ? alpha < cutOff
        : !same;
    if (!stays)
        discard;
}
