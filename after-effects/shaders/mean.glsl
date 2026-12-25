// The plain mean of a piece of a picture, with what lies half in it for a half.

// Two pixels beside each other, of which the first is `i`: where to read them, and for how much they count together.
// When neither lies in the piece they count for nothing, and are read where the piece begins.
vec2 Two(float i, float from, float to)
{
    const float first = max(min(to, i + 1.0) - max(from, i), 0.0), second = max(min(to, i + 2.0) - max(from, i + 1.0), 0.0);
    const float both = first + second;
    return both > 0.0 ? vec2(i + 0.5 + second / both, both) : vec2(floor(from) + 0.5, 0.0);
}

// `from` and `to` in pixels of the picture, which must be read smoothly: one reading takes four pixels, each by its part.
// Eight readings stand together, because the card does those side by side. In a loop it waits for each one.
vec4 Mean(sampler2D picture, vec2 from, vec2 to)
{
    const vec2 one = 1.0 / vec2(textureSize(picture, 0));
    vec4 sum = vec4(0.0);
    for (float y = floor(from.y); y < to.y; y += 4.0)
    {
        const vec2 up = Two(y, from.y, to.y), down = Two(y + 2.0, from.y, to.y);
        for (float x = floor(from.x); x < to.x; x += 8.0)
        {
            const vec2 a = Two(x, from.x, to.x), b = Two(x + 2.0, from.x, to.x), c = Two(x + 4.0, from.x, to.x),
                       d = Two(x + 6.0, from.x, to.x);
            sum += up.y * (a.y * textureLod(picture, vec2(a.x, up.x) * one, 0.0) + b.y * textureLod(picture, vec2(b.x, up.x) * one, 0.0)
                         + c.y * textureLod(picture, vec2(c.x, up.x) * one, 0.0) + d.y * textureLod(picture, vec2(d.x, up.x) * one, 0.0))
                 + down.y * (a.y * textureLod(picture, vec2(a.x, down.x) * one, 0.0) + b.y * textureLod(picture, vec2(b.x, down.x) * one, 0.0)
                           + c.y * textureLod(picture, vec2(c.x, down.x) * one, 0.0) + d.y * textureLod(picture, vec2(d.x, down.x) * one, 0.0));
        }
    }
    const vec2 piece = to - from;
    return sum / (piece.x * piece.y);
}
