// One sampler serves all pictures of the ground: smooth, also between the sizes, repeating in both directions, with samples for a
// surface seen on edge. With one for each picture a piece would need up to thirty, and some cards have sixteen.
layout(set = 1, binding = 0) uniform sampler everyPicture;
layout(set = 1, binding = 28) uniform texture2D farColour;
layout(set = 1, binding = 29) uniform texture2D farBumps;
layout(set = 1, binding = 30) uniform texture2D farNoise;

// A place in a picture, and how it changes to the pixels beside this one. That is taken once for each pixel, before anything is
// left out: inside a branch the card may not know the pixels beside this one.
struct At
{
    vec2 place, across, down;
};
At AtPlace(vec2 place) { return At(place, dFdx(place), dFdy(place)); }
At Times(At at, float so) { return At(at.place * so, at.across * so, at.down * so); }

vec4 Read(texture2D from, At at) { return textureGrad(sampler2D(from, everyPicture), at.place, at.across, at.down); }

// The way that a spot faces, out of a bump picture.
vec3 Faces(texture2D from, At at)
{
    const vec3 leans = Read(from, at).xyz * 2.0 - 1.0;
    return leans * inversesqrt(max(dot(leans, leans), 1e-8));
}

// With -DLIGHT_STOPS light stops at 1, for red, green and blue apart. This is not a number of the draw: a card rounds in another way
// as soon as one shader can do both. And not a function: so without the word a shader is byte for byte the one without all this.
#ifdef LIGHT_STOPS
#define STOPPED(light) min(light, vec3(1.0))
#else
#define STOPPED(light) (light)
#endif

// The colour of the far ground. The noise makes the coarse picture rougher, and only darkens.
vec3 FarColour(At at) { return Read(farColour, at).rgb * (0.5 + 0.5 * Read(farNoise, Times(at, 20.0)).r); }
