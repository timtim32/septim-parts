// What a program could hang in, for the tests: a wall 100 units away, before which small things get thin within 50 units; and only
// what has less than half its alpha is drawn.
vec4 SmallThing(vec4 seen, float far)
{
    if (seen.a >= 0.5)
        discard;
    return vec4(seen.rgb, seen.a * clamp((100.0 - far) / 50.0, 0.0, 1.0));
}
