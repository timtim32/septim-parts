// For the pixel halves of the sky: its depth is exactly that of an empty picture. Later steps know the sky by that. A card works out
// w / w as w * (1 / w), which is not always 1. As the depth only grows here, the card can still test it beforehand.
layout(depth_greater) out float gl_FragDepth;

void StandAtFarEnd() { gl_FragDepth = 1.0; }
