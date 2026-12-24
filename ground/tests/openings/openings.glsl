// What a program could hang in, for the tests: on the left half shadows take a known share, and light comes from below. With SHOW
// the picture shows what an opening was given instead: 1 the sun and 2 all light at the end, 3 what a shadow of the sun can take
// away, 4 the same for the second lamp, 5 what is left of the sun's red and how far away it is, 6 the way that the ground faces.
#ifndef SHOW
#define SHOW 0
#endif
bool begun = false;
vec3 given = vec3(-1.0);

void Begin() { begun = true; }

bool Dark(vec3 place) { return place.x < 0.0; }

vec3 SunLeft(vec3 place, vec3 sun)
{
    if (SHOW == 3)
        given = sun;
    return !begun ? vec3(0.0) : Dark(place) ? vec3(0.25, 0.5, 0.75) : vec3(1.0);
}

float LampLeft(int lamp, vec3 place, vec3 light)
{
    if (SHOW == 4 && lamp == 1)
        given = light;
    return !begun ? 0.0 : Dark(place) ? 0.5 * float(lamp) : 1.0;
}

vec3 SkyOn(vec3 facing, vec3 place, vec3 plain) { return Dark(place) ? plain * facing.z : plain; }

vec3 MoreLight(vec3 facing, vec3 place)
{
    if (SHOW == 6)
        given = facing;
    return Dark(place) ? vec3(0.125, 0.0, 0.0) : vec3(0.0);
}

void End(vec3 sun, vec3 light, vec3 sunLeft, float far)
{
    if (SHOW == 5)
        given = vec3(sunLeft.r, far, 0.0);
    if (SHOW > 0)
        colour = vec4(SHOW == 1 ? sun : SHOW == 2 ? light : given, 1.0);
}
