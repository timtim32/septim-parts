// Draws recorded draws of the describing side on the graphics card, for compare_cases.py to judge.
//     overlays_case draw CASE RESULT SEEN
//         RESULT: the piece that the case names, three floats a pixel, -1 where nothing was drawn. SEEN: what the
//         vertex half gives for each corner. Both plain floats.
//     overlays_case points POINTS RESULT
//         The single points of light.json, group by group in the order of GROUPS below: red, green, blue, alpha. For
//         bending the shift across and down.
//     overlays_case places POINTS RESULT
//         The same, where each picture that is read tells its own place instead: across and down, both from 0 to 1, in
//         the first two. For stains there is one for each stain. For small things and blood on a body nothing new.
//     overlays_case time CASE...
//         The time on the card for one draw of each.
#include "Card.h"
#include "Recording.h"
#include "septim/overlays/Overlays.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

using namespace septim::overlays;
using namespace recording;

namespace
{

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

const char* const GROUPS[] = {"small thing",
                              "glow",
                              "glow, fog",
                              "blood on a body",
                              "blood on a wall",
                              "blood on a wall, more stains",
                              "blood on a wall, holes",
                              "mirror",
                              "bending, thing",
                              "bending, air"};

Glow GlowOf(const json::Value& n)
{
    Glow glow;
    Fill(glow.fill, n["fill"]);
    Fill(glow.edge, n["edge"]);
    Fill(glow.patternMoved, n["pattern moved"]);
    glow.edgeNarrow = n["edge narrow"].Float();
    Fill(glow.eye, n["eye"]);
    return glow;
}

Mirror MirrorOf(const json::Value& n)
{
    Mirror mirror{};
    for (std::size_t r = 0; r < 3; ++r)
        Fill(mirror.toWorld[r], n["to world"].list.at(r));
    Fill(mirror.eye, n["eye in world"]);
    mirror.strength = n["strength"].Float();
    return mirror;
}

Stain StainOf(const json::Value& s)
{
    Stain stain{};
    Fill(stain.hit, s["hit"]);
    stain.strength = s["strength"].Float();
    Fill(stain.right, s["right"]);
    Fill(stain.down, s["down"]);
    Fill(stain.way, s["way"]);
    stain.quarter = s["quarter"].Float();
    return stain;
}

Light FogOf(const json::Value& n)
{
    Light light{};
    Fill(light.fog, n["fog colour"]);
    SetFog(light, n["fog near"].Float(), n["fog far"].Float());
    return light;
}

struct Case
{
    json::Value c;
    card::Mesh mesh;
    card::Draw draw;
    std::uint32_t width = 0, height = 0; // Of the whole picture.
    std::uint32_t seenFloats = 0;        // What the vertex half gives for a corner.
    bool overThing = false;              // The thing itself comes first, and leaves its depth.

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
        const std::string laid = c["laid"].text;
        draw.laid = laid == "adds"        ? card::Laid::AddsByAlpha
                    : laid == "adds all"  ? card::Laid::Adds
                    : laid == "mixes"     ? card::Laid::Mixes
                    : laid == "brightest" ? card::Laid::Brightest
                    : laid == "darkens"   ? card::Laid::Darkens
                                          : card::Laid::Covers;
        draw.backs = c["sides"].text != "front";
        draw.writesDepth = c["nearest only"].number != 0;
        draw.mesh = &mesh;
        const std::size_t slash = path.find_last_of("/\\");
        folder = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/";
        const std::string kind = c["kind"].text;
        if (kind == "small thing")
            return ReadSmall(error);
        if (kind == "blood on a body")
            return ReadBlood(error);
        return ReadThing(kind, error);
    }

private:
    std::string folder;
    card::Picture pictures[2];

    bool ReadSmall(std::string& error)
    {
        const json::Value& n = c["numbers"];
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
        seenFloats = 10;
        return Read(pictures[0], "colour", PICTURE, error);
    }

