// Septim's own better light on leaves. `at` is where the leaf sits in the crown: 0 in the middle, about 1 long at the edge.

// Soft crown: the way a leaf faces turns toward "away from a place low in the crown". Seen from the middle itself the whole
// lower half would face the ground and go dark at noon. The direction is 4 long at the edge, so that the light and the dark
// side of the crown show well above those of the cards; near its middle, where it says little, a leaf keeps most of its own.
vec3 InSoftCrown(vec3 faces, vec3 at, float soft)
{
    return soft > 0.0 ? normalize(mix(faces, 4.0 * (at + vec3(0.0, 0.0, 0.35)), soft)) : faces;
}

const vec3 WARM = vec3(1.15, 1.0, 0.45); // The tone of light that came through a leaf.

// Light through the leaves, as two parts of the sun's light: x wraps around the crown, y came through and is WARM. A leaf
// lights up against the sun, less so the more of the crown the light has to pass (a quarter is lost over a whole crown), and a
// leaf that is turned from the sun gets a little.
vec2 ThroughLeaves(vec3 faces, vec3 at, vec3 look, vec3 sun)
{
    const float angle = clamp(dot(faces, sun), -1.0, 1.0);
    const float wrap = max((angle + 0.25) / 1.25, 0.0) - max(angle, 0.0);
    const float along = dot(at, sun);
    const float path = sqrt(max(along * along + 1.0 - dot(at, at), 0.0)) - along; // To the edge of a ball.
    float against = max(dot(look, sun) * inversesqrt(max(dot(look, look), 1e-8)), 0.0);
    against *= against;
    return vec2(wrap, exp(-0.15 * max(path, 0.0)) * (1.2 * against * against + 0.15 * max(-angle, 0.0)));
}
