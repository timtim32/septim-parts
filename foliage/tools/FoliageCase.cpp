// Draws recorded draws of the describing side on the graphics card, for compare_cases.py to judge.
//     foliage_case draw CASE RESULT SEEN [ROCK RUSTLE]
//         RESULT: the piece that the case names. SEEN: what the vertex half gives for each corner. Both plain floats.
//         ROCK and RUSTLE are added to the phases.
//     foliage_case light LIGHT RESULT
//         The light on the single points of light.json, three floats each.
//     foliage_case time CASE...
//         The time on the card for one draw of each.
#include "Card.h"
#include "Json.h"
#include "septim/foliage/Foliage.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace septim::foliage;

namespace
{
std::string Load(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

std::vector<std::uint8_t> FromHex(const std::string& text)
{
    const auto digit = [](char c) { return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; };
    std::vector<std::uint8_t> bytes(text.size() / 2);
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(digit(text[2 * i]) << 4 | digit(text[2 * i + 1]));
    return bytes;
}

std::uint32_t Whole(const json::Value& v) { return static_cast<std::uint32_t>(v.number); }

template <std::size_t N> void Fill(float (&to)[N], const json::Value& from)
{
    for (std::size_t i = 0; i < N && i < from.list.size(); ++i)
        to[i] = from.list[i].Float();
}

bool LoadPicture(const std::string& path, card::Picture& p)
{
    const std::string file = Load(path);
    if (file.size() < 128 || file.compare(0, 4, "DDS ") != 0)
        return false;
    const auto number = [&](std::size_t at)
    {
        std::uint32_t n;
        std::memcpy(&n, file.data() + at, 4);
        return n;
    };
    p.height = number(12);
    p.width = number(16);
    p.levels = number(28);
    const std::string kind = file.substr(84, 4);
    p.kind = kind == "DXT1" ? card::Kind::Dxt1 : kind == "DXT3" ? card::Kind::Dxt3 : card::Kind::Dxt5;
    p.bytes.assign(file.begin() + 128, file.end());
    p.onEdge = 8;
    return true;
}

template <class T> bool Save(const char* path, const std::vector<T>& values)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(values.data()), static_cast<std::streamsize>(values.size() * sizeof(T)));
    return file.good();
}

int Fail(const std::string& why)
{
    std::fprintf(stderr, "%s\n", why.c_str());
    return 1;
}

// From the numbers of a case, or of a point of light.json.
TreeLight TreeLightOf(const json::Value& n)
{
    TreeLight tree{};
    Fill(tree.sunWay, n["sun way"]);
    tree.bulge = n["bulge"].Float();
    Fill(tree.eye, n["eye"]);
    tree.softCrown = n["soft crown"].Float();
    tree.through = n["through"].Float();
    float light[3] = {}, place[3] = {}, middle[3] = {};
    Fill(light, n["lamp light"]);
    Fill(place, n["lamp place"]);
    SetLamp(tree, light, place, n["lamp reach"].Float());
    Fill(middle, n["crown middle"]);
    SetCrown(tree, middle, n["crown radius"].Float());
    Fill(tree.shineLight, n["shine light"]);
    tree.shinePower = n["shine power"].Float();
    return tree;
}

struct Case
{
    json::Value c;
    card::Mesh mesh;
    card::Picture pictures[2];
    card::Draw draw;
    std::uint32_t width = 0, height = 0,
                  floats = 0; // Of the whole picture; what the vertex half gives for a corner.
    bool shadow = false;

