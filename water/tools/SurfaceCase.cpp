// Draws the recorded sheets of water and lava of the describing side on the graphics card, for compare_cases.py to judge.
//     surface_case draw CASE RESULT SEEN
//         RESULT: the piece that the case names, four floats a pixel. SEEN: what the vertex half gives for each corner.
//     surface_case points WATER RESULT
//         The single points of water.json, group after group: colour and alpha, where the mirror was read (two numbers, as how far
//         it moved, or three as the way in a cave), and where the own picture was; ten floats each, 9 where a point shows nothing.
//     surface_case time CASE...
//         The time on the card for one draw of each.
#include "Card.h"
#include "Recording.h"
#include "septim/water/Surface.h"

#include <cmath>
#include <cstddef>

using namespace septim::water;
using namespace recording;

namespace
{
void FillSurface(Surface& surface, const json::Value& n)
{
    Fill(surface.shallow, n["shallow"]);
    Fill(surface.deep, n["deep"]);
    Fill(surface.tint, n["mirror tint"]);
    Fill(surface.fog, n["fog colour"]);
    Fill(surface.sunWay, n["way to the sun"]);
    Fill(surface.sun, n["sun light"]);
    surface.mirrorStrength = n["mirror strength"].Float();
    surface.straightOn = n["mirrors straight on"].Float();
    surface.leastAlpha = n["least alpha"].Float();
    surface.ownShare = n["share of own picture"].Float();
    surface.sunPower = n["sun there"].Float() > 0 ? n["sun power"].Float() : 0;
    SetFog(surface, n["fog near"].Float(), n["fog far"].Float());
}

// The shaders for a kind of the describing side: with an own picture where the case or the point has one.
std::string PixelFor(const std::string& kind, bool own, bool depth)
{
    const char* const kinds[][2] = {{"near", "near"},   {"shore", "shore"},
                                    {"wading", "wades"}, {"far", "far"},
                                    {"inside", "cave"}, {"near without mirror", "plain"},
                                    {"under", "under"}, {"inside without mirror", "plain"},
                                    {"lava", "lava"}};
    for (const auto& k : kinds)
        if (kind == k[0])
            return std::string(k[1]) + (kind == "wading" && depth ? "_shore" : "") + (own ? "_own" : "") + ".frag";
    return "";
}

struct Case
{
    json::Value c;
    card::Mesh mesh;
    card::Picture pictures[5];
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
        mesh.values.push_back({PLACE, 3, Whole(c["values"]["place"].list.at(0))});

        Numbers numbers{};
        Surface surface{};
        FillSurface(surface, n);
        for (std::size_t r = 0; r < 4; ++r)
            Fill(numbers.toScreen[r], n["to screen"].list.at(r));
        for (std::size_t r = 0; r < 3; ++r)
            numbers.fromEye[r] = n["to world"].list.at(r).list.at(3).Float();
        if (n["ring size"].kind == json::Value::Kind::Number)
        {
            numbers.ringSize = n["ring size"].Float();
            numbers.ringShare = n["ring share"].Float();
        }
        float moved[2] = {};
        Fill(moved, n["waves moved by"]);
        const bool waves = !n["wave place"]["times"].list.empty();
        ReadAt(n["wave place"], waves, numbers.fromEye, moved, surface.wavesTimes, surface.wavesPlus);
        const float none[2] = {};
        if (!n["depth place"]["times"].list.empty())
            ReadAt(n["depth place"], true, numbers.fromEye, none, surface.depthTimes, surface.depthPlus);

