// Draws recorded draws of the describing side on the graphics card, for compare_cases.py to judge.
//     things_case draw CASE RESULT SEEN
//         RESULT: the piece that the case names. SEEN: what the vertex half gives for each corner. Both plain floats.
//     things_case light LIGHT RESULT
//         The single points of light.json, group after group as they stand there: colour and alpha, four floats each.
//     things_case time CASE...
//         The time on the card for one draw of each.
#include "Card.h"
#include "Recording.h"
#include "septim/things/Things.h"

#include <cmath>
#include <cstddef>

using namespace septim::things;
using namespace recording;

namespace
{
constexpr std::uint32_t SEEN = 22; // Numbers that the vertex half gives for a corner.

// From the numbers of a case, or of a point of light.json, which have the same names.
void Give(const json::Value& n, Numbers& numbers, Rows& rows)
{
    Light light{};
    Fill(light.sky, n["sky light"]);
    Fill(light.sun, n["sun light"]);
    Fill(light.fog, n["fog colour"]);
    SetFog(light, n["fog near"].Float(), n["fog far"].Float());
    numbers.light = rows.Put(light);

    Thing thing{};
    Fill(thing.sunWay, n["sun way"]);
    thing.solid = n["solid"].Float();
    Fill(thing.eye, n["eye"]);
    thing.shinePower = n["shine power"].Float();
    numbers.thing = rows.Put(thing);

    numbers.has = (n["has corner colours"].number != 0 ? CORNER_COLOURS : 0) | (n["has fog"].number != 0 ? FOG : 0) |
                  (n["has shine"].number != 0 ? SHINE : 0);
}

struct Case
{
    json::Value c;
    card::Mesh mesh;
    card::Picture pictures[2];
    card::Draw draw;
    std::uint32_t width = 0, height = 0; // Of the whole picture.