    bool Read(const std::string& path, float rock, float rustle, std::string& error)
    {
        if (!json::Reader::Read(Load(path), c))
        {
            error = "no case: " + path;
            return false;
        }
        shadow = c["side"].kind == json::Value::Kind::Number;
        width = shadow ? Whole(c["side"]) : Whole(c["screen"].list.at(0));
        height = shadow ? width : Whole(c["screen"].list.at(1));
        const json::Value& n = c["numbers"];

        mesh.rows = FromHex(c["rows"].text);
        mesh.rowBytes = Whole(c["row_bytes"]);
        mesh.strip = c["strip"].number != 0;
        for (const json::Value& t : c["triangles"].list)
            mesh.triangles.push_back(static_cast<std::uint16_t>(t.number));
        Add("place", PLACE, 3);
        Add("picture place", PICTURE_PLACE, 2);
        Add("leaf", TREE_VALUES, 4);
        if (!shadow)
            Add("facing", FACING, 3);
        Add("bark", TREE_VALUES, 4);
        Add("bark right", BARK_RIGHT, 3);
        Add("bark up", BARK_UP, 3);

        draw.vertex = shadow ? "leaves_shadow.vert" : "leaves.vert";
        draw.pixel = shadow ? "leaves_shadow.frag" : "leaves.frag";
        floats = shadow ? 6 : 15;
        if (c["shape"].text == "trunk")
        {
            draw.vertex = "trunk.vert";
            draw.pixel = "trunk.frag";
            floats = 20;
        }

        Numbers numbers{};
        for (std::size_t r = 0; r < 4; ++r)
            Fill(numbers.toScreen[r], n["to screen"].list.at(r));
        Wind wind = NoWind();
        for (std::size_t g = 0; g < 4; ++g)
            for (std::size_t r = 0; r < 3; ++r)
                Fill(wind.group[g][r], n["group wind"].list.at(g).list.at(r));
        float own[2][4] = {};
        Fill(own[0], n["own wind"].list.at(0));
        Fill(own[1], n["own wind"].list.at(1));
        std::memcpy(wind.way, own, sizeof(own));
        wind.rock = n["rock strength"].Float();
        wind.rockPhase = n["rock phase"].Float() + rock;
        wind.rustle = n["rustle strength"].Float();
        wind.rustlePhase = n["rustle phase"].Float() + rustle;
        Card card{};
        Fill(card.right, n["card right"]);
        Fill(card.up, n["card up"]);
        Corners corners{};
        for (std::size_t i = 0; i < n["corners"].list.size() && i < 48; ++i)
            Fill(corners.at[i], n["corners"].list[i]);

        draw.rows.assign(400, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        numbers.corners = rows.Put(corners);
        numbers.card = rows.Put(card);
        numbers.wind = rows.Put(wind);
        if (!shadow)
        {
            Light light{};
            Fill(light.sky, n["sky light"]);
            Fill(light.sun, n["sun light"]);
            Fill(light.fog, n["fog colour"]);
            SetFog(light, n["fog near"].Float(), n["fog far"].Float());
            numbers.light = rows.Put(light);
            numbers.tree = rows.Put(TreeLightOf(n));
        }
        numbers.cutOff = CutOffFor(static_cast<std::uint8_t>((shadow ? c["picture"]["cut_off"] : n["cut-off"]).number));
        draw.numbers.resize(sizeof(numbers));
        std::memcpy(draw.numbers.data(), &numbers, sizeof(numbers));
        draw.mesh = &mesh;

        const std::size_t slash = path.find_last_of("/\\");
        const std::string folder = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/";
        const std::string names[2] = {(shadow ? c["picture"]["file"] : c["pictures"]["colour"]).text,
                                      c["pictures"]["bump"].text};
        for (int i = 0; i < 2; ++i)
            if (!names[i].empty())
            {
                if (!LoadPicture(folder + names[i], pictures[i]))
                {
                    error = "no picture " + names[i];
                    return false;
                }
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

int DrawOne(card::Card& card, char** words, float rock, float rustle)
{
    Case one;
    std::string error;
    if (!one.Read(words[0], rock, rustle, error))
        return Fail(error);
    std::vector<float> depth, colour, piece, seen;
    card::Draw corners = one.draw;
    corners.vertex = "seen_" + corners.vertex;
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, one.shadow ? nullptr : &colour,
                     depth, error) ||
        !card.Corners(corners, one.floats, seen, error))
        return Fail(error);
    const json::Value& d = one.c[one.shadow ? "depth" : "colours"];
    const std::vector<float>& from = one.shadow ? depth : colour;
    const std::size_t each = one.shadow ? 1 : 3;
    std::size_t inside = 0, everywhere = 0;
    for (std::uint32_t y = 0; y < Whole(d["height"]); ++y)
        for (std::uint32_t x = 0; x < Whole(d["width"]); ++x)
        {
            const std::size_t at = std::size_t{Whole(d["y"]) + y} * one.width + Whole(d["x"]) + x;
            for (std::size_t k = 0; k < each; ++k)
                piece.push_back(from.at(at * each + k));
            inside += depth.at(at) < 1;
        }
    // What was drawn beside the piece would be missed otherwise.
    for (const float z : depth)
        everywhere += z < 1;
    std::printf("%s: %zu pixels beside the piece\n", card.Name().c_str(), everywhere - inside);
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
        float place[3], picture[2], values[4], facing[3], right[3], up[3];
    };
    // The leaves first, then the trunks.
    std::vector<json::Value> points = all["leaves"].list;
    const std::size_t leaves = points.size();
    points.insert(points.end(), all["trunk"].list.begin(), all["trunk"].list.end());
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
        const bool leaf = i < leaves;
        Fill(row.right, p["bark right"]);
        Fill(row.up, p["bark up"]);
        row.values[2] = p["shade"].Float(); // Of a leaf: corner 0.
        row.values[3] = 1;
        card::Mesh& mesh = meshes[i];
        mesh.rowBytes = sizeof(row);
        mesh.rows.resize(sizeof(row));
        std::memcpy(mesh.rows.data(), &row, sizeof(row));
        mesh.values = {{PLACE, 3, offsetof(Row, place)},
                       {PICTURE_PLACE, 2, offsetof(Row, picture)},
                       {TREE_VALUES, 4, offsetof(Row, values)},
                       {FACING, 3, offsetof(Row, facing)}};
        if (!leaf)
        {
            mesh.values.push_back({BARK_RIGHT, 3, offsetof(Row, right)});
            mesh.values.push_back({BARK_UP, 3, offsetof(Row, up)});
        }
        const char* const names[2] = {"bark colour", "bump"};
        for (std::size_t k = 0; k < 2; ++k)
        {
            float four[4] = {1, 1, 1, 1};
            Fill(four, p[names[k]]);
            card::Picture& picture = pictures[2 * i + k];
            picture.kind = card::Kind::Floats;
            picture.width = picture.height = 1;
            picture.bytes.resize(sizeof(four));
            std::memcpy(picture.bytes.data(), four, sizeof(four));
        }

        Numbers numbers{};
        numbers.toScreen[0][3] = 2 * static_cast<float>(i) / static_cast<float>(width) - 1;
        numbers.toScreen[1][3] = numbers.toScreen[3][3] = 1;
        Corners corners{};
        Fill(corners.at[0], p["corner"]);
        Light light{};
        Fill(light.sky, p["sky light"]);
        Fill(light.sun, p["sun light"]);
        TreeLight tree = TreeLightOf(p);
        if (leaf)
        {
            float lamp[3] = {}, place[3] = {};
            Fill(lamp, p["lamp light"]);
            Fill(place, p["lamp from corner"]);
            for (int k = 0; k < 3; ++k)
                place[k] += row.place[k];
            SetLamp(tree, lamp, place, p["lamp reach"].Float());
        }
        card::Draw& draw = draws[i];
        draw.rows.assign(400, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        numbers.corners = rows.Put(corners);
        numbers.card = rows.Put(Card{}); // Of no size: the corner is where the point is.
        numbers.wind = rows.Put(NoWind());
        numbers.light = rows.Put(light);
        numbers.tree = rows.Put(tree);
        draw.numbers.resize(sizeof(numbers));
        std::memcpy(draw.numbers.data(), &numbers, sizeof(numbers));
        draw.vertex = leaf ? "seen_leaves.vert" : "seen_trunk.vert";
        draw.pixel = leaf ? "leaves.frag" : "trunk.frag";
        draw.points = true;
        draw.mesh = &mesh;
        draw.pictures = {&pictures[2 * i], &pictures[2 * i + 1]};
    }
    std::vector<float> colour, depth;
    std::string error;
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error))
        return Fail(error);
    return Save(to, colour) ? 0 : Fail("cannot write");
}