    bool ReadBlood(std::string& error)
    {
        const json::Value& n = c["numbers"];
        mesh.values = {{PLACE, 3, At("place")},
                       {PICTURE_PLACE, 3, At("stain place and strength")},
                       {WEIGHTS, 3, At("bone weights")},
                       {BONES, 0, At("bone numbers")}};
        BloodNumbers numbers{};
        for (std::size_t r = 0; r < 4; ++r)
            Fill(numbers.toScreen[r], n["to screen"].list.at(r));
        draw.rows.assign(4 * 3 * septim::common::MOST_BONES, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        numbers.firstBone = Bones(rows);
        numbers.strength = n["strength"].Float();
        numbers.quarter = Whole(n["quarter"]);
        draw.numbers = BytesOf(numbers);
        draw.vertex = "blood.vert";
        draw.pixel = "blood.frag";
        seenFloats = 7;
        return Read(pictures[0], "stain", OVER, error);
    }

    // What is a thing or a body drawn once more.
    bool ReadThing(const std::string& kind, std::string& error)
    {
        const json::Value& n = c["numbers"];
        const bool body = !n["bones"].list.empty(), glow = kind == "glow", wall = kind == "blood on a wall";
        // What a mesh does not have may point at anything.
        const auto add = [&](const char* name, std::uint32_t location, std::uint32_t floats)
        { mesh.values.push_back({location, floats, At(Has(name) ? name : "place")}); };
        add("place", PLACE, 3);
        add("picture place", PICTURE_PLACE, 2);
        add("facing", FACING, 3);
        add("right", septim::things::RIGHT, 3);
        add("up", septim::things::UP, 3);
        add("corner colour", CORNER_COLOUR, 3);
        if (body)
        {
            add("bone weights", WEIGHTS, 3);
            add("bone numbers", BONES, 0);
        }
        ThingNumbers numbers{};
        for (std::size_t r = 0; r < 4; ++r)
            Fill(numbers.toScreen[r], n["to screen"].list.at(r));
        draw.rows.assign(4 * 3 * septim::common::MOST_BONES + 400, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        if (body)
            numbers.firstBone = Bones(rows);
        numbers.has = (n["has corner colours"].number != 0 ? septim::things::CORNER_COLOURS : 0) |
                      (n["has fog"].number != 0 ? septim::things::FOG : 0);
        numbers.light = rows.Put(FogOf(n));
        if (glow)
            numbers.thing = rows.Put(GlowOf(n));
        else if (wall)
        {
            std::vector<Stain> stains;
            for (const json::Value& s : n["stains"].list)
                stains.push_back(StainOf(s));
            const std::uint32_t count = static_cast<std::uint32_t>(stains.size());
            numbers.thing = rows.Put(stains.data(), count);
            numbers.has |= HasStains(count);
        }
        else if (kind == "mirror")
            numbers.thing = rows.Put(MirrorOf(n));
        else
        {
            error = "no such kind: " + kind;
            return false;
        }
        draw.numbers = BytesOf(numbers);
        draw.vertex = std::string(glow ? "glow_" : "") + (body ? "body.vert" : "thing.vert");
        draw.pixel = glow ? "glow.frag" : wall ? "stains.frag" : "mirror.frag";
        seenFloats = glow ? 28 : 22;
        overThing = true;
        if (!wall && !Read(pictures[0], "bump", BUMPS, error))
            return false;
        if (!Read(pictures[1], glow ? "pattern" : wall ? "stain" : "mirror", OVER, error))
            return false;
        pictures[1].cube = kind == "mirror";
        if (pictures[1].cube)
            pictures[1].onEdge = 1;
        return true;
    }

    std::uint32_t Bones(Rows& rows) const
    {
        std::vector<float> bones;
        for (const json::Value& bone : c["numbers"]["bones"].list)
            for (const json::Value& row : bone.list)
                for (const json::Value& x : row.list)
                    bones.push_back(x.Float());
        return rows.PutBones(bones.data(), static_cast<std::uint32_t>(bones.size() / 12));
    }

    // A glow without a pattern picture has one white dot.
    bool Read(card::Picture& picture, const char* name, std::uint32_t binding, std::string& error)
    {
        const std::string file = c["pictures"][name].text;
        if (file.empty())
            picture = OneDot({1, 1, 1, 1});
        else if (!LoadPicture(folder + file, picture))
        {
            error = "no picture " + file;
            return false;
        }
        else
            picture.repeats = c["repeats"][name].number != 0;
        if (draw.pictures.size() <= binding)
            draw.pictures.resize(binding + 1, nullptr);
        draw.pictures[binding] = &picture;
        return true;
    }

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
    std::vector<card::Draw> draws;
    if (one.overThing)
    {
        card::Draw thing = one.draw; // Adds nothing.
        thing.pixel = "nothing.frag";
        thing.laid = card::Laid::Adds;
        draws.push_back(thing);
    }
    draws.push_back(one.draw);
    corners.vertex = "seen_" + corners.vertex;
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, draws, &colour, unused, error, nullptr,
                     &over) ||
        !card.Render(one.width, one.height, {0, 0, one.width, one.height}, {marks}, &unused, depth, error) ||
        !card.Corners(corners, one.seenFloats, seen, error))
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

// A picture of which each dot tells its own place, across and down.
card::Picture Places()
{
    constexpr std::uint32_t WIDE = 512;
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.width = p.height = WIDE;
    std::vector<float> dots;
    for (std::uint32_t y = 0; y < WIDE; ++y)
        for (std::uint32_t x = 0; x < WIDE; ++x)
            dots.insert(dots.end(),
                        {(static_cast<float>(x) + 0.5f) / WIDE, (static_cast<float>(y) + 0.5f) / WIDE, 0, 1});
    p.bytes.resize(dots.size() * 4);
    std::memcpy(p.bytes.data(), dots.data(), p.bytes.size());
    return p;
}

// A corner that has everything.
struct Row
{
    float place[3], picturePlace[3], facing[3], right[3], up[3], colour[4], weights[3];
    std::uint8_t bones[4];
};

// One point as a draw of one corner that lands on one pixel, with everything as light.json gives it. It goes through
// both halves as they are.
struct Point
{
    Row row{};
    card::Mesh mesh;
    card::Picture pictures[3];
    card::Draw draw;
    float toScreen[4][4] = {};

