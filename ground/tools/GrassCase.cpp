// Draws what the describing side recorded of grass once more, on a graphics card, each tuft once with all its copies.
// The recordings come from the game and are not in this repository.
//
//   grass_case draw CASE RESULT SEEN    the piece of the picture that the case names, as floats, and where the vertex
//   half puts each
//                                       corner that the case has
//   grass_case light LIGHT RESULT       the single points of light.json, eight numbers each: where the corner lands,
//   red, green, blue,
//                                       and the alpha
//   grass_case crowns POINTS RESULT     the ones of crown-shadow.json: seven numbers for each, see CrownCase.h
//   grass_case time CASE...             microseconds on the card for one draw, also without its shadow of tree crowns
//   grass_case field CASE               178 draws of 228 tufts each, all around the eye, in one pass
#include "CrownCase.h"
#include "septim/ground/Grass.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace septim::ground;
using namespace recording;

namespace
{
constexpr std::uint32_t WRITTEN = 14; // Numbers that a "seen_" vertex half gives for a corner.

card::Mesh MeshOf(const std::vector<Copy>& copies)
{
    return made::MeshOf(copies, {{COPY_PLACE, 3, offsetof(Copy, place)},
                                 {COPY_TURN, card::SIGNED_16, offsetof(Copy, turn)},
                                 {COPY_SIZE, card::PARTS_16, offsetof(Copy, size)},
                                 {COPY_LIGHT, card::SIGNED_8, offsetof(Copy, slope)}});
}

Copy CopyOf(const json::Value& from)
{
    Stands s{};
    Fill(s.place, from["place"]);
    Fill(s.right, from["right"]);
    Fill(s.up, from["up"]);
    Fill(s.slope, from["facing"]);
    s.wide = from["size"].list.at(0).Float();
    s.high = from["size"].list.at(1).Float();
    s.brightness = from["brightness"].Float();
    s.late = from["late"].Float();
    return Pack(s);
}

void PutLight(const json::Value& n, GrassNumbers& numbers, Rows& rows)
{
    Light light{};
    Fill(light.sky, n["sky light"]);
    Fill(light.sun, n["sun light"]);
    const json::Value& fog = n["fog"];
    if (!fog.list.empty())
    {
        Fill(light.fog, fog["colour"]);
        SetFog(light, fog["near end"].Float(), fog["far end"].Float());
        numbers.has |= FOG;
    }
    numbers.light = rows.Put(light);
}

Grass GrassOf(const json::Value& n)
{
    Grass g{};
    Fill(g.sunWay, n["sun way"]);
    Fill(g.windWay, n["wind"]["way"]);
    g.windStrength = n["wind"]["strength"].Float();
    g.moment = n["wind"]["moment"].Float();
    const std::vector<json::Value>& f = n["fade"].list;
    SetFade(g, GameFade(f.at(0).Float()), GameFade(f.at(1).Float()), GameFade(f.at(2).Float()),
            GameFade(f.at(3).Float()));
    return g;
}

// The place that the camera sees nowhere: there across, up and the depth are all 0.
void FindEye(const GrassNumbers& numbers, float (&eye)[3])
{
    double m[3][4];
    const int from[3] = {0, 1, 3};
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 4; ++k)
            m[i][k] = numbers.toScreen[from[i]][k];
    const auto of = [&](int a, int b, int c)
    {
        const auto at = [&](int r, int k) { return k == 3 ? -m[r][3] : m[r][k]; };
        return at(0, a) * (at(1, b) * at(2, c) - at(1, c) * at(2, b)) -
               at(0, b) * (at(1, a) * at(2, c) - at(1, c) * at(2, a)) +
               at(0, c) * (at(1, a) * at(2, b) - at(1, b) * at(2, a));
    };
    const double whole = of(0, 1, 2);
    eye[0] = static_cast<float>(of(3, 1, 2) / whole);
    eye[1] = static_cast<float>(of(0, 3, 2) / whole);
    eye[2] = static_cast<float>(of(0, 1, 3) / whole);
}

struct Case : Recorded
{
    card::Mesh copies;
    card::Picture picture, mask, pattern;
    bool crowned = false;
    GrassNumbers numbers{};
    Grass grass{};
    std::vector<std::size_t> corners; // For each corner of the case, where the vertex half writes it down.

