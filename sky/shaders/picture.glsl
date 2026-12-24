// What a picture in the sky brings along: `PictureNumbers` in septim/sky/Sky.h.
layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen;
    vec3 tint;       // Times the brightness.
    float solid;
    vec4 fade;       // Times the place: the part that is left.
    float second;    // The share of the second picture.
    float movesUpBy;
};