    // `x`: where it has to land, from -1 to 1. With `places` the picture that is read is that one.
    void Fill(const std::string& group, const json::Value& p, float x, const card::Picture* places, std::size_t stain)
    {
        toScreen[0][3] = x;
        toScreen[1][3] = toScreen[3][3] = 1;
        recording::Fill(row.place, p["place"]);
        recording::Fill(row.facing, p["facing"]);
        recording::Fill(row.right, p["right"]);
        recording::Fill(row.up, p["up"]);
        recording::Fill(row.colour, p["corner colour"]);
        draw.points = true;
        draw.mesh = &mesh;
        draw.pictures.assign(3, nullptr);
        if (group == "small thing")
        {
            std::memset(row.place, 0, sizeof(row.place));
            SmallNumbers numbers{};
            std::memcpy(numbers.toScreen, toScreen, sizeof(toScreen));
            GiveSmall(draw, numbers, p, p["has corner colours"].number != 0, true);
            draw.vertex = "seen_small.vert";
            draw.pixel = "small.frag";
            Dot(PICTURE, p["picture"]);
        }
        else if (group == "blood on a body")
            Blood(p, places);
        else
            Thing(group, p, x, places, stain);

        mesh.rowBytes = sizeof(row);
        mesh.rows = BytesOf(row);
        mesh.values = {{PLACE, 3, offsetof(Row, place)},
                       {PICTURE_PLACE, group == "blood on a body" ? 3u : 2u, offsetof(Row, picturePlace)},
                       {FACING, 3, offsetof(Row, facing)}};
        if (group == "small thing")
            mesh.values.push_back({CORNER_COLOUR, 4, offsetof(Row, colour)});
        else if (group == "blood on a body")
        {
            mesh.values.pop_back();
            mesh.values.push_back({WEIGHTS, 3, offsetof(Row, weights)});
            mesh.values.push_back({BONES, 0, offsetof(Row, bones)});
        }
        else
        {
            mesh.values.push_back({septim::things::RIGHT, 3, offsetof(Row, right)});
            mesh.values.push_back({septim::things::UP, 3, offsetof(Row, up)});
            mesh.values.push_back({CORNER_COLOUR, 3, offsetof(Row, colour)});
        }
    }

private:
    void Dot(std::uint32_t binding, const json::Value& colour)
    {
        float four[4] = {0, 0, 0, 1};
        recording::Fill(four, colour);
        pictures[binding] = OneDot(four);
        draw.pictures[binding] = &pictures[binding];
    }