    bool Read(const std::string& path, std::string& error)
    {
        if (!Open(path, error))
            return false;
        if (c["kind"].text != "grass")
        {
            error = "no case of grass: " + path;
            return false;
        }
        const json::Value& n = c["numbers"];

        // The case repeats the tuft for each copy. Here it is there once: what differs in the number of the copy alone
        // is one corner.
        const std::vector<std::uint8_t> bytes = std::exchange(mesh.rows, {});
        const std::vector<std::uint16_t> triangles = std::exchange(mesh.triangles, {});
        const std::size_t rowBytes = mesh.rowBytes, copyAt = At("copy");
        if (copyAt + 4 != rowBytes)
        {
            error = "the number of the copy is not the last of a row";
            return false;
        }
        std::map<std::vector<std::uint8_t>, std::uint16_t> once;
        std::vector<std::uint16_t> tuft;
        std::vector<std::size_t> of;
        for (std::size_t at = 0; at < bytes.size(); at += rowBytes)
        {
            const auto first = bytes.begin() + static_cast<std::ptrdiff_t>(at);
            const std::vector<std::uint8_t> row(first, first + static_cast<std::ptrdiff_t>(copyAt));
            const auto found = once.emplace(row, static_cast<std::uint16_t>(once.size()));
            if (found.second)
                mesh.rows.insert(mesh.rows.end(), row.begin(), row.end());
            float copy;
            std::memcpy(&copy, &bytes[at + copyAt], 4);
            tuft.push_back(found.first->second);
            of.push_back(static_cast<std::size_t>(copy));
        }
        mesh.rowBytes = static_cast<std::uint32_t>(copyAt);
        for (std::size_t i = 0; i < tuft.size(); ++i)
            corners.push_back(of[i] * once.size() + tuft[i]);
        std::map<std::array<std::uint16_t, 3>, bool> known;
        for (std::size_t i = 0; i + 2 < triangles.size(); i += 3)
        {
            std::array<std::uint16_t, 3> t;
            for (std::size_t k = 0; k < 3; ++k)
                t[k] = tuft.at(triangles[i + k]);
            if (known.emplace(t, true).second)
                mesh.triangles.insert(mesh.triangles.end(), t.begin(), t.end());
        }
        Add("place", PLACE, 3);
        Add("picture place", PICTURE_PLACE, 2);
        Add("corner colour", CORNER_COLOUR, 4);
        std::vector<Copy> all;
        for (const json::Value& copy : n["copies"].list)
            all.push_back(CopyOf(copy));
        copies = MeshOf(all);

        FillRows(numbers.toScreen, n["to screen"]);
        numbers.cutOff = septim::common::CutOffFor(static_cast<std::uint8_t>(std::lround(c["cut-off"].number * 255)));
        draw.rows.assign(100, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        PutLight(n, numbers, rows);
        grass = GrassOf(n);
        FindEye(numbers, grass.eye);
        crowned = !n["crown shadow"].list.empty();
        if (crowned)
            SetCrowns(grass, rows.Put(crowns::Read(n["crown shadow"])));
        numbers.grass = rows.Put(grass);
        draw.numbers = BytesOf(numbers);

        if (!Take(c["pictures"]["colour"].text, picture, error))
            return false;
        picture.repeats = false;
        draw.pictures = {&picture};
        draw.copies = &copies;
        draw.vertex = "grass.vert";
        draw.pixel = "grass.frag";
        if (crowned)
        {
            if (!Take(c["pictures"]["crown mask"].text, mask, error) ||
                !Take(c["pictures"]["crown pattern"].text, pattern, error))
                return false;
            mask.repeats = false;
            draw.pictures = {&picture, &mask, &pattern};
            draw.pixel = "grass_crowns.frag";
        }
        draw.laid = card::Laid::Mixes;
        return true;
    }
};

int DrawOne(card::Card& card, char** words)
{
    Case one;
    std::string error;
    if (!one.Read(words[0], error))
        return Fail(error);
    std::vector<float> depth, colour, seen, all;
    card::Draw corners = one.draw;
    corners.vertex = "seen_grass.vert";
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &colour, depth, error) ||
        !card.Corners(corners, WRITTEN, all, error))
        return Fail(error);
    for (const std::size_t at : one.corners)
        seen.insert(seen.end(), all.begin() + static_cast<std::ptrdiff_t>(at * WRITTEN),
                    all.begin() + static_cast<std::ptrdiff_t>((at + 1) * WRITTEN));
    return Save(words[1], one.Cut(one.c["colours"], colour, 3)) && Save(words[2], seen) ? 0 : Fail("cannot write");
}

