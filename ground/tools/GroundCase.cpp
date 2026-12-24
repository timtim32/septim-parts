// Draws what the describing side recorded of ground and far ground once more, on a graphics card. The recordings come
// from the game and are not in this repository.
//
//   ground_case draw CASE RESULT SEEN    the piece of the picture that the case names, as floats, and what the vertex
//   half gave ground_case light LIGHT RESULT       the single points of light.json: red, green and blue for each
//   ground_case time CASE...             microseconds on the card for one draw
//   ground_case near CASE                the same for one piece that fills the picture, by its layers and lamps, with
//   the pictures
//                                        of a case that has nine layers
//   ground_case field CASE               all pieces of a loaded square in one pass
#include "Card.h"
#include "Json.h"
#include "Recording.h"
#include "septim/ground/Ground.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace septim::ground;
using namespace recording;

namespace
{
constexpr std::uint32_t PICTURES = FAR_NOISE; // The bindings from 1 on.

// For how many layers and lamps the shaders are compiled that take this number of them.
std::uint32_t LayersFor(std::uint32_t layers) { return layers <= 1 ? 1 : layers <= 3 ? 3 : layers <= 5 ? 5 : 9; }
std::uint32_t LampsFor(std::uint32_t lamps) { return lamps == 0 ? 0 : lamps == 1 ? 1 : lamps <= 4 ? 4 : 8; }

std::string Name(std::uint32_t layers, std::uint32_t lamps, bool glow, bool far)
{
    return "ground_" + std::to_string(LayersFor(layers)) + "_" + std::to_string(LampsFor(lamps)) +
           (glow ? "_glow" : "") + (far ? "_far" : "");
}
void Use(card::Draw& draw, std::uint32_t layers, std::uint32_t lamps, bool glow, bool far)
{
    draw.vertex = "ground_" + std::to_string(LayersFor(layers)) + "_" + std::to_string(LampsFor(lamps)) + ".vert";
    draw.pixel = Name(layers, lamps, glow, far) + ".frag";
}

// One dot in place of what is not there, that has the sampler for all.
card::Picture Dot(const json::Value& of, float without)
{
    float four[4] = {without, without, without, 1};
    if (of.kind == json::Value::Kind::Number)
        four[0] = four[1] = four[2] = of.Float();
    Fill(four, of);
    card::Picture p = OneDot(four);
    p.smooth = true;
    p.onEdge = 8;
    return p;
}

void PutLight(const json::Value& n, Numbers& numbers, Rows& rows)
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

// A piece of ground with its lamps, or the far ground.
void PutPiece(const json::Value& n, bool hills, Numbers& numbers, Rows& rows)
{
    if (hills)
    {
        Hills h{};
        Fill(h.sunWay, n["sun way"]);
        const json::Value& square = n["loaded square"];
        Fill(h.middle, square["middle"]);
        Fill(h.half, square["half"]);
        h.loweredBy = square["lowered by"].Float();
        numbers.piece = rows.Put(h);
        return;
    }
    Piece piece{};
    Fill(piece.sunWay, n["sun way"]);
    const json::Value& far = n["far blend"];
    if (!far.list.empty())
    {
        Fill(piece.middle, far["centre"]);
        SetFar(piece, far["begins"].Float(), far["full"].Float());
        Fill(piece.inFar, far["picture place"]);
        piece.farSize = far["per picture place"].Float();
    }
    std::vector<Lamp> lamps;
    for (const json::Value& l : n["lamps"].list)
    {
        Lamp lamp{};
        Fill(lamp.place, l["place"]);
        lamp.perUnit = 1 / l["reach"].Float();
        Fill(lamp.light, l["light"]);
        lamps.push_back(lamp);
    }
    const std::uint32_t count = static_cast<std::uint32_t>(lamps.size());
    numbers.piece = rows.Put(piece, lamps.data(), count);
    numbers.has |= HasLamps(count);
}

struct Case
{
    json::Value c;
    card::Mesh mesh;
    card::Picture pictures[PICTURES], dot;
    card::Draw draw;
    Numbers numbers{};
    bool hills = false;
    std::uint32_t layers = 0, lamps = 0, width = 0, height = 0;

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
        hills = c["kind"].text == "far ground";
        layers = hills ? 0 : Whole(n["layers"]);
        lamps = static_cast<std::uint32_t>(n["lamps"].list.size());

