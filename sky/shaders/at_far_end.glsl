// For the vertex halves of the sky: it stands at the far end, whatever its corners say. The division by w can still end one step
// of a float before that; far_end.glsl takes that step away.
#include "../../common/shaders/to_screen.glsl"

vec4 AtFarEnd(vec3 place)
{
    const vec4 screen = ToScreen(place);
    return screen.xyww;
}