        const septim::common::Light before{}; // So that the water does not begin at row 0.
        draw.rows.assign((sizeof(before) + sizeof(surface)) / 4, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        rows.Put(before);
        numbers.surface = rows.Put(surface);
        draw.numbers = BytesOf(numbers);
        draw.mesh = &mesh;
        draw.vertex = "surface.vert";
        draw.pixel = PixelFor(c["kind"].text, !c["pictures"]["own picture"].text.empty(),
                              !c["pictures"]["depth"].text.empty());
        draw.backs = c["sides"].text == "both";
        draw.laid = card::Laid::Mixes;

        const std::size_t slash = path.find_last_of("/\\");
        const std::string folder = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/";
        const char* const names[] = {"mirror", "waves", "own picture", "depth", "rings"}; // By their bindings.
        draw.pictures.assign(5, nullptr);
        for (std::size_t i = 0; i < 5; ++i)
        {
            const std::string file = c["pictures"][names[i]].text;
            if (file.empty() && i != WAVES)
                continue;
            if (file.empty()) // Lava far away has none: there they are gone.
                pictures[i] = OneDot({0.5f, 0.5f, 1, 1});
            else if (!LoadPicture(folder + file, pictures[i]))
            {
                error = "no picture " + file;
                return false;
            }
            pictures[i].repeats = i == WAVES || i == OWN_PICTURE;
            pictures[i].cube = i == MIRROR && c["kind"].text == "inside";
            pictures[i].onEdge = 1;
            draw.pictures[i] = &pictures[i];
        }
        return true;
    }

private:
    // The recordings read by the picture place of the corners, or by the place as seen from the eye. Here it is always the
    // second: every sheet is level and its picture runs along its sides.
    void ReadAt(const json::Value& from, bool given, const float (&fromEye)[3], const float (&moved)[2], float (&times)[2],
                float (&plus)[2]) const
    {
        const std::size_t pictureAt = Whole(c["values"]["picture place"].list.at(0));
        const auto number = [&](std::uint32_t corner, std::size_t at)
        {
            float value;
            std::memcpy(&value, mesh.rows.data() + corner * mesh.rowBytes + at, 4);
            return static_cast<double>(value);
        };
        for (std::size_t k = 0; k < 2; ++k)
        {
            double scale = 1, start = 0;
            if (!given || from["from"].text == "picture place")
                for (std::uint32_t corner = 1; corner < mesh.Rows(); ++corner)
                {
                    const double wide = number(corner, 4 * k) - number(0, 4 * k);
                    if (wide == 0)
                        continue;
                    scale = (number(corner, pictureAt + 4 * k) - number(0, pictureAt + 4 * k)) / wide;
                    start = number(0, pictureAt + 4 * k) -
                            scale * (number(0, 4 * k) + static_cast<double>(fromEye[k]));
                }
            const double t = given ? from["times"].list.at(k).number : 1, p = given ? from["plus"].list.at(k).number : 0;
            times[k] = static_cast<float>(scale * t);
            plus[k] = static_cast<float>(start * t + p + static_cast<double>(moved[k]));
        }
    }
};

int DrawOne(card::Card& card, char** words)
{
    Case one;
    std::string error;
    if (!one.Read(words[0], error))
        return Fail(error);
    std::vector<float> depth, colour, alpha, piece, seen;
    card::Draw corners = one.draw;
    corners.vertex = "seen_" + corners.vertex;
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &colour, depth, error, &alpha) ||
        !card.Corners(corners, 10, seen, error))
        return Fail(error);
    const json::Value& d = one.c["colours"];
    for (std::uint32_t y = 0; y < Whole(d["height"]); ++y)
        for (std::uint32_t x = 0; x < Whole(d["width"]); ++x)
        {
            const std::size_t at = std::size_t{Whole(d["y"]) + y * Whole(d["every"])} * one.width + Whole(d["x"]) +
                                   x * Whole(d["every"]);
            piece.insert(piece.end(), {colour.at(3 * at), colour[3 * at + 1], colour[3 * at + 2], alpha.at(at)});
        }
    return Save(words[1], piece) && Save(words[2], seen) ? 0 : Fail("cannot write");
}