        // Weights that a mesh does not have are read as nothing.
        const std::vector<std::uint8_t> bytes = FromHex(c["rows"].text);
        const std::size_t rowBytes = Whole(c["row_bytes"]), corners = bytes.size() / rowBytes;
        mesh.rowBytes = static_cast<std::uint32_t>(rowBytes) + (hills ? 0 : 32);
        mesh.rows.assign(corners * mesh.rowBytes, 0);
        for (std::size_t i = 0; i < corners; ++i)
            std::memcpy(&mesh.rows[i * mesh.rowBytes], &bytes[i * rowBytes], rowBytes);
        for (const json::Value& t : c["triangles"].list)
            mesh.triangles.push_back(static_cast<std::uint16_t>(t.number));
        Add("place", PLACE);
        Add("picture place", PICTURE_PLACE);
        if (!hills)
        {
            Add("right", RIGHT);
            Add("up", UP);
            Add("facing", FACING);
            Add("corner colour", CORNER_COLOUR);
            const json::Value& weights = c["values"]["weights"];
            const std::uint32_t at =
                weights.list.empty() ? static_cast<std::uint32_t>(rowBytes) : Whole(weights.list[0]);
            mesh.values.push_back({WEIGHTS, 4, at});
            mesh.values.push_back({MORE_WEIGHTS, 4, at + 16});
        }

