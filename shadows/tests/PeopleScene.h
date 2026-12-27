// A small made-up world with people in it, drawn on the test card with their shadows: for the tests and for the tool
// that makes a picture. The mixing and the stencil are done here, as People.h and README.md say a program must set
// them.
#ifndef SEPTIM_SHADOWS_PEOPLE_SCENE_H
#define SEPTIM_SHADOWS_PEOPLE_SCENE_H

#include "CardTest.h"
#include "Drawing.h"
#include "septim/shadows/People.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace people
{
using namespace septim::shadows;
using made::Four;
using made::Three;

constexpr float DEGREE = 3.14159265f / 180;

struct Corner
{
    float place[3];
    float picture[2];
};
struct Piece
{
    std::vector<Corner> corners; // Three for each triangle.
    std::uint8_t mark = MARK_THING;
    int person = -1; // Whose body it is.
    Three colour = {0.6f, 0.6f, 0.6f};
    const card::Picture* holes = nullptr; // Its alpha, with a cut-off of one half.
    float veil = 0;                       // How solid it is; it is seen in the outline only.
    card::Mesh Mesh() const
    {
        card::Mesh m =
            made::MeshOf(corners, {{PLACE, 3, offsetof(Corner, place)}, {PICTURE_PLACE, 2, offsetof(Corner, picture)}});
        for (std::size_t i = 0; i < corners.size(); ++i)
            m.triangles.push_back(static_cast<std::uint16_t>(i));
        return m;
    }
    void Flat(const Three& a, const Three& b, const Three& c, const Three& d) // Around.
    {
        const Corner at[4] = {{{a[0], a[1], a[2]}, {0, 0}},
                              {{b[0], b[1], b[2]}, {1, 0}},
                              {{c[0], c[1], c[2]}, {1, 1}},
                              {{d[0], d[1], d[2]}, {0, 1}}};
        for (const int i : {0, 1, 2, 0, 2, 3})
            corners.push_back(at[i]);
    }
    void Box(const Three& low, const Three& high)
    {
        const auto at = [&](int i)
        { return Three{i & 1 ? high[0] : low[0], i & 2 ? high[1] : low[1], i & 4 ? high[2] : low[2]}; };
        const int sides[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
        for (const auto& s : sides)
            Flat(at(s[0]), at(s[1]), at(s[2]), at(s[3]));
    }
    void Ball(const Three& middle, const Three& half, int parts = 16)
    {
        const auto at = [&](int i, int k)
        {
            const float round = 360 * DEGREE * static_cast<float>(i) / static_cast<float>(parts);
            const float up = 180 * DEGREE * (static_cast<float>(k) / static_cast<float>(parts / 2) - 0.5f);
            return Three{middle[0] + half[0] * std::cos(up) * std::cos(round),
                         middle[1] + half[1] * std::cos(up) * std::sin(round), middle[2] + half[2] * std::sin(up)};
        };
        for (int i = 0; i < parts; ++i)
            for (int k = 0; k < parts / 2; ++k)
                Flat(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1));
    }
};

struct World
{
    std::uint32_t width = 320, height = 180;
    float eye[3] = {0, -300, 200};
    float heading = 0, down = 20, high = 69; // Degrees.
    std::vector<Piece> pieces;
    std::vector<Person> persons; // In the world.
    Around around{};             // In the world too, without the eye.
    unsigned most = 10;
    Look look;
    bool himself = false;
    bool fog = false;
    float fogFrom = 0, fogTo = 1000;
    Three fogColour = {0.5f, 0.6f, 0.7f};
};

struct Picture
{
    bool good = false;
    std::vector<Three> before, after; // The colours without and with the shadows of people.
    std::vector<Four> deep;           // The depth, as the shader reads it.
    std::vector<Three> place;         // In the world.
    std::vector<int> piece;           // -1: nothing.
    std::vector<float> fog;
    std::vector<Thrown> thrown; // Around the eye.
};

inline float Dot(const Three& a, const Three& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// To the screen, from places around the eye.
inline void SetView(float (&m)[4][4], const World& w)
{
    const float sh = std::sin(w.heading * DEGREE), ch = std::cos(w.heading * DEGREE);
    const float sd = std::sin(w.down * DEGREE), cd = std::cos(w.down * DEGREE);
    const float up = 1 / std::tan(w.high / 2 * DEGREE),
                side = up * static_cast<float>(w.height) / static_cast<float>(w.width);
    const float nearest = 5, farthest = 30000, a = farthest / (farthest - nearest);
    const float rows[4][4] = {{side * ch, -side * sh, 0, 0},
                              {up * sh * sd, up * ch * sd, up * cd, 0},
                              {a * sh * cd, a * ch * cd, -a * sd, -a * nearest},
                              {sh * cd, ch * cd, -sd, 0}};
    std::memcpy(m, rows, sizeof(rows));
}

// The same for places in the world.
inline void FromWorld(float (&m)[4][4], const float (&origin)[3])
{
    for (auto& row : m)
        row[3] -= row[0] * origin[0] + row[1] * origin[1] + row[2] * origin[2];
}

// For person.vert, which reads no corners: only that there are three.
inline card::Mesh ThreeCorners()
{
    card::Mesh mesh = made::MeshOf(std::vector<Four>(3), {});
    mesh.triangles = {0, 1, 2};
    return mesh;
}

inline Picture DrawWorld(card::Card& card, const World& w, float seconds = 1)
{
    Picture p;
    std::string error;
    const std::size_t pixels = std::size_t{w.width} * w.height;
    p.before.assign(pixels, {0.5f, 0.6f, 0.7f});
    p.place.assign(pixels, {});
    p.piece.assign(pixels, -1);
    p.fog.assign(pixels, 0);
    std::vector<Four> deep(pixels, Four{1, 0, 0, 0});

    // The world without shadows of people.
    float toScreen[4][4], here[4][4];
    SetView(toScreen, w);
    std::memcpy(here, toScreen, sizeof(here));
    FromWorld(here, w.eye);
    Numbers numbers{};
    std::memcpy(numbers.toScreen, here, sizeof(here));
    numbers.cutOff = 0.5f;
    for (std::size_t i = 0; i < w.pieces.size(); ++i)
    {
        const Piece& piece = w.pieces[i];
        if (piece.veil > 0)
            continue;
        const card::Mesh mesh = piece.Mesh();
        std::vector<float> depth;
        if (!made::Good(
                card.Render(w.width, w.height, {0, 0, w.width, w.height},
                            {drawing::DrawOf(piece.holes ? Shape::Holes : Shape::Solid, mesh, numbers, piece.holes)},
                            nullptr, depth, error),
                error))
            return p;
        for (std::size_t k = 0; k < pixels; ++k)
            if (depth[k] < deep[k][0])
            {
                deep[k][0] = depth[k];
                p.piece[k] = static_cast<int>(i);
            }
    }
    const float nearest = 5, farthest = 30000;
    const auto placeOf = [&](std::size_t x, std::size_t y)
    {
        const float z = deep[y * w.width + x][0], far = farthest * nearest / (farthest - z * (farthest - nearest));
        const float across = (2 * static_cast<float>(x) / static_cast<float>(w.width) - 1) * far /
                             std::hypot(toScreen[0][0], toScreen[0][1]);
        const float up = 1 / std::tan(w.high / 2 * DEGREE);
        const float over = (1 - 2 * static_cast<float>(y) / static_cast<float>(w.height)) * far / up;
        const float wide = std::hypot(toScreen[0][0], toScreen[0][1]);
        Three at;
        for (std::size_t k = 0; k < 3; ++k)
            at[k] = w.eye[k] + across * toScreen[0][k] / wide + over * toScreen[1][k] / up + far * toScreen[3][k];
        p.fog[y * w.width + x] =
            w.fog ? std::min(
                        std::max(
                            (std::sqrt(
                                 std::pow((2 * static_cast<float>(x) / static_cast<float>(w.width) - 1) * far, 2.0f) +
                                 std::pow((1 - 2 * static_cast<float>(y) / static_cast<float>(w.height)) * far, 2.0f) +
                                 far * far) -
                             w.fogFrom) /
                                (w.fogTo - w.fogFrom),
                            0.0f),
                        1.0f)
                  : 0;
        return at;
    };
    for (std::size_t y = 0; y < w.height; ++y)
        for (std::size_t x = 0; x < w.width; ++x)
            if (p.piece[y * w.width + x] >= 0)
                p.place[y * w.width + x] = placeOf(x, y);
    const Three sun = {w.around.toSun[0], w.around.toSun[1], w.around.toSun[2]};
    for (std::size_t y = 0; y < w.height; ++y)
        for (std::size_t x = 0; x < w.width; ++x)
        {
            const std::size_t i = y * w.width + x;
            if (p.piece[i] < 0)
                continue;
            const std::size_t beside = x + 1 < w.width ? i + 1 : i - 1,
                              under = y + 1 < w.height ? i + w.width : i - w.width;
            float light = 0.9f;
            if (p.piece[beside] == p.piece[i] && p.piece[under] == p.piece[i])
            {
                Three a, b, n;
                for (std::size_t k = 0; k < 3; ++k)
                {
                    a[k] = (p.place[beside][k] - p.place[i][k]) * (beside > i ? 1.0f : -1.0f);
                    b[k] = (p.place[under][k] - p.place[i][k]) * (under > i ? 1.0f : -1.0f);
                }
                for (std::size_t k = 0; k < 3; ++k)
                    n[k] = b[(k + 1) % 3] * a[(k + 2) % 3] - b[(k + 2) % 3] * a[(k + 1) % 3];
                light = 0.4f + 0.6f * std::max(Dot(n, sun) / std::max(std::sqrt(Dot(n, n)), 1e-9f), 0.0f);
            }
            for (std::size_t k = 0; k < 3; ++k)
                p.before[i][k] = w.pieces[static_cast<std::size_t>(p.piece[i])].colour[k] * light * (1 - p.fog[i]) +
                                 w.fogColour[k] * p.fog[i];
        }
    p.after = p.before;

    // Around the eye, as README.md advises.
    std::vector<Person> persons = w.persons;
    std::vector<PullingLamp> lamps(w.around.lamps, w.around.lamps + w.around.lampCount);
    Around around = w.around;
    for (int k = 0; k < 3; ++k)
    {
        for (Person& person : persons)
            person.middle[k] -= w.eye[k];
        for (PullingLamp& lamp : lamps)
            lamp.place[k] -= w.eye[k];
        around.player[k] -= w.eye[k];
        around.eye[k] = 0;
    }
    around.lamps = lamps.data();
    Throwers throwers;
    Thrown thrown[MOST_SLOTS];
    const std::uint32_t count = throwers.Choose(persons.data(), persons.size(), around, w.most, seconds, thrown);
    p.thrown.assign(thrown, thrown + count);

    const card::Picture world = made::PictureOf(w.width, w.height, deep);
    const card::Mesh three = ThreeCorners();
    std::vector<float> memory(4 * 64);
    for (const Thrown& t : p.thrown)
    {
        if (!(t.strength > 0))
            continue;
        // His outline.
        Numbers outlined{};
        SetOutline(outlined.toScreen, t);
        FromWorld(outlined.toScreen, w.eye);
        std::vector<card::Mesh> meshes;
        meshes.reserve(w.pieces.size());
        std::vector<card::Draw> solid, veils;
        for (const Piece& piece : w.pieces)
        {
            if (piece.person != static_cast<int>(t.person))
                continue;
            meshes.push_back(piece.Mesh());
            outlined.cutOff = piece.veil > 0 ? piece.veil : 0.5f;
            const bool pictured = piece.holes || piece.veil > 0;
            static const card::Picture full = made::OneDot({0, 0, 0, 1});
            card::Draw d = drawing::DrawOf(pictured ? Shape::Holes : Shape::Solid, meshes.back(), outlined,
                                           piece.holes ? piece.holes : &full);
            if (!pictured)
                d.pictures.clear();
            if (piece.veil > 0)
            {
                d.pixel = "veil.frag";
                d.constant = 0;
                d.laid = card::Laid::Darkens;
                d.writesDepth = false;
            }
            (piece.veil > 0 ? veils : solid).push_back(d);
        }
        const std::uint32_t side = w.look.side;
        const auto four = [&](const std::vector<float>& from, std::size_t each)
        {
            std::vector<Four> dots(std::size_t{side} * side);
            for (std::size_t i = 0; i < dots.size(); ++i)
                dots[i][0] = from[i * each];
            return made::PictureOf(side, side, dots);
        };
        std::vector<float> depth(std::size_t{side} * side, 1.0f), through(depth.size() * 3, 1.0f), unused;
        const float all = 1;
        if (!solid.empty() &&
            !made::Good(card.Render(side, side, {0, 0, side, side}, solid, nullptr, depth, error), error))
            return p;
        if (!veils.empty() &&
            !made::Good(card.Render(side, side, {0, 0, side, side}, veils, &through, unused, error, nullptr, &all),
                        error))
            return p;
        card::Picture outline = four(depth, 1), veil = four(through, 3);
        outline.repeats = veil.repeats = false;

        // And laid on the picture.
        PersonRows rows(memory.data(), memory.size() * 4);
        Light light{};
        std::copy(w.fogColour.begin(), w.fogColour.end(), light.fog);
        SetFog(light, w.fogFrom, w.fogTo);
        Look look = w.look;
        look.veils = !veils.empty();
        PersonNumbers shadow{};
        shadow.shadow = rows.Put(ShadowOf(t, toScreen, look));
        shadow.light = w.fog ? rows.Put(light) : NONE;
        const Part part = PartOf(t, toScreen, ViewportFor(0, 0, w.width, w.height));
        for (const On on : {On::Things, On::Ground, On::Himself})
        {
            if (on == On::Himself && !w.himself)
                continue;
            shadow.on = on;
            card::Draw d;
            d.vertex = "person.vert";
            d.pixel = "person.frag";
            d.mesh = &three;
            d.numbers = made::BytesOf(shadow);
            d.rows = memory;
            d.pictures = {&world, &outline, look.veils ? &veil : nullptr};
            std::vector<float> colour, alpha;
            if (!made::Good(
                    card.Render(w.width, w.height, {0, 0, w.width, w.height}, {d}, &colour, unused, error, &alpha),
                    error))
                return p;
            for (std::size_t i = 0; i < pixels; ++i)
            {
                if (colour[3 * i] < 0 || p.piece[i] < 0)
                    continue;
                const Piece& piece = w.pieces[static_cast<std::size_t>(p.piece[i])];
                const std::uint8_t mark = piece.person < 0                             ? piece.mark
                                          : piece.person == static_cast<int>(t.person) ? MarkOf(t)
                                                                                       : MARK_NONE;
                if (mark != (on == On::Himself ? MarkOf(t) : on == On::Ground ? MARK_GROUND : MARK_THING))
                    continue;
                const auto x = static_cast<std::int32_t>(i % w.width), y = static_cast<std::int32_t>(i / w.width);
                if (x < part.x || y < part.y || x >= part.x + static_cast<std::int32_t>(part.width) ||
                    y >= part.y + static_cast<std::int32_t>(part.height))
                {
                    std::printf("%d, %d gets darker, but is not in the part that he can darken\n", x, y);
                    return p;
                }
                for (std::size_t k = 0; k < 3; ++k)
                    p.after[i][k] = colour[3 * i + k] + p.after[i][k] * alpha[i];
            }
        }
    }
    p.deep = deep;
    p.good = true;
    return p;
}

// Somebody of the usual size, who stands with his feet at a place.
inline void Stand(World& w, float x, float y, float z, const Three& colour = {0.5f, 0.35f, 0.25f}, float size = 1)
{
    const int number = static_cast<int>(w.persons.size());
    const auto at = [&](float a, float b, float c) { return Three{x + size * a, y + size * b, z + size * c}; };
    Piece body, head;
    body.person = head.person = number;
    body.colour = colour;
    head.colour = {0.8f, 0.6f, 0.5f};
    for (const float s : {-1.0f, 1.0f})
    {
        body.Box(at(std::min(2 * s, 11 * s), -5, 0), at(std::max(2 * s, 11 * s), 6, 62));
        body.Box(at(std::min(15 * s, 22 * s), -4, 55), at(std::max(15 * s, 22 * s), 4, 106));
    }
    body.Box(at(-14, -7, 60), at(14, 7, 108));
    head.Ball(at(0, 0, 118), {size * 8, size * 9, size * 11});
    w.pieces.push_back(body);
    w.pieces.push_back(head);
    w.persons.push_back({static_cast<std::uint64_t>(number + 1),
                         {x, y, z + size * 64.5f},
                         {size * 22, size * 9, size * 65},
                         0,
                         false,
                         true});
}

inline void Shine(World& w, float heading, float up, float light = 3)
{
    w.around.toSun[0] = std::sin(heading * DEGREE) * std::cos(up * DEGREE);
    w.around.toSun[1] = std::cos(heading * DEGREE) * std::cos(up * DEGREE);
    w.around.toSun[2] = std::sin(up * DEGREE);
    for (float& part : w.around.sunColour)
        part = light / 3;
}
} // namespace people

#endif
