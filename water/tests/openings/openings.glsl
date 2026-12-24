// What a program could hang in, for the tests. With SHOW the picture shows what an opening was given instead: 1 where the mirror is
// read, 2 where the own picture lies, 3 how much the water mirrors and how far away it is, 4 is a program with all of its own.
bool begun = false;
vec3 given = vec3(-1.0);

void Begin() { begun = true; }

vec3 WavesAt(vec2 place, vec3 at, float calm)
{
#if SHOW == 4
    return vec3(0.0, begun ? 0.0 : 9.0, 1.0);
#else
    return Calm(WaveAt(place), calm);
#endif
}

vec3 SunSpot(vec3 mirrored, vec3 facing, float mirrors) { return SHOW == 4 ? vec3(mirrors) : Glint(mirrored) * SunLight(); }

float SunLeft(vec3 at) { return SHOW == 4 ? 0.5 : 1.0; }

float ShoreLeft(float alpha, float depth, vec3 at) { return SHOW == 4 ? alpha * depth : Thinner(alpha, depth); }

vec4 FoamAt(vec3 at, vec2 place, vec3 facing, float depth)
{
    if (SHOW == 2)
        given = vec3(place + 0.1 * facing.xy, depth);
    return SHOW == 4 && at.x > 0.0 ? vec4(0.0, 0.0, 4.0, 0.25) : vec4(0.0);
}

vec3 MirrorAt(vec2 place)
{
    if (SHOW == 1)
        given = vec3(place, 0.0);
    return SHOW == 4 ? vec3(0.0, 1.0, 0.0) : MirrorPicture(place);
}

vec3 CaveAt(vec3 way)
{
    if (SHOW == 1)
        given = way;
    return SHOW == 4 ? vec3(0.0, 1.0, 0.0) : CavePicture(way);
}

vec3 LavaAt(vec3 facing, vec3 at, vec2 place, float left)
{
    if (SHOW == 2)
        given = vec3(place + 0.1 * facing.xy, 0.0);
    return SHOW == 4 ? vec3(0.5) : PlainLava(facing, place, left);
}

vec3 LavaEnd(vec3 colour, float left) { return SHOW == 4 ? colour : vec3(colour.r * (1.0 + 0.2 * left), colour.gb); }

void End(vec3 seen, float alpha, float mirrors, vec3 facing, float far)
{
    if (SHOW == 3)
        given = vec3(mirrors, far, alpha);
    if (SHOW < 4)
        colour = vec4(given, 1.0);
}