struct Row
{
    float place[3], picture[2], facing[3], colour[4];
};

card::Mesh MeshOf(const std::vector<Row>& rows)
{
    return made::MeshOf(rows, {{PLACE, 3, offsetof(Row, place)},
                               {PICTURE_PLACE, 2, offsetof(Row, picture)},
                               {FACING, 3, offsetof(Row, facing)},
                               {CORNER_COLOUR, 4, offsetof(Row, colour)}});
}

int LightAll(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no light.json");
    const std::vector<json::Value>& points = all["grass"].list;
    const std::uint32_t width = static_cast<std::uint32_t>(points.size());
    std::vector<card::Mesh> meshes(points.size()), copies(points.size());
    std::vector<card::Picture> pictures(points.size());
    // With all of the fading, and with none: a tuft that is gone lands nowhere and has no colour.
    std::vector<card::Draw> fading(points.size()), solid;
    std::vector<float> lands, seen, colour, alpha, other, depth, result;
    std::string error;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const json::Value& p = points[i];
        Row row{};
        Fill(row.place, p["corner"]);
        Fill(row.facing, p["corner facing"]);
        Fill(row.colour, p["corner colour"]);
        row.colour[3] = p["sway"].Float();
        meshes[i] = MeshOf(std::vector<Row>{row});
        meshes[i].triangles = {0, 0, 0};
        const Copy copy = CopyOf(p["copy"]);
        copies[i] = MeshOf(std::vector<Copy>{copy});
        Four dot = {0, 0, 0, 1};
        Fill(dot, p["colour"]);
        pictures[i] = OneDot(dot);

        card::Draw& draw = fading[i];
        draw.mesh = &meshes[i];
        draw.copies = &copies[i];
        draw.pictures = {&pictures[i]};
        draw.vertex = p["corner facing"].list.empty() ? "seen_grass.vert" : "seen_grass_own.vert";
        draw.pixel = "grass.frag";
        draw.points = true;
        draw.rows.assign(100, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        GrassNumbers numbers{};
        PutLight(p, numbers, rows);
        // The "distance" of the point, that counts the depth twice, put before the eye as a true one.
        double far = 0;
        for (std::size_t r = 0; r < 4; ++r)
            far += std::pow(p["lands"].list.at(r).number, 2);
        Grass grass = GrassOf(p);
        for (int k = 0; k < 3; ++k)
            grass.eye[k] = copy.place[k];
        grass.eye[2] += GameFade(static_cast<float>(std::sqrt(far)));
        numbers.grass = rows.Put(grass);
        SetFade(grass, 0, 0, 1e8f, 2e8f);
        const std::uint32_t whole = rows.Put(grass);

        // Where it lands, with its own camera.
        GrassNumbers own = numbers;
        FillRows(own.toScreen, p["to screen"]);
        own.grass = whole;
        card::Draw place = draw;
        place.numbers = BytesOf(own);
        if (!card.Corners(place, WRITTEN, seen, error))
            return Fail(error);
        lands.insert(lands.end(), seen.begin(), seen.begin() + 4);

        // Its colour on pixel i, as far away for the fog as that camera puts it.
        const double w = std::sqrt((far - std::pow(p["lands"].list.at(2).number, 2)) /
                                   (std::pow(2 * static_cast<double>(i) / width - 1, 2) + 2));
        numbers.toScreen[0][3] = static_cast<float>((2 * static_cast<double>(i) / width - 1) * w);
        numbers.toScreen[1][3] = numbers.toScreen[3][3] = static_cast<float>(w);
        draw.numbers = BytesOf(numbers);
        solid.push_back(draw);
        numbers.grass = whole;
        solid.back().numbers = BytesOf(numbers);
    }
    if (!card.Render(width, 1, {0, 0, width, 1}, solid, &colour, depth, error) ||
        !card.Render(width, 1, {0, 0, width, 1}, fading, &other, depth, error, &alpha))
        return Fail(error);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        result.insert(result.end(), lands.begin() + static_cast<std::ptrdiff_t>(4 * i),
                      lands.begin() + static_cast<std::ptrdiff_t>(4 * i + 4));
        result.insert(result.end(), colour.begin() + static_cast<std::ptrdiff_t>(3 * i),
                      colour.begin() + static_cast<std::ptrdiff_t>(3 * i + 3));
        result.push_back(depth[i] < 1 ? alpha[i] : 0);
    }
    return Save(to, result) ? 0 : Fail("cannot write");
}

