// Draws recorded draws of the describing side on the graphics card, for compare_cases.py to judge.
//     overlays_case draw CASE RESULT SEEN
//         RESULT: the piece that the case names, three floats a pixel, -1 where nothing was drawn. SEEN: what the
//         vertex half gives for each corner. Both plain floats.
//     overlays_case points POINTS RESULT
//         The single points of small things in light.json: red, green, blue, alpha.
//     overlays_case time CASE...
//         The time on the card for one draw of each.
#include "Card.h"
#include "Recording.h"
#include "septim/overlays/Overlays.h"

#include <cstddef>
#include <cstdio>
#include <cstring>

using namespace septim::overlays;
using namespace recording;

namespace
{
constexpr std::uint32_t SMALL_FLOATS = 10; // What the vertex half gives for a corner.

// Everything of a small thing but "to screen", from the numbers of a case or of a point.
void GiveSmall(card::Draw& draw, SmallNumbers numbers, const json::Value& n, bool cornerColours, bool facing)
{
    Small small;
    Fill(small.ownColour, n["own colour"]);
    small.solid = n["solid"].Float();
    Fill(small.sunWay, n["sun way"]);
    for (std::size_t i = 0; i < n["picture turned"].list.size() && i < 2; ++i)
        Fill(small.pictureTurned[i], n["picture turned"].list[i]);
    Light light{};
    Fill(light.sky, n["sky"]);
    Fill(light.sun, n["sun"]);
    draw.rows.assign((sizeof(small) + sizeof(light)) / 4, 0.0f);
    Rows rows(draw.rows.data(), draw.rows.size() * 4);
    numbers.small = rows.Put(small);
    if (facing && !n["sun"].list.empty())
        numbers.light = rows.Put(light);
    numbers.has = (cornerColours ? CORNER_COLOURS : 0) | (n["lit"].number != 0 ? LIT : 0) |
                  (n["picture turned"].list.empty() ? 0 : PICTURE_TURNED);
    draw.numbers = BytesOf(numbers);
}

struct Case
{
    json::Value c;
    card::Mesh mesh;
    card::Picture picture;
    card::Draw draw;
    std::uint32_t width = 0, height = 0; // Of the whole picture.

    bool Read(const std::string& path, std::string& error)
    {
        if (!json::Reader::Read(Load(path), c) || c["kind"].text != "small thing")
        {
            error = "no small thing: " + path;
            return false;
        }
        width = Whole(c["screen"].list.at(0));
        height = Whole(c["screen"].list.at(1));
        const json::Value& n = c["numbers"];
        mesh.rows = FromHex(c["rows"].text);
        mesh.rowBytes = Whole(c["row_bytes"]);
        mesh.strip = c["strip"].number != 0;
        for (const json::Value& t : c["triangles"].list)
            mesh.triangles.push_back(static_cast<std::uint16_t>(t.number));
        const bool colours = Has("corner colour"), facing = Has("facing");
        if (colours)
            WidenColours();
        mesh.values = {{PLACE, 3, At("place")},
                       {PICTURE_PLACE, 2, At("picture place")},
                       {FACING, 3, At(facing ? "facing" : "place")},
                       {CORNER_COLOUR, 4, colours ? mesh.rowBytes - 16 : 0}};
        SmallNumbers numbers{};
        for (std::size_t r = 0; r < 4; ++r)
            Fill(numbers.toScreen[r], n["to screen"].list.at(r));
        const bool holes = c["cut-off"].kind == json::Value::Kind::Number;
        numbers.cutOff = CutOffFor(static_cast<std::uint8_t>(c["cut-off"].number));
        GiveSmall(draw, numbers, n, colours, facing);
        draw.vertex = "small.vert";
        draw.pixel = holes ? "small_holes.frag" : "small.frag";
        const std::string laid = c["laid"].text;
        draw.laid = laid == "adds"       ? card::Laid::AddsByAlpha
                    : laid == "adds all" ? card::Laid::Adds
                    : laid == "mixes"    ? card::Laid::Mixes
                                         : card::Laid::Covers;
        draw.backs = c["sides"].text != "front";
        draw.writesDepth = c["nearest only"].number != 0;
        draw.mesh = &mesh;

        const std::size_t slash = path.find_last_of("/\\");
        const std::string file = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/" +
                                 c["pictures"]["colour"].text;
        if (!LoadPicture(file, picture))
        {
            error = "no picture " + file;
            return false;
        }
        picture.repeats = c["repeats"]["colour"].number != 0;
        draw.pictures.push_back(&picture);
        return true;
    }

private:
    bool Has(const char* name) const { return !c["values"][name].list.empty(); }
    std::uint32_t At(const char* name) const { return Whole(c["values"][name].list.at(0)); }