// Each point is a corner of its own that lands on one pixel.
int Points(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no water.json");
    std::vector<json::Value> points;
    std::vector<std::string> pixels;
    for (const char* group : {"near", "shore", "wading", "far", "near without mirror", "inside", "inside without mirror",
                              "under", "lava"})
        for (const json::Value& p : all[group].list)
        {
            points.push_back(p);
            pixels.push_back(PixelFor(group, !p["own picture"].list.empty(), p["depth"].Float() > 0));
        }
    const std::uint32_t width = static_cast<std::uint32_t>(points.size());
    constexpr float SCALE = 1.0f / 1024; // Of the screen, for a unit of water.
    std::vector<card::Mesh> meshes(points.size());
    std::vector<card::Picture> pictures(5 * points.size());
    std::vector<card::Draw> draws(points.size());
    std::vector<float> colour, depth, alpha, mirror, own, result;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const json::Value& p = points[i];
        float ring[2] = {0.5f, 0.5f}, place[3] = {}, eye[3] = {};
        Fill(ring, p["ring place"]);
        Fill(place, p["place"]);
        Fill(eye, p["eye"]);
        const float corner[3] = {(ring[0] - 0.5f) * PATCH, (ring[1] - 0.5f) * PATCH, 0};
        meshes[i].rows = BytesOf(corner);
        meshes[i].rowBytes = sizeof(corner);
        meshes[i].values = {{PLACE, 3, 0}};
        const char* const names[] = {"mirror", "waves", "own picture", "depth", "rings"};
        for (std::size_t k = 0; k < 5; ++k)
        {
            float four[4] = {0, 0, 0, 1};
            if (k == DEPTH)
                four[0] = p["depth"].Float();
            else
                Fill(four, p[names[k]]);
            pictures[5 * i + k] = OneDot(four);
        }
        pictures[5 * i].cube = !p["cave picture read towards"].list.empty();

        Surface surface{};
        FillSurface(surface, p);
        Numbers numbers{};
        numbers.toScreen[0][0] = numbers.toScreen[1][1] = SCALE;
        numbers.toScreen[0][3] = 2 * static_cast<float>(i) / static_cast<float>(width) - 1 - SCALE * corner[0];
        numbers.toScreen[1][3] = 1 - SCALE * corner[1];
        numbers.toScreen[2][3] = 0.5f;
        numbers.toScreen[3][3] = 1;
        for (std::size_t k = 0; k < 3; ++k)
            numbers.fromEye[k] = place[k] - eye[k] - corner[k];
        if (!p["rings"].list.empty())
        {
            numbers.ringSize = p["ring size"].Float();
            numbers.ringShare = p["ring share"].Float();
        }
        draws[i].rows.assign(sizeof(surface) / 4, 0.0f);
        numbers.surface = Rows(draws[i].rows.data(), sizeof(surface)).Put(surface);
        draws[i].numbers = BytesOf(numbers);
        draws[i].vertex = "seen_surface.vert";
        draws[i].points = true;
        draws[i].mesh = &meshes[i];
        for (std::size_t k = 0; k < 5; ++k)
            draws[i].pictures.push_back(&pictures[5 * i + k]);
    }
    std::string error;
    const auto render = [&](const char* before, std::vector<float>& seen)
    {
        for (std::size_t i = 0; i < points.size(); ++i)
            draws[i].pixel = before + pixels[i];
        return card.Render(width, 1, {0, 0, width, 1}, draws, &seen, depth, error, &alpha);
    };
    if (!render("shown1_", mirror) || !render("shown2_", own) || !render("", colour))
        return Fail(error);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const bool drawn = depth[i] < 1;
        for (std::size_t k = 0; k < 3; ++k)
            result.push_back(drawn ? colour[3 * i + k] : 0);
        result.push_back(drawn ? alpha[i] : 0);
        const float across = 2 * static_cast<float>(i) / static_cast<float>(width) - 1;
        if (!drawn)
            result.insert(result.end(), 6, 9.0f);
        else
        {
            if (pictures[5 * i].cube)
                result.insert(result.end(), {mirror[3 * i], mirror[3 * i + 1], mirror[3 * i + 2]});
            else
                result.insert(result.end(), {(2 * mirror[3 * i] - 1 - across) / SCALE, (2 * mirror[3 * i + 1] - 2) / SCALE, 0});
            result.insert(result.end(), {own[3 * i], own[3 * i + 1], 0});
        }
    }
    return Save(to, result) ? 0 : Fail("cannot write");
}

int TimeOne(card::Card& card, const char* path)
{
    Case one;
    std::string error;
    std::vector<float> depth;
    double nanoseconds = 0;
    if (!one.Read(path, error))
        return Fail(error);
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, nullptr, depth, error) ||
        !card.Time(one.width, one.height, one.draw, true, nanoseconds, error))
        return Fail(error);
    std::size_t pixels = 0;
    for (const float z : depth)
        pixels += z < 1;
    std::printf("%-20s %-20s %7zu pixels  %7.1f microseconds a draw, %5.2f nanoseconds a pixel\n",
                one.c["name"].text.c_str(), one.draw.pixel.c_str(), pixels, nanoseconds / 1000,
                nanoseconds / static_cast<double>(std::max<std::size_t>(pixels, 1)));
    return 0;
}
} // namespace

int main(int count, char** words)
{
    const std::string what = count > 1 ? words[1] : "";
    std::string error;
    const auto card = card::Card::Find(WATER_COMPILED, error);
    if (!card)
        return Fail(error);
    if (what == "draw" && count == 5)
        return DrawOne(*card, words + 2);
    if (what == "points" && count == 4)
        return Points(*card, words[2], words[3]);
    if (what == "time" && count > 2)
    {
        for (int i = 2; i < count; ++i)
            if (TimeOne(*card, words[i]))
                return 1;
        return 0;
    }
    return Fail("surface_case draw CASE RESULT SEEN, surface_case points WATER RESULT, or surface_case time CASE...");
}