// One corner for each, that stands where the point says that it lands.
int CrownsAll(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no crown-shadow.json");
    const std::vector<json::Value>& points = all["grass"].list;
    const std::size_t count = points.size() * crowns::LOOKS;
    const std::uint32_t width = static_cast<std::uint32_t>(count);
    std::vector<card::Mesh> meshes(count), copies(count);
    std::vector<card::Draw> draws(count);
    std::vector<crowns::Look> looks(count);
    std::vector<card::Picture> pictures(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const json::Value& p = points[i / crowns::LOOKS];
        looks[i] = crowns::LookOf(p, i % crowns::LOOKS);
        looks[i].mask.repeats = false;
        Four dot = {1, 1, 1, 1};
        Light light{};
        light.sun[0] = light.sun[1] = light.sun[2] = 1;
        if (i % crowns::LOOKS == 0)
        {
            Fill(dot, p["colour"]);
            Fill(light.sky, p["sky light"]);
            Fill(light.sun, p["sun on this corner"]);
        }
        pictures[i] = OneDot(dot);
        meshes[i] = MeshOf(std::vector<Row>{{{}, {}, {0, 0, 1}, {1, 1, 1, 0}}});
        meshes[i].triangles = {0, 0, 0};
        Stands stands{};
        Fill(stands.place, p["lands at"]);
        stands.right[0] = stands.up[2] = stands.slope[2] = 1;
        copies[i] = MeshOf(std::vector<Copy>{Pack(stands)});

        card::Draw& draw = draws[i];
        draw.mesh = &meshes[i];
        draw.copies = &copies[i];
        draw.pictures = {&pictures[i], &looks[i].mask, &looks[i].pattern};
        draw.vertex = "seen_grass.vert";
        draw.pixel = "grass_crowns.frag";
        draw.points = true;
        draw.rows.assign(100, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        GrassNumbers numbers{};
        LandOn(numbers.toScreen, i, width, {}, stands.place);
        numbers.light = rows.Put(light);
        Grass grass{};
        grass.sunWay[2] = 1;
        SetFade(grass, 0, 0, 1e8f, 2e8f);
        Crowns shadow = crowns::Read(p["crown shadow"]);
        if (i % crowns::LOOKS > 0)
            shadow.strength = 1; // Or a place would not be told in full.
        SetCrowns(grass, rows.Put(shadow));
        numbers.grass = rows.Put(grass);
        draw.numbers = BytesOf(numbers);
    }
    std::vector<float> colour, depth;
    std::string error;
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error))
        return Fail(error);
    return Save(to, crowns::Answers(colour)) ? 0 : Fail("cannot write");
}

int TimeOne(card::Card& card, const char* path)
{
    Case one;
    std::string error;
    std::vector<float> depth;
    double nanoseconds = 0;
    if (!one.Read(path, error) ||
        !card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, nullptr, depth, error) ||
        !card.Time(one.width, one.height, one.draw, true, nanoseconds, error))
        return Fail(error);
    const auto pixels = std::count_if(depth.begin(), depth.end(), [](float z) { return z < 1; });
    std::printf("%-20s %3zu triangles %3u copies %7ld pixels  %6.2f microseconds a draw\n", one.c["name"].text.c_str(),
                one.mesh.triangles.size() / 3, one.copies.Rows(), static_cast<long>(pixels), nanoseconds / 1000);
    if (one.crowned)
    {
        one.draw.pixel = "grass.frag";
        if (!card.Time(one.width, one.height, one.draw, true, nanoseconds, error))
            return Fail(error);
        std::printf("%-20s without the shadow of crowns %27.2f\n", "", nanoseconds / 1000);
    }
    return 0;
}

