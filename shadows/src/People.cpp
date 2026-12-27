#include "septim/shadows/People.h"

#include <algorithm>
#include <cmath>

namespace septim
{
namespace shadows
{
namespace
{
constexpr float DARKEST = 0.59f;                     // [measured]
constexpr float LAMP_AWAY = 2.5f, LAMP_REACH = 7.5f; // Times his size. [code]
constexpr float MOST_AWAY = 640;                     // [code]
constexpr float LOWEST_WAY = 0.75f;                  // The height of the way, before it is made 1 long. [measured]
constexpr float SOFT = 1.45f;     // Half the width over which the edge is smoothed. From 10 to 90 % is 1.37 times that.
constexpr float FASTEST_TURN = 3; // Of the lamp around him, in a second. [own]
constexpr float STAYS = 0.95f;    // Who has a shadow counts as so much nearer. [own]

float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float Kept01(float x) { return std::min(std::max(x, 0.0f), 1.0f); }
float Between(const float* a, const float* b)
{
    const float way[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    return std::sqrt(Dot(way, way));
}
// Straight up when it has no length.
void MakeOneLong(float (&way)[3])
{
    const float length = std::sqrt(Dot(way, way));
    if (!(length > 1e-6f))
    {
        way[0] = way[1] = 0;
        way[2] = 1;
        return;
    }
    for (float& part : way)
        part /= length;
}
void Cross(const float* a, const float* b, float (&to)[3])
{
    for (int i = 0; i < 3; ++i)
        to[i] = a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3];
}

// Turns `way` toward `to`, by no more than `most`. Both are 1 long.
void Turn(float (&way)[3], const float (&to)[3], float most)
{
    const float angle = std::acos(std::min(std::max(Dot(way, to), -1.0f), 1.0f));
    if (!(angle > most))
    {
        std::copy(to, to + 3, way);
        return;
    }
    // At a right angle to `way`, on the side of `to`.
    float side[3];
    const float along = Dot(way, to);
    for (int i = 0; i < 3; ++i)
        side[i] = to[i] - along * way[i];
    if (!(Dot(side, side) > 1e-10f)) // Right across: over the top.
        for (int i = 0; i < 3; ++i)
            side[i] = (i == 2 ? 1.0f : 0.0f) - way[2] * way[i];
    MakeOneLong(side);
    for (int i = 0; i < 3; ++i)
        way[i] = std::cos(most) * way[i] + std::sin(most) * side[i];
    MakeOneLong(way);
}

// Row by row, by taking away rows. False when there is no such thing.
bool Inverse(const float (&of)[4][4], float (&to)[4][4])
{
    double a[4][8] = {};
    for (int r = 0; r < 4; ++r)
    {
        for (int c = 0; c < 4; ++c)
            a[r][c] = of[r][c];
        a[r][4 + r] = 1;
    }
    for (int c = 0; c < 4; ++c)
    {
        int best = c;
        for (int r = c + 1; r < 4; ++r)
            if (std::fabs(a[r][c]) > std::fabs(a[best][c]))
                best = r;
        if (!(std::fabs(a[best][c]) > 1e-30))
            return false;
        std::swap(a[c], a[best]);
        const double by = 1 / a[c][c];
        for (double& x : a[c])
            x *= by;
        for (int r = 0; r < 4; ++r)
        {
            const double times = a[r][c];
            if (r != c)
                for (int k = 0; k < 8; ++k)
                    a[r][k] -= times * a[c][k];
        }
    }
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            to[r][c] = static_cast<float>(a[r][4 + c]);
    return true;
}

// To the right and up in the outline, and how much a unit there is at a unit from the lamp.
struct Axes
{
    float right[3], up[3], scale;
};
Axes AxesOf(const Thrown& t)
{
    Axes axes{};
    const float up[3] = {0, 0, 1}, north[3] = {0, 1, 0};
    Cross(t.toMiddle, std::fabs(t.toMiddle[2]) < 0.99f ? up : north, axes.right);
    MakeOneLong(axes.right);
    Cross(axes.right, t.toMiddle, axes.up);
    // Three hundredths of room, so that nothing of him touches the edge, which goes on.
    axes.scale = 0.97f * std::sqrt(t.away * t.away - t.round * t.round) / t.round;
    return axes;
}
} // namespace

float SizeOf(const Person& person) noexcept
{
    return std::max(std::max(std::max(person.half[0], person.half[1]), person.half[2]), 1.0f);
}

float LeftAt(float size, float eyeToLamp) noexcept { return Kept01((15 * size + 400 - eyeToLamp) / 200); }

Pull PullOn(const Person& person, const Around& around) noexcept
{
    const float size = SizeOf(person);
    float sun[3] = {around.toSun[0], around.toSun[1], around.toSun[2]};
    MakeOneLong(sun);
    const float sunLight = around.sunColour[0] + around.sunColour[1] + around.sunColour[2];
    float all[3] = {0, 0, 0}, light = 0, weights = 0;
    for (std::size_t i = 0; i < around.lampCount; ++i)
    {
        const PullingLamp& lamp = around.lamps[i];
        if (!(lamp.reach > 0))
            continue;
        const float weight = Kept01(1 - (Between(person.middle, lamp.place) - size) / lamp.reach);
        if (!(weight > 0))
            continue;
        float way[3];
        for (int k = 0; k < 3; ++k)
            way[k] = lamp.place[k] - person.middle[k];
        MakeOneLong(way);
        // Where a lamp pulls less, the sun does more; and a lamp that pulls less counts for less.
        for (int k = 0; k < 3; ++k)
            all[k] += weight * (way[k] * weight + sun[k] * (1 - weight));
        light += weight * ((lamp.colour[0] + lamp.colour[1] + lamp.colour[2]) * weight + sunLight * (1 - weight));
        weights += weight;
    }
    Pull pull{};
    if (weights > 0)
        light /= weights;
    else
    {
        light = sunLight;
        std::copy(sun, sun + 3, all);
    }
    std::copy(all, all + 3, pull.way);
    MakeOneLong(pull.way);
    pull.way[2] = std::max(pull.way[2], LOWEST_WAY);
    MakeOneLong(pull.way);
    pull.counts = std::min(std::max(0.4f * light, 0.8f), 1.0f);
    return pull;
}

std::uint32_t Throwers::Choose(const Person* people, std::size_t count, const Around& around, unsigned most,
                               float seconds, Thrown (&to)[MOST_SLOTS]) noexcept
{
    if (!begun || most == 0)
        for (Kept& k : kept)
            k.there = -1;
    begun = true;
    if (most == 0)
        return 0;
    most = std::min(most, MOST_THROWN);
    seconds = std::max(seconds, 0.0f);

    // Whose slot is whose. Who is not there any more leaves his.
    std::size_t where[MOST_SLOTS];
    std::fill(where, where + MOST_SLOTS, count);
    const auto slotOf = [&](std::uint64_t id)
    {
        std::uint32_t s = 0;
        while (s < MOST_SLOTS && !(kept[s].there >= 0 && kept[s].id == id))
            ++s;
        return s;
    };

    // The nearest, in their order.
    struct Found
    {
        float far;
        std::size_t person;
    } best[MOST_THROWN];
    unsigned found = 0;
    for (std::size_t i = 0; i < count; ++i)
    {
        const Person& p = people[i];
        const std::uint32_t slot = slotOf(p.id);
        if (slot < MOST_SLOTS)
            where[slot] = i;
        if (!p.throws)
            continue;
        const float far = p.player ? -1 : Between(p.middle, around.player) * (slot < MOST_SLOTS ? STAYS : 1);
        unsigned at = found;
        while (at > 0 && best[at - 1].far > far)
            --at;
        if (at == most)
            continue;
        found = std::min(found + 1, most);
        for (unsigned k = found - 1; k > at; --k)
            best[k] = best[k - 1];
        best[at] = {far, i};
    }
    for (std::uint32_t s = 0; s < MOST_SLOTS; ++s)
        if (where[s] == count)
            kept[s].there = -1;

    std::uint32_t given = 0;
    bool chosen[MOST_SLOTS] = {};
    const auto give = [&](std::uint32_t s, const Person& p, std::size_t i, const Pull& pull)
    {
        const float size = SizeOf(p);
        Thrown& t = to[given++];
        t.id = p.id;
        t.person = static_cast<std::uint32_t>(i);
        t.slot = s;
        t.away = std::min(LAMP_AWAY * size, MOST_AWAY);
        t.reach = LAMP_REACH * size;
        for (int k = 0; k < 3; ++k)
        {
            t.toMiddle[k] = -kept[s].way[k];
            t.lamp[k] = p.middle[k] + t.away * kept[s].way[k];
        }
        // The lamp must stay outside of it, or there is no picture.
        t.round = std::min(p.round > 0 ? p.round : 1.1f * std::sqrt(Dot(p.half, p.half)), 0.9f * t.away);
        t.round = std::max(t.round, 1.0f);
        t.strength = DARKEST * pull.counts * kept[s].there * LeftAt(size, Between(around.eye, t.lamp));
    };
    const float turn = FASTEST_TURN * seconds;
    for (unsigned n = 0; n < found; ++n)
    {
        const std::size_t i = best[n].person;
        const Person& p = people[i];
        const Pull pull = PullOn(p, around);
        std::uint32_t s = slotOf(p.id);
        if (s < MOST_SLOTS && !chosen[s])
            Turn(kept[s].way, pull.way, turn);
        else
        {
            // A free one, or that of who has the least left. There are twice as many as can be chosen.
            s = MOST_SLOTS;
            for (std::uint32_t k = 0; k < MOST_SLOTS; ++k)
            {
                bool needed = chosen[k];
                for (unsigned m = n; m < found && !needed; ++m)
                    needed = kept[k].there >= 0 && where[k] == best[m].person;
                if (!needed && (s == MOST_SLOTS || kept[k].there < kept[s].there))
                    s = k;
            }
            kept[s].id = p.id;
            kept[s].there = 0;
            std::copy(pull.way, pull.way + 3, kept[s].way);
        }
        where[s] = i;
        chosen[s] = true;
        kept[s].there = std::min(kept[s].there + seconds, 1.0f);
        give(s, p, i, pull);
    }
    for (std::uint32_t s = 0; s < MOST_SLOTS; ++s)
    {
        if (chosen[s] || kept[s].there < 0)
            continue;
        kept[s].there -= seconds;
        if (!(kept[s].there > 0))
        {
            kept[s].there = -1;
            continue;
        }
        const Person& p = people[where[s]];
        const Pull pull = PullOn(p, around);
        Turn(kept[s].way, pull.way, turn);
        give(s, p, where[s], pull);
    }
    return given;
}

void SetOutline(float (&toScreen)[4][4], const Thrown& t) noexcept
{
    const Axes axes = AxesOf(t);
    const float nearest = t.away - t.round, farthest = t.reach;
    const float a = farthest / (farthest - nearest);
    for (int k = 0; k < 3; ++k)
    {
        toScreen[0][k] = axes.scale * axes.right[k];
        toScreen[1][k] = axes.scale * axes.up[k];
        toScreen[2][k] = a * t.toMiddle[k];
        toScreen[3][k] = t.toMiddle[k];
    }
    for (int r = 0; r < 4; ++r)
        toScreen[r][3] = -Dot(toScreen[r], t.lamp);
    toScreen[2][3] -= a * nearest;
}

PersonShadow ShadowOf(const Thrown& t, const float (&toScreen)[4][4], const Look& look) noexcept
{
    PersonShadow s{};
    SetOutline(s.toOutline, t);
    std::copy(t.lamp, t.lamp + 3, s.lamp);
    s.fade = 1 / (t.reach * t.reach);
    s.strength = Inverse(toScreen, s.fromScreen) ? t.strength : 0;
    const float soft = SOFT * Kept01(look.softness);
    s.soft = soft * AxesOf(t).scale / 2;
    s.room = 1 + 2 * soft; // So far a place on himself is moved to the lamp, or his skin would shade itself in spots.
    s.lowest = look.lowest;
    s.side = static_cast<float>(std::max(look.side, 1u));
    s.veils = look.veils ? 1.0f : 0.0f;
    return s;
}

Part PartOf(const Thrown& t, const float (&toScreen)[4][4], const Viewport& v) noexcept
{
    // All that he can darken lies in a pyramid from the lamp on, as long as its reach.
    const Axes axes = AxesOf(t);
    float corners[5][4];
    for (int c = 0; c < 5; ++c)
    {
        float place[3];
        const float across = c == 1 || c == 2 ? 1.0f : -1.0f, over = c == 1 || c == 4 ? 1.0f : -1.0f;
        for (int k = 0; k < 3; ++k)
            place[k] =
                t.lamp[k] +
                (c == 0 ? 0 : t.reach * (t.toMiddle[k] + (across * axes.right[k] + over * axes.up[k]) / axes.scale));
        for (int r = 0; r < 4; ++r)
            corners[c][r] = Dot(toScreen[r], place) + toScreen[r][3];
    }
    float low[2] = {1, 1}, high[2] = {-1, -1};
    const auto take = [&](const float* c)
    {
        for (int k = 0; k < 2; ++k)
        {
            low[k] = std::min(low[k], c[k] / c[3]);
            high[k] = std::max(high[k], c[k] / c[3]);
        }
    };
    constexpr float FRONT = 1e-2f; // What lies behind the eye is cut off here.
    for (int c = 0; c < 5; ++c)
    {
        if (corners[c][3] >= FRONT)
            take(corners[c]);
        for (int d = c + 1; d < 5; ++d)
        {
            if ((corners[c][3] >= FRONT) == (corners[d][3] >= FRONT))
                continue;
            const float part = (FRONT - corners[c][3]) / (corners[d][3] - corners[c][3]);
            float cut[4];
            for (int k = 0; k < 4; ++k)
                cut[k] = corners[c][k] + part * (corners[d][k] - corners[c][k]);
            cut[3] = FRONT;
            take(cut);
        }
    }
    for (int k = 0; k < 2; ++k)
    {
        low[k] = std::max(low[k], -1.0f);
        high[k] = std::min(high[k], 1.0f);
        if (!(low[k] < high[k]))
            return {0, 0, 0, 0};
    }
    // The height of a viewport may be below 0. A pixel more on each side, but not outside of the picture.
    const float x0 = v.x + (low[0] + 1) / 2 * v.width, x1 = v.x + (high[0] + 1) / 2 * v.width;
    const float ya = v.y + (low[1] + 1) / 2 * v.height, yb = v.y + (high[1] + 1) / 2 * v.height;
    const float left = std::floor(v.x), top = std::floor(std::min(v.y, v.y + v.height));
    const float fromX = std::max(std::floor(x0) - 1, left), fromY = std::max(std::floor(std::min(ya, yb)) - 1, top);
    const float toX = std::min(std::ceil(x1) + 1, left + v.width);
    const float toY = std::min(std::ceil(std::max(ya, yb)) + 1, top + std::fabs(v.height));
    if (!(toX > fromX) || !(toY > fromY))
        return {0, 0, 0, 0};
    return {static_cast<std::int32_t>(fromX), static_cast<std::int32_t>(fromY), static_cast<std::uint32_t>(toX - fromX),
            static_cast<std::uint32_t>(toY - fromY)};
}
} // namespace shadows
} // namespace septim