int TimeOne(card::Card& card, const char* path)
{
    Case one;
    std::string error;
    std::vector<float> depth, colour;
    double nanoseconds = 0;
    if (!one.Read(path, 0, 0, error) ||
        !card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, one.shadow ? nullptr : &colour,
                     depth, error) ||
        !card.Time(one.width, one.height, one.draw, !one.shadow, nanoseconds, error))
        return Fail(error);
    std::size_t pixels = 0;
    for (const float z : depth)
        pixels += z < 1;
    std::printf("%-26s %5u corners %7zu pixels  %6.2f microseconds a draw\n", one.c["name"].text.c_str(),
                one.mesh.Rows(), pixels, nanoseconds / 1000);
    return 0;
}
} // namespace

int main(int count, char** words)
{
    const std::string what = count > 1 ? words[1] : "";
    std::string error;
    const auto card = card::Card::Find(FOLIAGE_COMPILED, error);
    if (!card)
        return Fail(error);
    if (what == "draw" && (count == 5 || count == 7))
        return DrawOne(*card, words + 2, count == 7 ? std::strtof(words[5], nullptr) : 0,
                       count == 7 ? std::strtof(words[6], nullptr) : 0);
    if (what == "light" && count == 4)
        return LightAll(*card, words[2], words[3]);
    if (what == "time" && count > 2)
    {
        for (int i = 2; i < count; ++i)
            if (TimeOne(*card, words[i]))
                return 1;
        return 0;
    }
    return Fail("foliage_case draw CASE RESULT SEEN [ROCK RUSTLE], foliage_case light LIGHT RESULT, or foliage_case "
                "time CASE...");
}