        draw.rows.assign(400, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        for (std::size_t r = 0; r < 4; ++r)
            Fill(numbers.toScreen[r], n["to screen"].list.at(r));
        PutLight(n, numbers, rows);
        PutPiece(n, hills, numbers, rows);
        draw.mesh = &mesh;
        draw.backs = c["sides"].text == "both";
        draw.oneSampler = true;

        const std::size_t slash = path.find_last_of("/\\");
        folder = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/";
        dot = Dot({}, 1);
        draw.pictures.assign(PICTURES, &dot);
        bool glow = false;
        const auto take = [&](const std::string& name, std::uint32_t binding)
        {
            const std::string& file = c["pictures"][name].text;
            card::Picture& picture = pictures[binding - 1];
            if (file.empty() || !LoadPicture(folder + file, picture))
                return false;
            draw.pictures[binding - 1] = &picture;
            return true;
        };
        for (std::uint32_t layer = 0; layer < layers; ++layer)
        {
            const std::string name = "layer " + std::to_string(layer + 1);
            if (!take(name + " colour", ColourOf(layer)) || !take(name + " bump", BumpsOf(layer)))
            {
                error = "no pictures of " + name;
                return false;
            }
            numbers.layers |= HasLayer(layer);
            if (take(name + " glow", GlowOf(layer)))
            {
                numbers.layers |= HasGlow(layer);
                glow = true;
            }
        }
        const bool far = !n["far blend"].list.empty();
        if ((hills || far) && (!take(hills ? "colour" : "far colour", FAR_COLOUR) ||
                               !take(hills ? "bump" : "far bump", FAR_BUMPS) || !take("noise", FAR_NOISE)))
        {
            error = "no far pictures";
            return false;
        }
        draw.numbers = BytesOf(numbers);
        if (hills)
        {
            draw.vertex = "hills.vert";
            draw.pixel = "hills.frag";
        }
        else
            Use(draw, layers, lamps, glow, far);
        return true;
    }

private:
    std::string folder;
    void Add(const char* name, std::uint32_t location)
    {
        const json::Value& at = c["values"][name];
        mesh.values.push_back({location, static_cast<std::uint32_t>(at.list.at(1).text[0] - '0'), Whole(at.list[0])});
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
        !card.Corners(corners, one.hills ? 10 : 19, seen, error))
        return Fail(error);
    const json::Value& d = one.c["colours"];
    for (std::uint32_t y = 0; y < Whole(d["height"]); ++y)
        for (std::uint32_t x = 0; x < 3 * Whole(d["width"]); ++x)
            piece.push_back(colour.at((std::size_t{Whole(d["y"]) + y} * one.width + Whole(d["x"])) * 3 + x));
    return Save(words[1], piece) && Save(words[2], seen) ? 0 : Fail("cannot write");
}

struct Row
{
    float place[3], picture[2], facing[3], right[3], up[3], colour[3], weights[8];
};

card::Mesh MeshOf(const std::vector<Row>& rows)
{
    card::Mesh mesh;
    mesh.rowBytes = sizeof(Row);
    mesh.rows.resize(rows.size() * sizeof(Row));
    std::memcpy(mesh.rows.data(), rows.data(), mesh.rows.size());
    mesh.values = {{PLACE, 3, offsetof(Row, place)},     {PICTURE_PLACE, 2, offsetof(Row, picture)},
                   {FACING, 3, offsetof(Row, facing)},   {RIGHT, 3, offsetof(Row, right)},
                   {UP, 3, offsetof(Row, up)},           {CORNER_COLOUR, 3, offsetof(Row, colour)},
                   {WEIGHTS, 4, offsetof(Row, weights)}, {MORE_WEIGHTS, 4, offsetof(Row, weights) + 16}};
    return mesh;
}

// Each point is a corner of its own that lands on one pixel, with everything as light.json gives it. So the light comes
// from both halves as they are.
int LightAll(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no light.json");
    std::vector<json::Value> points;
    std::size_t hillsFrom = 0;
    for (const char* group : {"ground", "layers", "lamps", "glow", "to-far", "fog", "far-ground"})
    {
        hillsFrom = points.size();
        points.insert(points.end(), all[group].list.begin(), all[group].list.end());
    }
    const std::uint32_t width = static_cast<std::uint32_t>(points.size());
    std::vector<card::Mesh> meshes(points.size());
    std::vector<card::Draw> draws(points.size());
    std::vector<std::unique_ptr<card::Picture>> pictures;
    const auto put = [&](card::Draw& draw, std::uint32_t binding, const json::Value& of, float without)
    {
        pictures.push_back(std::make_unique<card::Picture>(Dot(of, without)));
        draw.pictures[binding - 1] = pictures.back().get();
    };
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const json::Value& p = points[i];
        const bool hills = i >= hillsFrom;
        Row row{};
        Fill(row.place, p["place"]);
        Fill(row.facing, p["facing"]);
        Fill(row.right, p["right"]);
        Fill(row.up, p["up"]);
        Fill(row.colour, p["corner colour"]);
        const std::vector<json::Value>& layers = p["layers"].list;
        for (std::size_t k = 1; k < layers.size(); ++k)
            row.weights[k - 1] = layers[k]["weight"].Float();

        card::Draw& draw = draws[i];
        draw.pictures.assign(PICTURES, nullptr);
        draw.oneSampler = true;
        for (std::uint32_t b = 1; b <= PICTURES; ++b)
            put(draw, b, {}, 1);
        Numbers numbers{};
        // It lands on pixel i, as far away for the fog as its own "to screen" puts it.
        double far = 0;
        for (const std::size_t r : {std::size_t{0}, std::size_t{1}, std::size_t{3}})
        {
            float own[4] = {};
            Fill(own, p["to screen"].list.at(r));
            const double x =
                double{own[0]} * row.place[0] + double{own[1]} * row.place[1] + double{own[2]} * row.place[2] + own[3];
            far += x * x;
        }
        const double across = 2 * static_cast<double>(i) / width - 1, w = std::sqrt(far / (across * across + 2));
        numbers.toScreen[0][3] = static_cast<float>(across * w);
        numbers.toScreen[1][3] = numbers.toScreen[3][3] = static_cast<float>(w);
        draw.rows.assign(400, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        PutLight(p, numbers, rows);
        PutPiece(p, hills, numbers, rows);
        bool glow = false;
        for (std::uint32_t k = 0; k < layers.size(); ++k)
        {
            put(draw, ColourOf(k), layers[k]["colour"], 0);
            put(draw, BumpsOf(k), layers[k]["bump"], 0);
            numbers.layers |= HasLayer(k);
            if (!layers[k]["glow"].list.empty())
            {
                put(draw, GlowOf(k), layers[k]["glow"], 0);
                numbers.layers |= HasGlow(k);
                glow = true;
            }
        }
        const json::Value& blend = hills ? p : p["far blend"];
        if (!blend.list.empty())
        {
            put(draw, FAR_COLOUR, blend["colour"], 0);
            put(draw, FAR_BUMPS, blend["bump"], 0);
            put(draw, FAR_NOISE, blend["noise"], 0);
        }
        if (hills)
        {
            draw.vertex = "hills.vert";
            draw.pixel = "hills.frag";
        }
        else
            Use(draw, static_cast<std::uint32_t>(layers.size()), static_cast<std::uint32_t>(p["lamps"].list.size()),
                glow, !blend.list.empty());
        draw.vertex = "seen_" + draw.vertex;
        draw.numbers = BytesOf(numbers);
        draw.points = true;
        meshes[i] = MeshOf({row});
        meshes[i].triangles = {0, 0, 0};
        draw.mesh = &meshes[i];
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
    std::vector<float> depth;
    double nanoseconds = 0;
    if (!one.Read(path, error) ||
        !card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, nullptr, depth, error) ||
        !card.Time(one.width, one.height, one.draw, true, nanoseconds, error))
        return Fail(error);
    const auto pixels = std::count_if(depth.begin(), depth.end(), [](float z) { return z < 1; });
    std::printf("%-20s %5u corners %7ld pixels %2u layers %u lamps  %6.2f microseconds a draw\n",
                one.c["name"].text.c_str(), one.mesh.Rows(), static_cast<long>(pixels), one.layers, one.lamps,
                nanoseconds / 1000);
    return 0;
}

// ---- Made-up ground, as large as that of the game ----

constexpr std::uint32_t WIDE = 1920, HIGH = 1080;
constexpr float SIDE = 2048, STEP = 128; // Of a piece, and from one corner to the next.
constexpr int CORNERS = 17;

float Height(float x, float y)
{
    return 90 * std::sin(x / 1100) + 70 * std::cos(y / 900) + 25 * std::sin((x + y) / 260);
}

// How the layers lie: as in most of the game, where a pixel shows two or three of them, or all over each other.
enum class Laid
{
    Patches,
    Everywhere
};

card::Mesh PieceAt(float left, float below, std::uint32_t layers, Laid laid)
{
    std::vector<Row> rows;
    card::Mesh mesh;
    for (int j = 0; j < CORNERS; ++j)
        for (int i = 0; i < CORNERS; ++i)
        {
            Row row{};
            const float x = left + STEP * static_cast<float>(i), y = below + STEP * static_cast<float>(j);
            const float slope[2] = {(Height(x + 1, y) - Height(x - 1, y)) / 2,
                                    (Height(x, y + 1) - Height(x, y - 1)) / 2};
            row.place[0] = x;
            row.place[1] = y;
            row.place[2] = Height(x, y);
            row.picture[0] = static_cast<float>(i) / 2;
            row.picture[1] = -static_cast<float>(j) / 2;
            const float longRight = std::sqrt(1 + slope[0] * slope[0]), longUp = std::sqrt(1 + slope[1] * slope[1]),
                        longOut = std::sqrt(1 + slope[0] * slope[0] + slope[1] * slope[1]);
            row.right[0] = 1 / longRight;
            row.right[2] = slope[0] / longRight;
            row.up[1] = 1 / longUp;
            row.up[2] = slope[1] / longUp;
            row.facing[0] = -slope[0] / longOut;
            row.facing[1] = -slope[1] / longOut;
            row.facing[2] = 1 / longOut;
            row.colour[0] = row.colour[1] = row.colour[2] = 0.9f;
            for (std::uint32_t k = 1; k < layers; ++k)
            {
                // Each layer in patches of its own, some 700 units wide.
                const float turn = static_cast<float>(k) * 2.4f;
                const float wave = std::sin(x / 210 + turn) * std::sin(y / 230 + 2 * turn);
                row.weights[k - 1] = laid == Laid::Everywhere ? 0.5f : std::min(std::max(2 * wave - 0.7f, 0.0f), 1.0f);
            }
            rows.push_back(row);
            if (i + 1 < CORNERS && j + 1 < CORNERS)
            {
                const int at = j * CORNERS + i;
                for (const int corner : {at, at + 1, at + CORNERS + 1, at, at + CORNERS + 1, at + CORNERS})
                    mesh.triangles.push_back(static_cast<std::uint16_t>(corner));
            }
        }
    const std::vector<std::uint16_t> triangles = mesh.triangles;
    mesh = MeshOf(rows);
    mesh.triangles = triangles;
    return mesh;
}

// Someone at eye height who looks north, `down` as a slope, with 75 degrees across.
void LookNorth(Numbers& numbers, float eye, float down)
{
    const float across = 1.3032f, high = across * WIDE / HIGH, flat = 1 / std::sqrt(1 + down * down);
    const float ahead[4] = {0, flat, -down * flat, eye * down * flat}, up[4] = {0, down * flat, flat, -eye * flat};
    for (int k = 0; k < 4; ++k)
    {
        numbers.toScreen[0][k] = k == 0 ? across : 0;
        numbers.toScreen[1][k] = high * up[k];
        numbers.toScreen[2][k] = 1.0001f * ahead[k] - (k == 3 ? 10.0f : 0.0f);
        numbers.toScreen[3][k] = ahead[k];
    }
}

struct Made
{
    std::uint32_t layers, lamps;
    bool far;
};

// Fills in the draw of a made-up piece, with the pictures of a case.
void Make(card::Draw& draw, const Case& from, const card::Mesh& mesh, const Made& made, Numbers numbers, float x,
          float y)
{
    draw = from.draw;
    draw.mesh = &mesh;
    draw.backs = false;
    draw.rows.assign(200, 0.0f);
    Rows rows(draw.rows.data(), draw.rows.size() * 4);
    Light light{};
    for (int k = 0; k < 3; ++k)
    {
        light.sky[k] = 0.5f;
        light.sun[k] = 1.2f;
        light.fog[k] = 0.6f;
    }
    SetFog(light, 2048, 150000);
    numbers.light = rows.Put(light);
    Piece piece{};
    piece.sunWay[0] = 0.48f;
    piece.sunWay[2] = 0.877f;
    SetFar(piece, 8192, 10240);
    piece.farSize = 1 / 512.0f;
    std::vector<Lamp> lamps(made.lamps);
    for (std::uint32_t i = 0; i < made.lamps; ++i)
    {
        lamps[i].place[0] = x + 200.0f * static_cast<float>(i);
        lamps[i].place[1] = y + SIDE / 2;
        lamps[i].place[2] = Height(x, y) + 150;
        lamps[i].perUnit = 1 / 4000.0f;
        lamps[i].light[0] = lamps[i].light[1] = lamps[i].light[2] = 0.5f;
    }
    numbers.piece = rows.Put(piece, lamps.data(), made.lamps);
    numbers.has = FOG | HasLamps(made.lamps);
    numbers.layers = (1u << made.layers) - 1;
    draw.numbers = BytesOf(numbers);
    Use(draw, made.layers, made.lamps, false, made.far);
}

int TimeNear(card::Card& card, const char* path)
{
    Case from;
    std::string error;
    if (!from.Read(path, error))
        return Fail(error);
    if (from.layers != MOST_LAYERS)
        return Fail("a case with nine layers, please");
    Numbers numbers{};
    LookNorth(numbers, Height(1024, 300) + 130, 1);
    for (const Laid laid : {Laid::Patches, Laid::Everywhere})
        for (const std::uint32_t lamps : {0u, 1u, 4u, 8u})
            for (const std::uint32_t layers : {1u, 3u, 6u, 9u})
            {
                const card::Mesh mesh = PieceAt(0, 0, layers, laid);
                card::Draw draw;
                // The camera stands above x = 1024, y = 300.
                Numbers there = numbers;
                for (auto& r : there.toScreen)
                    r[3] -= 1024 * r[0] + 300 * r[1];
                Make(draw, from, mesh, {layers, lamps, false}, there, 0, 0);
                std::vector<float> depth;
                double nanoseconds = 0;
                if (!card.Render(WIDE, HIGH, {0, 0, WIDE, HIGH}, {draw}, nullptr, depth, error) ||
                    !card.Time(WIDE, HIGH, draw, true, nanoseconds, error))
                    return Fail(error);
                const auto pixels = std::count_if(depth.begin(), depth.end(), [](float z) { return z < 1; });
                std::printf("%s %u layers %u lamps %7ld pixels %7.1f microseconds\n",
                            laid == Laid::Patches ? "patches   " : "everywhere", layers, lamps,
                            static_cast<long>(pixels), nanoseconds / 1000);
            }
    return 0;
}

// The middle one of many measurements: other programs that use the card can make the pass slower, and the empty pass
// that it is held against as well.
bool Middle(card::Card& card, const std::vector<card::Draw>& draws, card::Spent& spent, std::string& error)
{
    std::vector<double> on, by;
    for (int i = 0; i < 15; ++i)
    {
        if (!card.TimeAll(WIDE, HIGH, draws, spent, error))
            return false;
        on.push_back(spent.card);
        by.push_back(spent.processor);
    }
    std::sort(on.begin(), on.end());
    std::sort(by.begin(), by.end());
    spent = {on[on.size() / 2], by[by.size() / 2]};
    return true;
}

int TimeField(card::Card& card, const char* path)
{
    Case from;
    std::string error;
    if (!from.Read(path, error))
        return Fail(error);
    if (from.layers != MOST_LAYERS)
        return Fail("a case with nine layers, please");
    constexpr int ACROSS = 10; // Pieces, in both directions: five by five cells.
    Numbers numbers{};
    LookNorth(numbers, Height(0, 0) + 130, 0.1f);
    for (const std::uint32_t layers : {0u, 1u, 3u, 6u, 9u}) // 0: from three to six, as most of the game has them.
        for (const std::uint32_t lamps : {0u, 1u})
        {
            std::vector<card::Mesh> meshes;
            std::vector<card::Draw> draws(ACROSS * ACROSS);
            std::vector<std::uint32_t> with;
            for (int i = 0; i < ACROSS * ACROSS; ++i)
            {
                with.push_back(layers > 0 ? layers : 3 + static_cast<std::uint32_t>(i * 7 % 4));
                meshes.push_back(PieceAt(SIDE * static_cast<float>(i % ACROSS - ACROSS / 2),
                                         SIDE * static_cast<float>(i / ACROSS - ACROSS / 2), with.back(),
                                         Laid::Patches));
            }
            for (const bool nearFirst : {false, true})
            {
                std::vector<std::pair<float, int>> order;
                for (int i = 0; i < ACROSS * ACROSS; ++i)
                {
                    const float x = SIDE * (static_cast<float>(i % ACROSS - ACROSS / 2) + 0.5f),
                                y = SIDE * (static_cast<float>(i / ACROSS - ACROSS / 2) + 0.5f);
                    order.push_back({nearFirst ? x * x + y * y : static_cast<float>(i * 37 % 100), i});
                }
                std::sort(order.begin(), order.end());
                for (int k = 0; k < ACROSS * ACROSS; ++k)
                {
                    const int i = order[static_cast<std::size_t>(k)].second;
                    const std::size_t at = static_cast<std::size_t>(i);
                    // The pieces at the edge go over into the far ground.
                    const bool edge = i % ACROSS % (ACROSS - 1) == 0 || i / ACROSS % (ACROSS - 1) == 0 ||
                                      std::hypot(std::abs(static_cast<float>(i % ACROSS) - 4.5f) + 0.5f,
                                                 std::abs(static_cast<float>(i / ACROSS) - 4.5f) + 0.5f) > 4;
                    Make(draws[static_cast<std::size_t>(k)], from, meshes[at], {with[at], lamps, edge}, numbers,
                         SIDE * static_cast<float>(i % ACROSS - ACROSS / 2),
                         SIDE * static_cast<float>(i / ACROSS - ACROSS / 2));
                }
                card::Spent spent;
                std::vector<float> depth;
                if (!Middle(card, draws, spent, error) ||
                    !card.Render(WIDE, HIGH, {0, 0, WIDE, HIGH}, draws, nullptr, depth, error))
                    return Fail(error);
                const auto pixels = std::count_if(depth.begin(), depth.end(), [](float z) { return z < 1; });
                std::printf("%s layers %u lamps  %-10s %7ld pixels  card %7.0f  processor %5.0f microseconds\n",
                            layers > 0 ? ("     " + std::to_string(layers)).c_str() : "3 to 6", lamps,
                            nearFirst ? "near first" : "any order", static_cast<long>(pixels), spent.card / 1000,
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
    const auto card = card::Card::Find(GROUND_COMPILED, error);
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
    if (what == "near" && count == 3)
        return TimeNear(*card, words[2]);
    if (what == "field" && count == 3)
        return TimeField(*card, words[2]);
    return Fail("ground_case draw CASE RESULT SEEN, light LIGHT RESULT, time CASE..., near CASE or field CASE");
}
