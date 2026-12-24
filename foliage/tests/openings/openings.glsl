// What a program could hang in, for the tests: on one side of the tree shadows take a known share. With SHOW the picture shows
// what an opening was given instead: 1 the sun and 2 all light at the end, 3 what a shadow of the sun can take away, 4 the same
// for the lamp, 5 what is left of the sun and how far away it is.
#ifndef SHOW
#define SHOW 0
#endif
bool begun = false;
vec3 given = vec3(-1.0);

void Begin() { begun = true; }

bool Dark(vec3 place) { return place.x < 0.0; }

vec2 SunLeft(vec3 place, vec3 sun)
{
    if (SHOW == 3)
        given = sun;
    if (!begun)
        return vec2(0.0);
    return Dark(place) ? vec2(0.25, 0.0) : vec2(1.0);
}

vec3 SkyOn(vec3 facing, vec3 place, vec3 plain) { return Dark(place) ? plain * facing.z : plain; }

float LampLeft(vec3 place, vec3 lamp)
{
    if (SHOW == 4)
        given = lamp;
    return !begun ? 0.0 : Dark(place) ? 0.5 : 1.0;
}

void End(vec3 sun, vec3 light, float sunLeft, float far)
{
    if (SHOW == 5)
        given = vec3(sunLeft, far, 0.0);
    if (SHOW > 0)
        colour = vec4(SHOW == 1 ? sun : SHOW == 2 ? light : given, 1.0);
}
