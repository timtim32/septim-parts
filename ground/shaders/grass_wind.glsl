// How far the wind pushes a corner of a tuft. A program can take a wind of its own: give the compiler a folder with a
// grass_wind.glsl before this one.
//
// `root`: where the tuft stands. `sway`: 0 at the root, 1 at the tip. `late`: where in the round of the wind this tuft is, 0 to 1.
// Tufts beside each other have nearly the same, so waves run over the field.
vec3 WindOn(vec3 root, float sway, float late)
{
    return vec3(WindWay() * (WindStrength() * sway * sway * sin(6.2831853 * (Moment() + late))), 0.0);
}
