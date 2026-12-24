// A corner of a thing or a body, once it is known where it lies and how its surface lies there.
#include "../../common/shaders/to_screen.glsl"
#include "../../common/shaders/light.glsl"

layout(location = 1) in vec2 picturePlace;
layout(location = 7) in vec3 cornerColour;

layout(location = 0) out vec3 atAndFog; // The place in the pictures, and the share of fog.
layout(location = 1) out vec3 tint;
layout(location = 2) out vec3 spot;
layout(location = 3) out vec3 facingThere;
#ifdef FINE
layout(location = 4) out vec3 rightThere;
layout(location = 5) out vec3 upThere;
#ifdef REST_PLACE
layout(location = 6) out vec3 restPlace; // Where the corner is in the mesh, before any bones have moved it.
#endif
#else
// The way toward the sun, and the one in the middle between the sun and the eye, as this surface sees them: how far to its
// right, up, and straight out of it. Each is 1 long here and gets shorter in between.
layout(location = 4) out vec3 sunWay;
layout(location = 5) out vec3 sunMiddle;
#if LAMPS > 0
layout(location = 6) out vec3 lampWays[WAYS * LAMPS]; // For each lamp the same two, or with MATT the first.
#endif
#ifdef EYE_WAY
layout(location = 6 + WAYS * LAMPS) out vec3 eyeWay; // Toward the eye, as this surface sees it.
#endif
#endif

#if defined(REST_PLACE) && !defined(FINE)
#error "REST_PLACE goes with FINE: without it the ways of the light take its place between the halves."
#endif

struct Surface
{
    vec3 right, up, facing; // Not always square to each other, and it must stay so: the bump picture was made for them.
};

vec3 SeenFrom(Surface surface, vec3 way)
{
    return OneLong(vec3(dot(surface.right, way), dot(surface.up, way), dot(surface.facing, way)));
}

void Give(vec3 place, Surface surface)
{
    gl_Position = ToScreen(place);
    atAndFog = vec3(picturePlace, Has(FOG) ? FogAt(gl_Position) : 0.0);
    tint = Has(CORNER_COLOURS) ? cornerColour : vec3(1.0);
    spot = place;
    facingThere = surface.facing;
#ifdef FINE
    rightThere = surface.right;
    upThere = surface.up;
#else
    sunWay = SeenFrom(surface, SunWay());
    const vec3 toEye = OneLong(Eye() - place);
#ifdef EYE_WAY
    eyeWay = SeenFrom(surface, toEye);
#endif
    sunMiddle = Shines() ? SeenFrom(surface, SunWay() + toEye) : vec3(0.0);
#if LAMPS > 0
    for (int i = 0; i < LAMPS; ++i)
    {
        const bool there = i < LampCount();
        const vec3 way = there ? OneLong(LampPlace(i).xyz - place) : vec3(0.0);
        lampWays[WAYS * i] = there ? SeenFrom(surface, way) : vec3(0.0);
#if !defined(MATT) && !defined(SKIN)
        lampWays[WAYS * i + 1] = there && Shines() ? SeenFrom(surface, way + toEye) : vec3(0.0);
#endif
    }
#endif
#endif
}
