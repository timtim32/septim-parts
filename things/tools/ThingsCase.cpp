// Draws recorded draws of the describing side on the graphics card, for compare_cases.py to judge.
//     things_case draw CASE RESULT SEEN
//         RESULT: the piece that the case names. SEEN: what the vertex half gives for each corner. Both plain floats.
//     things_case light LIGHT RESULT
//         The single points of light.json, group after group as they stand there: colour and alpha, four floats each.
//     things_case time CASE...
//         The time on the card for one draw of each.
//     things_case lamps CASE...
//         The same without lamps and with 1, 2, 4 and 8 of them, that all reach the whole thing, and once more with
//         the shaders for MATT.
#include "Card.h"
#include "Recording.h"
#include "septim/things/Things.h"

#include <cmath>
#include <cstddef>

using namespace septim::things;
using namespace recording;

namespace
{
// Numbers that the vertex half gives for a corner.
std::uint32_t SeenWith(std::uint32_t slots) { return 22 + 6 * slots; }

// For how many lamps the shaders are compiled that take this number of them.
std::uint32_t SlotsFor(std::size_t lamps)
{
    return lamps == 0 ? 0 : lamps == 1 ? 1 : lamps == 2 ? 2 : lamps <= 4 ? 4 : 8;
}

// The place and the reach of a lamp, and its light.
Lamp LampOf(const json::Value& l)
{
    Lamp lamp{};
    Fill(lamp.place, l["place"]);
    lamp.fade = LampFade(l["reach"].Float());
    Fill(lamp.light, l["light"]);
    return lamp;
}

// From the numbers of a case, or of a point of light.json, which have the same names. Gives the number of slots for
// lamps.
std::uint32_t Give(const json::Value& n, Numbers& numbers, Rows& rows, const std::vector<Lamp>* others = nullptr)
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
    Fill(thing.ownLight, n["own light"]);
    std::vector<Lamp> lamps;
    for (const json::Value& l : n["lamps"].list)
        lamps.push_back(LampOf(l));
    if (others)
        lamps = *others;
    const std::uint32_t count = static_cast<std::uint32_t>(lamps.size());
    numbers.thing = rows.Put(thing, lamps.data(), count);

    numbers.has = (n["has corner colours"].number != 0 ? CORNER_COLOURS : 0) | (n["has fog"].number != 0 ? FOG : 0) |
                  (n["has shine"].number != 0 ? SHINE : 0) | HasLamps(count);
    return SlotsFor(count);
}

struct Case
{
    json::Value c;
    card::Mesh mesh;
    card::Picture pictures[3];
    card::Draw draw;
    std::uint32_t slots = 0;             // For lamps.
    std::uint32_t width = 0, height = 0; // Of the whole picture.

    bool Read(const std::string& path, std::string& error, const std::vector<Lamp>* lamps = nullptr)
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
        slots = Give(n, numbers, rows, lamps);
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
        const std::string with = "_" + std::to_string(slots);
        const bool glows = !c["pictures"]["glow"].text.empty();
        draw.vertex = (body ? "body" : "thing") + with + ".vert";
        draw.pixel = "thing" + with + (holes ? "_holes" : glows ? "_glow" : "") + ".frag";
        draw.backs = c["sides"].text == "both";
        draw.laid = c["laid"].text == "adds"    ? card::Laid::Adds
                    : c["laid"].text == "mixes" ? card::Laid::Mixes
                                                : card::Laid::Covers;

        const std::size_t slash = path.find_last_of("/\\");
        const std::string folder = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/";
        const char* const names[3] = {"colour", "bump", "glow"};
        for (int i = 0; i < (glows ? 3 : 2); ++i)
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
        !card.Corners(corners, SeenWith(one.slots), seen, error))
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
    std::vector<card::Picture> pictures(3 * points.size());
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
        const char* const names[3] = {"colour", "bump", "glow"};
        for (std::size_t k = 0; k < 3; ++k)
        {
            float four[4] = {};
            Fill(four, p[names[k]]);
            pictures[3 * i + k] = OneDot(four);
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
        const std::string with = "_" + std::to_string(Give(p, numbers, rows));
        draw.numbers = BytesOf(numbers);
        draw.vertex = "seen_thing" + with + ".vert";
        draw.pixel = "thing" + with + "_glow.frag"; // Without own light it gives none.
        draw.points = true;
        draw.mesh = &mesh;
        draw.pictures = {&pictures[3 * i], &pictures[3 * i + 1], &pictures[3 * i + 2]};
    }
    std::vector<float> colour, depth, alpha, result;
    std::string error;
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error, &alpha))
        return Fail(error);
    for (std::size_t i = 0; i < points.size(); ++i)
        result.insert(result.end(), {colour[3 * i], colour[3 * i + 1], colour[3 * i + 2], alpha[i]});
    return Save(to, result) ? 0 : Fail("cannot write");
}

int TimeOne(card::Card& card, const char* path, const std::vector<Lamp>* lamps = nullptr, bool matt = false)
{
    Case one;
    std::string error;
    std::vector<float> depth, colour;
    double nanoseconds = 0;
    if (!one.Read(path, error, lamps))
        return Fail(error);
    if (matt)
        for (std::string* name : {&one.draw.vertex, &one.draw.pixel})
            name->insert(name->find('.'), "_matt");
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &colour, depth, error) ||
        !card.Time(one.width, one.height, one.draw, true, nanoseconds, error))
        return Fail(error);
    std::size_t pixels = 0;
    for (const float z : depth)
        pixels += z < 1;
    std::printf("%-20s %5u corners %7zu pixels %3zu lamps%s  %6.2f microseconds a draw\n", one.c["name"].text.c_str(),
                one.mesh.Rows(), pixels, lamps ? lamps->size() : one.c["numbers"]["lamps"].list.size(),
                matt ? ", matt" : "", nanoseconds / 1000);
    return 0;
}

int TimeLamps(card::Card& card, const char* path)
{
    for (const int count : {0, 1, 2, 4, 8})
    {
        std::vector<Lamp> lamps;
        for (int i = 0; i < count; ++i)
        {
            Lamp lamp{};
            const float turn = static_cast<float>(i) * 0.8f;
            lamp.place[0] = 500 * std::cos(turn);
            lamp.place[1] = 500 * std::sin(turn);
            lamp.place[2] = 200;
            lamp.fade = LampFade(1e5f);
            lamp.light[0] = lamp.light[1] = lamp.light[2] = 0.5f;
            lamps.push_back(lamp);
        }
        if (TimeOne(card, path, &lamps) || (count > 0 && TimeOne(card, path, &lamps, true)))
            return 1;
    }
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
    if ((what == "time" || what == "lamps") && count > 2)
    {
        for (int i = 2; i < count; ++i)
            if (what == "time" ? TimeOne(*card, words[i]) : TimeLamps(*card, words[i]))
                return 1;
        return 0;
    }
    return Fail("things_case draw CASE RESULT SEEN, things_case light LIGHT RESULT, or things_case time or lamps "
                "CASE...");
}