// As many tufts as the forest of the game has, in squares around the eye, on flat ground.
int TimeField(card::Card& card, const char* path)
{
    constexpr std::uint32_t WIDE = 1920, HIGH = 1080, DRAWS = 178, COPIES = 228;
    constexpr int ACROSS = 14;
    constexpr float SQUARE = 900;
    Case one;
    std::string error;
    if (!one.Read(path, error))
        return Fail(error);
    std::mt19937 chance(1);
    const auto between = [&](float low, float high)
    { return low + (high - low) * (static_cast<float>(chance() >> 8) / 16777216.0f); };

    // The eye at 0, 0, 130 looks north, a little down.
    GrassNumbers numbers = one.numbers;
    const float across = 1.3032f, high = across * WIDE / HIGH, down = 0.1f, flat = 1 / std::sqrt(1 + down * down);
    const float ahead[4] = {0, flat, -down * flat, 130 * down * flat}, up[4] = {0, down * flat, flat, -130 * flat};
    for (int k = 0; k < 4; ++k)
    {
        numbers.toScreen[0][k] = k == 0 ? across : 0;
        numbers.toScreen[1][k] = high * up[k];
        numbers.toScreen[2][k] = 1.0001f * ahead[k] - (k == 3 ? 10.0f : 0.0f);
        numbers.toScreen[3][k] = ahead[k];
    }
    Grass grass = one.grass;
    grass.eye[0] = grass.eye[1] = 0;
    grass.eye[2] = 130;
    std::vector<float> shared(1000);
    Rows rows(shared.data(), shared.size() * 4);
    PutLight(one.c["numbers"], numbers, rows);
    numbers.grass = rows.Put(grass);

    std::vector<card::Mesh> copies(DRAWS);
    std::vector<card::Draw> draws;
    std::vector<std::pair<float, std::size_t>> order;
    for (std::uint32_t i = 0; i < DRAWS; ++i)
    {
        const float left = SQUARE * static_cast<float>(static_cast<int>(i) % ACROSS - ACROSS / 2),
                    below = SQUARE * static_cast<float>(static_cast<int>(i) / ACROSS - 13 / 2);
        std::vector<Copy> all;
        for (std::uint32_t k = 0; k < COPIES; ++k)
        {
            Stands s{};
            s.place[0] = left + between(0, SQUARE);
            s.place[1] = below + between(0, SQUARE);
            const float turn = between(0, 6.283f);
            s.right[0] = std::cos(turn);
            s.right[1] = std::sin(turn);
            s.up[2] = s.slope[2] = 1;
            s.wide = s.high = between(0.5f, 1.5f);
            s.brightness = between(0.3f, 0.97f);
            s.late = between(0, 1);
            all.push_back(Pack(s));
        }
        copies[i] = MeshOf(all);
        order.push_back({std::hypot(left + SQUARE / 2, below + SQUARE / 2), i});
    }
    for (const bool nearFirst : {false, true})
    {
        if (nearFirst)
            std::sort(order.begin(), order.end());
        draws.clear();
        for (const auto& [far, i] : order)
        {
            card::Draw draw = one.draw;
            draw.copies = &copies[i];
            draw.rows.clear();
            draw.sharedRows = &shared;
            draw.numbers = BytesOf(numbers);
            draws.push_back(draw);
        }
        for (const card::Laid laid : {card::Laid::Mixes, card::Laid::Covers})
        {
            for (card::Draw& draw : draws)
                draw.laid = laid;
            card::Spent spent;
            std::vector<float> depth;
            if (!card.TimeAll(WIDE, HIGH, draws, spent, error) ||
                !card.Render(WIDE, HIGH, {0, 0, WIDE, HIGH}, draws, nullptr, depth, error))
                return Fail(error);
            const auto pixels = std::count_if(depth.begin(), depth.end(), [](float z) { return z < 1; });
            std::printf("%u draws of %u copies, %zu triangles, %-10s %-6s %7ld pixels  card %6.0f  processor %4.0f "
                        "microseconds\n",
                        DRAWS, COPIES, one.mesh.triangles.size() / 3, nearFirst ? "near first" : "any order",
                        laid == card::Laid::Mixes ? "mixed" : "solid", static_cast<long>(pixels), spent.card / 1000,
                        spent.processor / 1000);
        }
    }
    return 0;
}
} // namespace

int main(int count, char** words)
{
    const std::string what = count > 1 ? words[1] : "";
    std::string error;
    const auto card = card::Card::Find(SHADERS_COMPILED, error);
    if (!card)
        return Fail(error);
    if (what == "draw" && count == 5)
        return DrawOne(*card, words + 2);
    if (what == "light" && count == 4)
        return LightAll(*card, words[2], words[3]);
    if (what == "crowns" && count == 4)
        return CrownsAll(*card, words[2], words[3]);
    if (what == "time" && count > 2)
    {
        for (int i = 2; i < count; ++i)
            if (TimeOne(*card, words[i]))
                return 1;
        return 0;
    }
    if (what == "field" && count == 3)
        return TimeField(*card, words[2]);
    return Fail(
        "grass_case draw CASE RESULT SEEN, light LIGHT RESULT, crowns POINTS RESULT, time CASE... or field CASE");
}