    // The colours have a byte for blue, green, red and alpha. The test card only knows floats: they come behind each
    // row.
    void WidenColours()
    {
        const std::size_t from = mesh.rowBytes, to = from + 16, corners = mesh.Rows(), at = At("corner colour");
        std::vector<std::uint8_t> wide(corners * to);
        for (std::size_t i = 0; i < corners; ++i)
        {
            const std::uint8_t* const row = &mesh.rows[i * from];
            const float four[4] = {static_cast<float>(row[at + 2]) / 255, static_cast<float>(row[at + 1]) / 255,
                                   static_cast<float>(row[at]) / 255, static_cast<float>(row[at + 3]) / 255};
            std::memcpy(&wide[i * to], row, from);
            std::memcpy(&wide[i * to + from], four, sizeof(four));
        }
        mesh.rows = wide;
        mesh.rowBytes = static_cast<std::uint32_t>(to);
    }
};

int DrawOne(card::Card& card, char** words)
{
    Case one;
    std::string error;
    if (!one.Read(words[0], error))
        return Fail(error);
    // Once as it is, and once with its depth, to know where it was drawn at all.
    const float over = one.c["over"].Float();
    std::vector<float> colour, depth, seen, unused, piece;
    card::Draw marks = one.draw, corners = one.draw;
    marks.writesDepth = true;
    corners.vertex = "seen_" + corners.vertex;
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &colour, unused, error, nullptr,
                     &over) ||
        !card.Render(one.width, one.height, {0, 0, one.width, one.height}, {marks}, &unused, depth, error) ||
        !card.Corners(corners, SMALL_FLOATS, seen, error))
        return Fail(error);
    const json::Value& c = one.c["colours"];
    for (std::uint32_t y = 0; y < Whole(c["height"]); ++y)
        for (std::uint32_t x = 0; x < Whole(c["width"]); ++x)
        {
            const std::size_t at = std::size_t{Whole(c["y"]) + y} * one.width + Whole(c["x"]) + x;
            for (std::size_t k = 0; k < 3; ++k)
                piece.push_back(depth.at(at) < 1 ? colour.at(3 * at + k) : -1);
        }
    return Save(words[1], piece) && Save(words[2], seen) ? 0 : Fail("cannot write");
}

// Each point is a corner of its own that lands on one pixel, and goes through both halves as they are.
int AllPoints(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no light.json");
    struct Row
    {
        float place[3], picturePlace[2], facing[3], colour[4];
    };
    const std::vector<json::Value>& points = all["small thing"].list;
    const std::uint32_t width = static_cast<std::uint32_t>(points.size());
    std::vector<card::Mesh> meshes(points.size());
    std::vector<card::Picture> pictures(points.size());
    std::vector<card::Draw> draws(points.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const json::Value& p = points[i];
        Row row{};
        Fill(row.facing, p["facing"]);
        Fill(row.colour, p["corner colour"]);
        card::Mesh& mesh = meshes[i];
        mesh.rowBytes = sizeof(row);
        mesh.rows = BytesOf(row);
        mesh.values = {{PLACE, 3, offsetof(Row, place)},
                       {PICTURE_PLACE, 2, offsetof(Row, picturePlace)},
                       {FACING, 3, offsetof(Row, facing)},
                       {CORNER_COLOUR, 4, offsetof(Row, colour)}};
        float four[4] = {};
        Fill(four, p["picture"]);
        pictures[i] = OneDot(four);
        SmallNumbers numbers{};
        numbers.toScreen[0][3] = 2 * static_cast<float>(i) / static_cast<float>(width) - 1;
        numbers.toScreen[1][3] = numbers.toScreen[3][3] = 1;
        card::Draw& draw = draws[i];
        GiveSmall(draw, numbers, p, p["has corner colours"].number != 0, true);
        draw.vertex = "seen_small.vert";
        draw.pixel = "small.frag";
        draw.points = true;
        draw.mesh = &mesh;
        draw.pictures.push_back(&pictures[i]);
    }
    std::vector<float> colour, depth, alpha, result;
    std::string error;
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error, &alpha))
        return Fail(error);
    for (std::size_t i = 0; i < points.size(); ++i)
        result.insert(result.end(), {colour[3 * i], colour[3 * i + 1], colour[3 * i + 2], alpha[i]});
    return Save(to, result) ? 0 : Fail("cannot write");
}

int TimeOne(card::Card& card, const char* path)
{
    Case one;
    std::string error;
    card::Spent spent;
    // Many in a pass, laid as the case says: one alone is too short for the clock.
    constexpr std::size_t TIMES = 200;
    if (!one.Read(path, error) ||
        !card.TimeAll(one.width, one.height, std::vector<card::Draw>(TIMES, one.draw), spent, error))
        return Fail(error);
    std::printf("%-20s %6u corners  %7.2f microseconds a draw\n", one.c["name"].text.c_str(), one.mesh.Rows(),
                spent.card / TIMES / 1000);
    return 0;
}
} // namespace

int main(int count, char** words)
{
    const std::string what = count > 1 ? words[1] : "";
    std::string error;
    const auto card = card::Card::Find(OVERLAYS_COMPILED, error);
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
    return Fail(
        "overlays_case draw CASE RESULT SEEN, overlays_case points POINTS RESULT, or overlays_case time CASE...");
}
