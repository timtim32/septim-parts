// Draws recorded draws of the describing side on the graphics card, for compare_cases.py to judge.
//     sky_case draw CASE RESULT SEEN
//         RESULT: red, green, blue and "hides" of the pixels that the case names. SEEN: what the vertex half gives for
//         each corner. Both plain floats.
//     sky_case points POINTS RESULT
//         The single points of sky.json: red, green, blue, alpha and, of a drop, its place; seven floats each.
//     sky_case time CASE...
//         The time on the card for one draw of each.
#include "Card.h"
#include "Recording.h"
#include "septim/sky/Sky.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

using namespace septim::sky;
using namespace recording;

namespace
{
constexpr std::uint32_t DOME_FLOATS = 8, OTHER_FLOATS = 7; // What a vertex half gives for a corner.

// Everything but "to screen", from the numbers of a case or of a point.
DomeNumbers DomeOf(const json::Value& n)
{
    DomeNumbers numbers{};
    float horizon[3] = {}, low[3] = {}, high[3] = {};
    Fill(horizon, n["near the horizon"]);
    Fill(low, n["low"]);
    Fill(high, n["high"]);
    SetColours(numbers, horizon, low, high, n["brightness"].Float());
    return numbers;
}

PictureNumbers PictureOf(const json::Value& n, bool stars)
{
    PictureNumbers numbers{};
    float tint[3] = {};
    Fill(tint, n["tint"]);
    SetTint(numbers, tint, stars ? 1 : n["brightness"].Float());
    numbers.solid = n["solid"].Float();
    numbers.second = n["share of second"].Float();
    numbers.movesUpBy = n["moves up by"].Float();
    if (stars)
    {
        float row[4] = {0, 0, 1, 0}; // A point is given by its height.
        Fill(row, n["height row"]);
        SetFade(numbers, row, n["fades in from"].Float());
    }
    return numbers;
}

Drops DropsOf(const json::Value& n)
{
    Drops drops{};
    float low[3] = {}, high[3] = {}, eye[3] = {}, up[3] = {};
    double moved[3] = {};
    Fill(low, n["box low"]);
    Fill(high, n["box high"]);
    for (std::size_t i = 0; i < 3; ++i)
        moved[i] = n["speed"].list.at(i).number * n["seconds"].number;
    SetBox(drops, low, high, moved);
    for (int i = 0; i < 3; ++i)
        if (moved[i] == 0)
            Mirror(drops, i);
    Fill(eye, n["eye"]);
    Fill(up, n["up of the view"]);
    if (n["stands upright"].number != 0)
        StandUpright(drops, eye);
    else
        FaceEye(drops, eye, up);
    if (n["turns"].number != 0)
        SetTurned(drops, n["turns"].number * n["seconds"].number);
    Fill(drops.skyLight, n["sky light"]);
    return drops;
}

void GiveDrops(card::Draw& draw, DropsNumbers numbers, const Drops& drops)
{
    draw.rows.assign(sizeof(drops) / 4, 0.0f);
    Rows rows(draw.rows.data(), draw.rows.size() * 4);
    numbers.drops = rows.Put(drops);
    draw.numbers = BytesOf(numbers);
}

struct Case
{
    json::Value c;
    card::Mesh mesh;
    card::Picture pictures[2];
    card::Draw draw;
    std::uint32_t width = 0, height = 0, floats = OTHER_FLOATS; // Of the whole picture; for a corner.

