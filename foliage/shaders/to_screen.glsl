// Every shape goes through this one function, `precise`, so that no compiler works it out in another way for another shape.
vec4 ToScreen(vec3 place)
{
    precise vec4 screen = toScreen * vec4(place, 1.0);
    return screen;
}
