// What thing.vert and body.vert of `things`, with -DFINE, give to a pixel half here. So the thing that is drawn once more lies on
// the same corners as the thing itself.
#include "../../things/shaders/numbers.glsl"

layout(location = 0) in vec3 atAndFog; // The place in the pictures, and the share of fog.
layout(location = 1) in vec3 tint;     // The corner colour.
layout(location = 2) in vec3 spot;     // Where this is, in the space of the thing; for a body after its bones.
layout(location = 3) in vec3 facingThere;
layout(location = 4) in vec3 rightThere;
layout(location = 5) in vec3 upThere;