    bool Read(const std::string& path, std::string& error)
    {
        if (!json::Reader::Read(Load(path), c))
        {
            error = "no case: " + path;
            return false;
        }
        width = Whole(c["screen"].list.at(0));
        height = Whole(c["screen"].list.at(1));
        mesh.rows = FromHex(c["rows"].text);
        mesh.rowBytes = Whole(c["row_bytes"]);
        mesh.strip = c["strip"].number != 0;
        for (const json::Value& t : c["triangles"].list)
            mesh.triangles.push_back(static_cast<std::uint16_t>(t.number));
        Add("place", PLACE, 3);
        const json::Value& n = c["numbers"];
        const std::string kind = c["kind"].text;
        if (kind == "dome")
        {
            Add("corner colour", CORNER_COLOUR, 4);
            floats = DOME_FLOATS;
            Give("dome", DomeOf(n));
        }
        else if (kind == "picture" || kind == "stars")
        {
            Add("picture place", PICTURE_PLACE, 2);
            Add("corner colour", CORNER_COLOUR, 4);
            Give("picture", PictureOf(n, kind == "stars"));
        }
        else
        {
            Add("picture place", PICTURE_PLACE, 2);
            Add("start", START, 3);
            Give("drops", DropsNumbers{});
            DropsNumbers numbers;
            std::memcpy(&numbers, draw.numbers.data(), sizeof(numbers));
            GiveDrops(draw, numbers, DropsOf(n));
            draw.writesDepth = false; // Drops do not hide each other. The sky does write it: then it can be checked.
        }
        draw.laid = c["laid"].text == "adds" ? card::Laid::AddsByAlpha : card::Laid::Mixes;
        draw.backs = c["sides"].text != "front";
        draw.mesh = &mesh;

        const std::size_t slash = path.find_last_of("/\\");
        const std::string folder = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/";
        const std::string first = c["pictures"]["first"].text, second = c["pictures"]["second"].text;
        if (!first.empty() &&
            !(One(folder + first, 0, error) && One(folder + (second.empty() ? first : second), 1, error)))
            return false;
        return true;
    }

private:
    void Add(const char* name, std::uint32_t location, std::uint32_t count)
    {
        mesh.values.push_back({location, count, Whole(c["values"][name].list.at(0))});
    }
    template <class T> void Give(const char* shape, T numbers)
    {
        for (std::size_t r = 0; r < 4; ++r)
            Fill(numbers.toScreen[r], c["numbers"]["to screen"].list.at(r));
        draw.numbers = BytesOf(numbers);
        draw.vertex = std::string(shape) + ".vert";
        draw.pixel = std::string(shape) + ".frag";
    }
    bool One(const std::string& path, std::size_t which, std::string& error)
    {
        card::Picture& p = pictures[which];
        if (!LoadPicture(path, p))
        {
            error = "no picture " + path;
            return false;
        }
        p.repeats = c["repeats"].number != 0;
        draw.pictures.push_back(&p);
        return true;
    }
};

int DrawOne(card::Card& card, char** words)
{
    Case one;
    std::string error;
    if (!one.Read(words[0], error))
        return Fail(error);
    // Over two grounds: how much of the ground is left tells how much the draw hides.
    const float grounds[2] = {-1, -2};
    std::vector<float> over[2], depth, seen, piece;
    for (int i = 0; i < 2; ++i)
        if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &over[i], depth, error,
                         nullptr, &grounds[i]))
            return Fail(error);
    card::Draw corners = one.draw;
    corners.vertex = "seen_" + corners.vertex;
    if (!card.Corners(corners, one.floats, seen, error))
        return Fail(error);
    const json::Value& c = one.c["colours"];
    for (std::uint32_t y = 0; y < Whole(c["height"]); ++y)
        for (std::uint32_t x = 0; x < Whole(c["width"]); ++x)
        {
            const std::size_t row = Whole(c["y"]) + std::size_t{y} * Whole(c["every"]);
            const std::size_t at = 3 * (row * one.width + Whole(c["x"]) + std::size_t{x} * Whole(c["every"]));
            const float left = over[0].at(at) - over[1].at(at);
            for (std::size_t k = 0; k < 3; ++k)
                piece.push_back(over[0].at(at + k) + left);
            piece.push_back(1 - left);
        }
    if (one.c["kind"].text != "rain" && one.c["kind"].text != "snow")
        for (const float z : depth)
            if (z < 1 || z > 1)
                return Fail("the sky does not stand at the far end");
    return Save(words[1], piece) && Save(words[2], seen) ? 0 : Fail("cannot write");
}

