// As a colour, how a spot leans of which the height goes up this steeply to +x and +y.
// Compiled with -DGREEN_DOWN green is turned round, as in the pictures of the old game: it leans to -y.
vec4 Leaning(vec2 steepness)
{
#ifdef GREEN_DOWN
    steepness.y = -steepness.y;
#endif
    return vec4(normalize(vec3(-steepness, 1.0)) * 0.5 + 0.5, 1.0);
}
