// Where a program hangs in what is its own: other waves, foam, a better mirror, lava with a crust. As this file stands, the water
// is that of the game. To change something, give the compiler a folder with an openings.glsl of your own before this one; all of these
// functions must be in it. What does nothing here costs nothing.
//
// `at` is a place as seen from the eye. From surface.frag there are WaveAt, Calm, Glint, MirrorPicture, CavePicture, and the numbers of the draw.

// Called first of all, before a pixel can be thrown away: here how a number changes to the pixels beside this one can be trusted.
void Begin() {}

// How the water leans at a spot: x, y and up, of any length. `place` is where the wave picture is read, `calm` what the distance leaves
// of the waves. For waves that read the picture more than once: how far one pixel reaches is fwidth(place), taken in Begin.
vec3 WavesAt(vec2 place, vec3 at, float calm) { return Calm(WaveAt(place), calm); }

// The sun in the water, before SunLeft. `mirrored`: the way in which the eye sees, turned back by the leaning spot. `mirrors`: how much
// the water mirrors there.
vec3 SunSpot(vec3 mirrored, vec3 facing, float mirrors) { return Glint(mirrored) * SunLight(); }

// The share of the sun's spot that a shadow leaves.
float SunLeft(vec3 at) { return 1.0; }

// What is left of the alpha near a shore. `depth`: 0.4 where water and land meet, 1 from 75 units deep on.
float ShoreLeft(float alpha, float depth, vec3 at) { return Thinner(alpha, depth); }

// Foam: its colour, and in the alpha how much it covers. It lies over the mirror and under the fog, and makes the water more solid by
// as much. `depth` is that of ShoreLeft, or 1 without SHORE. What stands behind the water the program must bring along itself.
vec4 FoamAt(vec3 at, vec2 place, vec3 facing, float depth) { return vec4(0.0); }

// The only place where the mirror picture is read. It stands upside down: `place` runs from 0 to 1, from the left and from the bottom of
// the screen.
vec3 MirrorAt(vec2 place) { return MirrorPicture(place); }

// The same for the cube of a cave, which stands in for a mirror there.
vec3 CaveAt(vec3 way) { return CavePicture(way); }

// Lava without its fog. `facing`: how the spot leans.
vec3 LavaAt(vec3 facing, vec3 at, vec2 place, float left) { return PlainLava(facing, place, left); }

// Lava with its fog: here it gets redder. `left`: 1 at the eye, 0 from 8192 units on.
vec3 LavaEnd(vec3 colour, float left) { return vec3(colour.r * (1.0 + 0.2 * left), colour.gb); }

// Called last of all, for an output from location 1 on that the program adds. `mirrors`: how much the water mirrors there, for a mirror
// that is laid over it later. `far`: the distance to the eye.
void End(vec3 colour, float alpha, float mirrors, vec3 facing, float far) {}