    bool Read(const std::string& path, std::string& error)
    {
        if (!json::Reader::Read(Load(path), c))
        {
            error = "no case: " + path;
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
        const bool body = !n["bones"].list.empty();
        Add("place", PLACE, 3);
        Add("picture place", PICTURE_PLACE, 2);
        Add("facing", FACING, 3);
        Add("right", RIGHT, 3);
        Add("up", UP, 3);
        // Loose shine has no corner colours; the shader does not look at them then.
        Add(c["values"]["corner colour"].list.empty() ? "place" : "corner colour", CORNER_COLOUR, 3);
        if (body)
        {
            Add("bone weights", WEIGHTS, 3);
            Add("bone numbers", BONES, 0);
        }

        Numbers numbers{};
        for (std::size_t r = 0; r < 4; ++r)
            Fill(numbers.toScreen[r], n["to screen"].list.at(r));
        draw.rows.assign(400, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        Give(n, numbers, rows);
        std::vector<float> bones;
        for (const json::Value& bone : n["bones"].list)
            for (const json::Value& row : bone.list)
                for (const json::Value& x : row.list)
                    bones.push_back(x.Float());
        numbers.firstBone = rows.PutBones(bones.data(), static_cast<std::uint32_t>(bones.size() / 12));
        const bool holes = c["cut-off"].kind == json::Value::Kind::Number;
        numbers.cutOff = holes ? CutOffFor(static_cast<std::uint8_t>(c["cut-off"].number)) : 0;
        draw.numbers = BytesOf(numbers);
        draw.mesh = &mesh;
        draw.vertex = body ? "body.vert" : "thing.vert";
        draw.pixel = holes ? "thing_holes.frag" : "thing.frag";
        draw.backs = c["sides"].text == "both";
        draw.laid = c["laid"].text == "adds"    ? card::Laid::Adds
                    : c["laid"].text == "mixes" ? card::Laid::Mixes
                                                : card::Laid::Covers;

        const std::size_t slash = path.find_last_of("/\\");
        const std::string folder = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/";
        const char* const names[2] = {"colour", "bump"};
        for (int i = 0; i < 2; ++i)
        {
            const std::string& file = c["pictures"][names[i]].text;
            if (file.empty())
                pictures[i] = OneDot({0, 0, 0, 1}); // Loose shine: a black thing.
            else if (!LoadPicture(folder + file, pictures[i]))
            {
                error = "no picture " + file;
                return false;
            }
            else
                pictures[i].repeats = c["repeats"][names[i]].number != 0;
            draw.pictures.push_back(&pictures[i]);
        }
        return true;
    }

private:
    void Add(const char* name, std::uint32_t location, std::uint32_t count)
    {
        const json::Value& at = c["values"][name];
        if (!at.list.empty())
            mesh.values.push_back({location, count, Whole(at.list[0])});
    }
};

int DrawOne(card::Card& card, char** words)
{
    Case one;
    std::string error;
    if (!one.Read(words[0], error))
        return Fail(error);
    std::vector<float> depth, colour, piece, seen;
    card::Draw corners = one.draw;
    corners.vertex = "seen_" + corners.vertex;
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &colour, depth, error) ||
        !card.Corners(corners, SEEN, seen, error))
        return Fail(error);
    const json::Value& d = one.c["colours"];
    for (std::uint32_t y = 0; y < Whole(d["height"]); ++y)
        for (std::uint32_t x = 0; x < 3 * Whole(d["width"]); ++x)
            piece.push_back(colour.at((std::size_t{Whole(d["y"]) + y} * one.width + Whole(d["x"])) * 3 + x));
    return Save(words[1], piece) && Save(words[2], seen) ? 0 : Fail("cannot write");
}

// Each point is a corner of its own that lands on one pixel, with everything as light.json gives it. So the light comes
// from both halves as they are.
int LightAll(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no light.json");
    struct Row
    {
        float place[3], picture[2], facing[3], right[3], up[3], colour[3];
    };
    std::vector<json::Value> points;
    for (const char* group : {"plain", "lamps", "shine", "glow", "fog", "fading"})
        points.insert(points.end(), all[group].list.begin(), all[group].list.end());
    const std::uint32_t width = static_cast<std::uint32_t>(points.size());
    std::vector<card::Mesh> meshes(points.size());
    std::vector<card::Picture> pictures(2 * points.size());
    std::vector<card::Draw> draws(points.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const json::Value& p = points[i];
        Row row{};
        Fill(row.place, p["place"]);
        Fill(row.facing, p["facing"]);
        Fill(row.right, p["right"]);
        Fill(row.up, p["up"]);
        Fill(row.colour, p["corner colour"]);
        card::Mesh& mesh = meshes[i];
        mesh.rows = BytesOf(row);
        mesh.rowBytes = sizeof(row);
        mesh.values = {{PLACE, 3, offsetof(Row, place)},   {PICTURE_PLACE, 2, offsetof(Row, picture)},
                       {FACING, 3, offsetof(Row, facing)}, {RIGHT, 3, offsetof(Row, right)},
                       {UP, 3, offsetof(Row, up)},         {CORNER_COLOUR, 3, offsetof(Row, colour)}};
        const char* const names[2] = {"colour", "bump"};
        for (std::size_t k = 0; k < 2; ++k)
        {
            float four[4] = {};
            Fill(four, p[names[k]]);
            pictures[2 * i + k] = OneDot(four);
        }

        // It lands on pixel i, as far away for the fog as its own "to screen" puts it.
        double far = 0;
        for (const std::size_t r : {0, 1, 3})
        {
            float own[4] = {};
            Fill(own, p["to screen"].list.at(r));
            const double x =
                double{own[0]} * row.place[0] + double{own[1]} * row.place[1] + double{own[2]} * row.place[2] + own[3];
            far += x * x;
        }
        Numbers numbers{};
        const double across = 2 * static_cast<double>(i) / width - 1, w = std::sqrt(far / (across * across + 2));
        numbers.toScreen[0][3] = static_cast<float>(across * w);
        numbers.toScreen[1][3] = numbers.toScreen[3][3] = static_cast<float>(w);
        card::Draw& draw = draws[i];
        draw.rows.assign(100, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        Give(p, numbers, rows);
        draw.numbers = BytesOf(numbers);
        draw.vertex = "seen_thing.vert";
        draw.pixel = "thing.frag";
        draw.points = true;
        draw.mesh = &mesh;
        draw.pictures = {&pictures[2 * i], &pictures[2 * i + 1]};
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
    std::vector<float> depth, colour;
    double nanoseconds = 0;
    if (!one.Read(path, error) ||
        !card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &colour, depth, error) ||
        !card.Time(one.width, one.height, one.draw, true, nanoseconds, error))
        return Fail(error);
    std::size_t pixels = 0;
    for (const float z : depth)
        pixels += z < 1;
    std::printf("%-20s %5u corners %7zu pixels  %6.2f microseconds a draw\n", one.c["name"].text.c_str(),
                one.mesh.Rows(), pixels, nanoseconds / 1000);
    return 0;
}
} // namespace

int main(int count, char** words)
{
    const std::string what = count > 1 ? words[1] : "";
    std::string error;
    const auto card = card::Card::Find(THINGS_COMPILED, error);
    if (!card)
        return Fail(error);
    if (what == "draw" && count == 5)
        return DrawOne(*card, words + 2);
    if (what == "light" && count == 4)
        return LightAll(*card, words[2], words[3]);
    if (what == "time" && count > 2)
    {
        for (int i = 2; i < count; ++i)
            if (TimeOne(*card, words[i]))
                return 1;
        return 0;
    }
    return Fail("things_case draw CASE RESULT SEEN, things_case light LIGHT RESULT, or things_case time CASE...");
}