// Each point is a corner of its own that lands on one pixel, and goes through both halves as they are.
int AllPoints(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no sky.json");
    struct Row
    {
        float place[3], picturePlace[2], corner[4], start[3];
    };
    struct Point
    {
        const json::Value* p;
        std::string group;
    };
    std::vector<Point> points;
    for (const char* group : {"colours", "pictures", "stars", "drops"})
        for (const json::Value& p : all[group].list)
            points.push_back({&p, group});
    const std::uint32_t width = static_cast<std::uint32_t>(points.size());
    std::vector<card::Mesh> meshes(points.size());
    std::vector<card::Picture> pictures(2 * points.size());
    std::vector<card::Draw> draws(points.size());
    std::vector<float> result(7 * points.size());
    std::string error;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const json::Value& p = *points[i].p;
        const std::string& group = points[i].group;
        const bool dome = group == "colours", drop = group == "drops", stars = group == "stars";
        Row row{};
        row.corner[3] = 1;
        Fill(row.corner, p["corner colour"]);
        row.place[2] = p["height"].Float();
        Fill(row.place, p["corner"]);
        Fill(row.start, p["start"]);
        card::Mesh& mesh = meshes[i];
        mesh.rowBytes = sizeof(row);
        mesh.rows = BytesOf(row);
        mesh.values.push_back({PLACE, 3, offsetof(Row, place)});
        if (!dome)
            mesh.values.push_back({PICTURE_PLACE, 2, offsetof(Row, picturePlace)});
        mesh.values.push_back(drop ? card::Value{START, 3, offsetof(Row, start)}
                                   : card::Value{CORNER_COLOUR, 4, offsetof(Row, corner)});

        const char* const names[2] = {drop || stars ? "picture" : "first", "second"};
        for (std::size_t k = 0; k < 2; ++k)
        {
            float four[4] = {1, 1, 1, 1};
            Fill(four, p[names[k]]);
            pictures[2 * i + k] = OneDot(four);
        }
        // Every place lands on pixel i.
        const float toScreen[4][4] = {{0, 0, 0, 2 * static_cast<float>(i) / static_cast<float>(width) - 1},
                                      {0, 0, 0, 1},
                                      {0, 0, 0, 0},
                                      {0, 0, 0, 1}};
        const auto on = [&](auto numbers)
        {
            std::memcpy(numbers.toScreen, toScreen, sizeof(toScreen));
            return numbers;
        };
        card::Draw& draw = draws[i];
        const std::string shape = dome ? "dome" : drop ? "drops" : "picture";
        draw.vertex = "seen_" + shape + ".vert";
        draw.pixel = shape + ".frag";
        draw.points = true;
        draw.mesh = &mesh;
        draw.pictures = {&pictures[2 * i], &pictures[2 * i + 1]};
        if (dome)
            draw.numbers = BytesOf(on(DomeOf(p)));
        else if (!drop)
            draw.numbers = BytesOf(on(PictureOf(p, stars)));
        else
        {
            const Drops drops = DropsOf(p);
            DropsNumbers same{};
            for (std::size_t k = 0; k < 4; ++k)
                same.toScreen[k][k] = 1;
            GiveDrops(draw, same, drops);
            std::vector<float> seen;
            if (!card.Corners(draw, OTHER_FLOATS, seen, error))
                return Fail(error);
            std::copy(seen.begin(), seen.begin() + 3, result.begin() + static_cast<std::ptrdiff_t>(7 * i + 4));
            GiveDrops(draw, on(same), drops);
        }
    }
    std::vector<float> colour, depth, alpha;
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error, &alpha))
        return Fail(error);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        std::copy(&colour[3 * i], &colour[3 * i] + 3, &result[7 * i]);
        result[7 * i + 3] = alpha[i];
    }
    return Save(to, result) ? 0 : Fail("cannot write");
}

int TimeOne(card::Card& card, const char* path)
{
    Case one;
    std::string error;
    card::Spent spent;
    // Fifty times in a pass, laid as the case says: one alone is too short for the clock.
    if (!one.Read(path, error) ||
        !card.TimeAll(one.width, one.height, std::vector<card::Draw>(50, one.draw), spent, error))
        return Fail(error);
    std::printf("%-20s %6u corners  %7.1f microseconds a draw\n", one.c["name"].text.c_str(), one.mesh.Rows(),
                spent.card / 50 / 1000);
    return 0;
}
} // namespace

int main(int count, char** words)
{
    const std::string what = count > 1 ? words[1] : "";
    std::string error;
    const auto card = card::Card::Find(SKY_COMPILED, error);
    if (!card)
        return Fail(error);
    if (what == "draw" && count == 5)
        return DrawOne(*card, words + 2);
    if (what == "points" && count == 4)
        return AllPoints(*card, words[2], words[3]);
    if (what == "time" && count > 2)
    {
        for (int i = 2; i < count; ++i)
            if (TimeOne(*card, words[i]))
                return 1;
        return 0;
    }
    return Fail("sky_case draw CASE RESULT SEEN, sky_case points POINTS RESULT, or sky_case time CASE...");
}
