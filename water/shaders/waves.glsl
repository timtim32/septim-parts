const int MOST = 32; // MOST_WAVES in septim/water/Water.h.

// A wave, some part of a whole turn further.
vec2 Turned(vec2 wave, float turns)
{
    const float angle = 6.283185307 * fract(turns), c = cos(angle), s = sin(angle);
    return vec2(wave.x * c - wave.y * s, wave.x * s + wave.y * c);
}