    void Blood(const json::Value& p, const card::Picture* places)
    {
        std::memset(row.place, 0, sizeof(row.place));
        float at[2] = {};
        recording::Fill(at, p["picture place"]);
        row.picturePlace[0] = at[0];
        row.picturePlace[1] = at[1];
        row.picturePlace[2] = 1;
        BloodNumbers numbers{};
        std::memcpy(numbers.toScreen, toScreen, sizeof(toScreen));
        numbers.strength = places ? 1 : p["strength"].Float();
        numbers.quarter = Whole(p["quarter"]);
        draw.rows.assign(12, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        const float bone[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        numbers.firstBone = rows.PutBones(bone, 1);
        draw.numbers = BytesOf(numbers);
        draw.vertex = "seen_blood.vert";
        draw.pixel = "blood.frag";
        Dot(OVER, p["stain"]);
        if (places)
        {
            pictures[OVER] = *places;
            pictures[OVER].repeats = false;
        }
    }

    void Thing(const std::string& group, const json::Value& p, float x, const card::Picture* places, std::size_t which)
    {
        ThingNumbers numbers{};
        numbers.has = (p["has corner colours"].number != 0 && !places ? septim::things::CORNER_COLOURS : 0) |
                      (p["has fog"].number != 0 && !places ? septim::things::FOG : 0);
        draw.rows.assign(400, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        draw.vertex = "seen_thing.vert";
        Dot(BUMPS, p["bump"]);
        if (group.rfind("glow", 0) == 0)
        {
            Glow glow = GlowOf(p);
            if (places) // Only the picture itself.
            {
                const float fill[4] = {0, 0, 0, 1};
                std::memcpy(glow.fill, fill, sizeof(fill));
                std::memset(glow.edge, 0, sizeof(glow.edge));
            }
            numbers.thing = rows.Put(glow);
            // The fog goes by the distance, and that has to come out as with the matrix of the point. The point must
            // land on its own pixel as well. So the way to the side goes into the distance of the fog.
            if (p["has fog"].number != 0)
            {
                float from[4][4] = {}, seen[4];
                for (std::size_t r = 0; r < 4; ++r)
                {
                    recording::Fill(from[r], p["to screen"].list.at(r));
                    seen[r] =
                        from[r][0] * row.place[0] + from[r][1] * row.place[1] + from[r][2] * row.place[2] + from[r][3];
                }
                const float far = std::sqrt(seen[0] * seen[0] + seen[1] * seen[1] + seen[3] * seen[3]);
                const float w = far / std::sqrt(x * x + 2);
                toScreen[0][3] = x * w;
                toScreen[1][3] = toScreen[3][3] = w;
            }
            numbers.light = rows.Put(FogOf(p));
            draw.vertex = "seen_glow_thing.vert";
            draw.pixel = "glow.frag";
            Dot(OVER, p["pattern"]);
        }
        else if (group.rfind("blood", 0) == 0)
        {
            std::vector<Stain> stains;
            const std::vector<json::Value>& all = p["stains"].list;
            // All of a point have pictures of their own, but a draw has one: each stain is made as large as its quarter
            // of a picture that is put together here.
            std::vector<float> dots(16, 0.0f);
            for (std::size_t i = 0; i < all.size(); ++i)
            {
                if (places && i != which)
                    continue;
                Stain stain = StainOf(all[i]);
                if (places) // Nothing of it goes by the way that it flew.
                {
                    std::memset(stain.way, 0, sizeof(stain.way));
                    stain.strength = 1;
                }
                else
                {
                    stain.quarter = static_cast<float>(i);
                    float four[4] = {};
                    recording::Fill(four, all[i]["stain"]);
                    std::memcpy(&dots.at(4 * i), four, sizeof(four));
                }
                stains.push_back(stain);
            }
            const std::uint32_t count = static_cast<std::uint32_t>(stains.size());
            numbers.thing = rows.Put(stains.data(), count);
            numbers.has |= HasStains(count);
            card::Picture& four = pictures[OVER];
            four.kind = card::Kind::Floats;
            four.width = four.height = 2;
            four.repeats = false;
            four.bytes.resize(64);
            std::memcpy(four.bytes.data(), dots.data(), 64);
            draw.pictures[OVER] = &four;
            draw.pixel = "stains.frag";
            if (p["has holes"].number != 0)
            {
                draw.pixel = "stains_holes.frag";
                pictures[PICTURE] = OneDot({1, 1, 1, places ? 1 : p["own alpha"].Float()});
                draw.pictures[PICTURE] = &pictures[PICTURE];
            }
        }
        else if (group == "mirror")
        {
            Mirror mirror = MirrorOf(p);
            float bump[4] = {};
            recording::Fill(bump, p["bump"]);
            if (places)
                mirror.strength = bump[3] = 1;
            pictures[BUMPS] = OneDot(bump);
            numbers.thing = rows.Put(mirror);
            draw.pixel = "mirror.frag";
            Dot(OVER, p["mirror"]);
            pictures[OVER].cube = true;
        }
        else
            Bend(group == "bending, air", p, x, rows, numbers, places, which);
        if (places && !draw.pictures[OVER]->cube && draw.pixel != "bend_air.frag")
            draw.pictures[OVER] = places;
        else if (places && draw.pixel == "mirror.frag")
        {
            pictures[OVER] = *places;
            pictures[OVER].cube = true;
        }
        std::memcpy(numbers.toScreen, toScreen, sizeof(toScreen));
        draw.numbers = BytesOf(numbers);
    }

    void Bend(bool air, const json::Value& p, float x, Rows& rows, ThingNumbers& numbers, const card::Picture* places,
              std::size_t which)
    {
        Bending bending{};
        bending.right[0] = bending.up[1] = 1;
        bending.strength = p["strength"].Float();
        float far = p["distance"].Float();
        if (air)
        {
            recording::Fill(row.place, p["before the camera"]);
            far = row.place[2];
            bending.bumpsMoved = p["bump moved"].Float();
            // A facing with this angle to the eye.
            const float length = std::sqrt(row.place[0] * row.place[0] + row.place[1] * row.place[1] + far * far);
            const float angle = p["angle"].Float() * 3.14159265f / 180;
            float toEye[3], side[3] = {0, 1, 0}, along = 0;
            for (std::size_t i = 0; i < 3; ++i)
                toEye[i] = -row.place[i] / length;
            along = toEye[1];
            const float left = std::sqrt(1 - along * along);
            for (std::size_t i = 0; i < 3; ++i)
            {
                side[i] = (side[i] - along * toEye[i]) / left;
                row.facing[i] = std::cos(angle) * toEye[i] + std::sin(angle) * side[i];
            }
        }
        else
        {
            row.facing[0] = p["facing right"].Float();
            row.facing[1] = p["facing up"].Float();
            row.facing[2] =
                std::sqrt(std::max(1 - row.facing[0] * row.facing[0] - row.facing[1] * row.facing[1], 0.0f));
        }
        toScreen[0][3] = x * far;
        toScreen[1][3] = toScreen[3][3] = far;
        numbers.thing = rows.Put(bending);
        draw.pixel = air ? "bend_air.frag" : "bend.frag";
        if (places && air) // Only the direction comes out: 1 one way, and the place the other way.
        {
            pictures[BUMPS] = *places;
            std::vector<float> dots(places->bytes.size() / 4);
            std::memcpy(dots.data(), places->bytes.data(), places->bytes.size());
            for (std::size_t i = 0; i < dots.size(); i += 4)
            {
                dots[i + 1] = 0.5f + dots[i + which] / 2;
                dots[i] = 1;
            }
            std::memcpy(pictures[BUMPS].bytes.data(), dots.data(), places->bytes.size());
        }
        Dot(OVER, p["bump"]); // Nothing reads it.
    }
};

int AllPoints(card::Card& card, const char* from, const char* to, bool tellPlaces)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no light.json");
    const card::Picture places = Places();
    std::vector<float> result;
    for (const char* const group : GROUPS)
    {
        std::vector<std::pair<const json::Value*, std::size_t>> which;
        for (const json::Value& p : all[group].list)
        {
            // Stains are told one by one, and what moves the air in two goes.
            const std::size_t times = !tellPlaces                               ? 1
                                      : !p["stains"].list.empty()               ? p["stains"].list.size()
                                      : std::strcmp(group, "bending, air") == 0 ? 2
                                                                                : 1;
            for (std::size_t i = 0; i < times; ++i)
                which.emplace_back(&p, i);
        }
        const std::uint32_t width = static_cast<std::uint32_t>(which.size());
        std::vector<Point> points(which.size());
        std::vector<card::Draw> draws;
        for (std::size_t i = 0; i < which.size(); ++i)
        {
            points[i].Fill(group, *which[i].first, 2 * static_cast<float>(i) / static_cast<float>(width) - 1,
                           tellPlaces ? &places : nullptr, which[i].second);
            draws.push_back(points[i].draw);
        }
        std::vector<float> colour, depth, alpha;
        std::string error;
        if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error, &alpha))
            return Fail(error);
        for (std::size_t i = 0; i < width; ++i)
            result.insert(result.end(), {colour[3 * i], colour[3 * i + 1], colour[3 * i + 2], alpha[i]});
    }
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
    if ((what == "points" || what == "places") && count == 4)
        return AllPoints(*card, words[2], words[3], what == "places");
    if (what == "time" && count > 2)
    {
        for (int i = 2; i < count; ++i)
            if (TimeOne(*card, words[i]))
                return 1;
        return 0;
    }
    return Fail("overlays_case draw CASE RESULT SEEN, overlays_case points or places POINTS RESULT, or overlays_case "
                "time CASE...");
}
