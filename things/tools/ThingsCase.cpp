// Draws recorded draws of the describing side on the graphics card, for compare_cases.py to judge.
//     things_case draw CASE RESULT SEEN
//         RESULT: the piece that the case names. SEEN: what the vertex half gives for each corner. Both plain floats.
//     things_case light LIGHT RESULT
//         The single points of light.json, group after group as they stand there: colour and alpha, four floats each.
//     things_case moves LIGHT RESULT
//         How far the pictures of the stones with depth in light.json move, two floats each: across and down.
//     things_case crowns POINTS RESULT
//         Those of crown-shadow-more.json that are no trunk, first all of "light" and then of "places": seven numbers
//         for each, see CrownCase.h.
//     things_case time CASE...
//         The time on the card for one draw of each.
//     things_case lamps CASE...
//         The same without lamps and with 1, 2, 4 and 8 of them, that all reach the whole thing, and with the
//         shaders for MATT and for FINE as well.
//     things_case many CASE...
//         The time for 500 things in one pass, made of these cases in turn and spread over a picture of 1920 x 1080:
//         without lamps, half of them with 4 lamps, and all with 4; with one room for all or the smallest that is
//         enough; in a random order and sorted by shader.
#include "CrownCase.h"
#include "septim/things/Things.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <random>

using namespace septim::things;
using namespace recording;

namespace
{
// Numbers that the vertex half gives for a corner.
std::uint32_t SeenWith(const std::string& vertex, std::uint32_t slots)
{
    const auto has = [&](const char* word) { return vertex.find(word) != std::string::npos; };
    if (has("mirror"))
        return 16;
    if (has("_fine"))
        return 22;
    return 22 + (has("_skin") ? 3 : 6) * slots + (has("_depth") || has("_skin") ? 3 : 0);
}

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
    const bool hair = !n["hair colour"].list.empty();
    Fill(thing.ownLight, n[hair ? "hair colour" : "own light"]);
    std::vector<Lamp> lamps;
    for (const json::Value& l : n["lamps"].list)
        lamps.push_back(LampOf(l));
    if (others)
        lamps = *others;
    const std::uint32_t count = static_cast<std::uint32_t>(lamps.size());
    if (!n["middle in world"].list.empty())
    {
        Mirror mirror{};
        FillRows(mirror.toWorld, n["to world"]);
        Fill(mirror.eye, n["eye in world"]);
        mirror.strength = n["strength"].Float();
        Fill(mirror.middle, n["middle in world"]);
        Fill(mirror.light, n["light"]);
        numbers.thing = rows.Put(mirror);
    }
    else
        numbers.thing = rows.Put(thing, lamps.data(), count);

    numbers.has = (n["has corner colours"].number != 0 ? CORNER_COLOURS : 0) | (n["has fog"].number != 0 ? FOG : 0) |
                  (n["has shine"].number != 0 ? SHINE : 0) | HasLamps(count);
    return SlotsFor(count);
}

struct Case : Recorded
{
    card::Picture pictures[5];
    std::uint32_t slots = 0; // For lamps.
    bool deep = false;       // Stone with depth.

    bool Read(const std::string& path, std::string& error, const std::vector<Lamp>* lamps = nullptr)
    {
        if (!Open(path, error))
            return false;
        const json::Value& n = c["numbers"];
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

        draw.rows.assign(400, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        draw.numbers = BytesOf(PutIn(rows, lamps));
        const bool holes = c["cut-off"].kind == json::Value::Kind::Number;
        const auto kind = [&](const char* begins) { return c["kind"].text.rfind(begins, 0) == 0; };
        deep = kind("stone");
        const bool eyes = kind("eyes"), skin = kind("skin"), hair = kind("hair"),
                   glows = !c["pictures"]["glow"].text.empty();
        const std::string with = "_" + std::to_string(slots) +
                                 (deep                        ? "_depth"
                                  : skin                      ? "_skin"
                                  : hair || kind("all lamps") ? "_fine"
                                                              : "");
        draw.vertex = (body ? "body" : "thing") + with + ".vert";
        draw.pixel = "thing" + with + (hair ? "_hair" : "") +
                     (holes && !deep ? "_holes"
                      : glows        ? "_glow"
                                     : "") +
                     ".frag";
        if (eyes)
        {
            draw.vertex = "mirror.vert";
            draw.pixel = "mirror.frag";
        }
        draw.backs = c["sides"].text == "both";
        draw.laid = c["laid"].text == "adds"    ? card::Laid::Adds
                    : c["laid"].text == "mixes" ? card::Laid::Mixes
                                                : card::Laid::Covers;

        // What a kind reads, at which binding, and what stands there when the case has no such picture. Loose shine is
        // a black thing, and skin that is light only a white one.
        struct Use
        {
            const char* name;
            std::uint32_t binding;
            bool used;
            float without;
        };
        const Use uses[] = {{"colour", PICTURE, true, skin ? 1.0f : 0.0f},
                            {"bump", BUMPS, !eyes, 0},
                            {"mirror", MIRROR, eyes, 0},
                            {"glow", GLOW, glows, 0},
                            {"face tone", FACE_TONE, skin, 0.5f},
                            {"face detail", FACE_DETAIL, skin, 0.25f},
                            {"layer", LAYER, hair, 0},
                            {"band", BAND, hair, 0}};
        draw.pictures.assign(10, nullptr);
        std::size_t next = 0;
        for (const Use& use : uses)
        {
            if (!use.used)
                continue;
            card::Picture& picture = pictures[next++];
            // One band picture serves all hair, so no case names it.
            const bool band = hair && use.binding == BAND;
            const std::string file = band ? "band.dds" : c["pictures"][use.name].text;
            if (file.empty())
                picture = OneDot({use.without, use.without, use.without, 1});
            else if (!Take(file, picture, error))
                return false;
            else if (!band)
                picture.repeats = c["repeats"][use.name].number != 0;
            picture.cube = use.binding == MIRROR && eyes;
            if (picture.cube)
                picture.onEdge = 1;
            draw.pictures[use.binding] = &picture;
        }
        return true;
    }

    // All that it needs in the rows of a frame. With `lamps` in place of its own.
    Numbers PutIn(Rows& rows, const std::vector<Lamp>* lamps)
    {
        const json::Value& n = c["numbers"];
        Numbers numbers{};
        FillRows(numbers.toScreen, n["to screen"]);
        slots = Give(n, numbers, rows, lamps);
        const std::vector<float> bones = Bones();
        numbers.firstBone = rows.PutBones(bones.data(), static_cast<std::uint32_t>(bones.size() / 12));
        if (c["cut-off"].kind == json::Value::Kind::Number)
            numbers.cutOff = CutOffFor(static_cast<std::uint8_t>(c["cut-off"].number));
        return numbers;
    }
};

int DrawOne(card::Card& card, char** words)
{
    Case one;
    std::string error;
    if (!one.Read(words[0], error))
        return Fail(error);
    std::vector<float> depth, colour, seen;
    card::Draw corners = one.draw;
    corners.vertex = "seen_" + corners.vertex;
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &colour, depth, error) ||
        !card.Corners(corners, SeenWith(corners.vertex, one.slots), seen, error))
        return Fail(error);
    return Save(words[1], one.Cut(one.c["colours"], colour, 3)) && Save(words[2], seen) ? 0 : Fail("cannot write");
}

// A picture that is a slope in both directions: each part has its value in the middle, and how much it changes over the
// whole width and the whole height. In the middle of what comes out stands what the slope has at `at`.
card::Picture Slope(const float (&parts)[4][3], const float (&at)[2])
{
    constexpr std::uint32_t SIDE = 64;
    std::vector<float> dots;
    for (std::uint32_t y = 0; y < SIDE; ++y)
        for (std::uint32_t x = 0; x < SIDE; ++x)
            for (const auto& part : parts)
                dots.push_back(part[0] + part[1] * (at[0] - 1 + (static_cast<float>(x) + 0.5f) / 64) +
                               part[2] * (at[1] - 1 + (static_cast<float>(y) + 0.5f) / 64));
    card::Picture p = PictureOf(SIDE, SIDE, dots, true);
    p.repeats = false;
    return p;
}

// Each point is a corner of its own that lands on one pixel, with everything as light.json gives it. So the light comes
// from both halves as they are. With `moves` the picture tells its own place instead, in full white light.
int LightAll(card::Card& card, const char* from, const char* to, bool moves)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no light.json");
    struct Row
    {
        float place[3], picture[2], facing[3], right[3], up[3], colour[3];
    };
    std::vector<json::Value> points;
    std::size_t fineFrom = 0, fineTo = 0; // For these the ways of the light are worked out at the pixel.
    for (const char* group :
         {"plain", "lamps", "stone", "lamp", "shine", "glow", "fog", "fading", "all lamps", "all lamps, shine", "skin",
          "skin, lamp", "skin, fog", "eyes", "hair", "hair, lamps", "hair, fog"})
    {
        if (std::strcmp(group, "all lamps") == 0)
            fineFrom = points.size();
        if (std::strcmp(group, "skin") == 0)
            fineTo = points.size();
        for (const json::Value& p : all[group].list)
            if (!moves || !p["colour slope"].list.empty())
                points.push_back(p);
    }
    card::Picture band;
    if (!all["hair"].list.empty())
    {
        const std::string path = from;
        const std::size_t slash = path.find_last_of("/\\");
        if (!LoadPicture((slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "pictures/band.dds", band))
            return Fail("no band.dds");
    }
    const std::uint32_t width = static_cast<std::uint32_t>(points.size());
    std::vector<card::Mesh> meshes(points.size());
    std::vector<card::Picture> pictures(5 * points.size());
    std::vector<card::Draw> draws(points.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const json::Value& p = points[i];
        Row row{};
        row.picture[0] = row.picture[1] = 0.5f;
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
        const bool deep = !p["colour slope"].list.empty();
        for (std::size_t k = 0; k < 3; ++k)
        {
            Four four = {};
            Fill(four, p[names[k]]);
            if (deep && k < 2)
            {
                float parts[4][3] = {}, at[2] = {};
                for (std::size_t part = 0; part < 4; ++part)
                    Fill(parts[part], p[k == 0 ? "colour slope" : "bump slope"].list.at(part));
                Fill(at, p["picture place"]);
                if (moves)
                {
                    const float across[3] = {1 - at[0], 1, 0}, down[3] = {1 - at[1], 0, 1};
                    std::memcpy(parts[0], across, sizeof(across));
                    std::memcpy(parts[1], down, sizeof(down));
                }
                pictures[5 * i + k] = Slope(parts, at);
                continue;
            }
            pictures[5 * i + k] = OneDot(four);
        }
        const bool skin = !p["face tone"].list.empty(), eyes = !p["mirror"].list.empty(),
                   hair = !p["layer"].list.empty();
        for (std::size_t k = 0; k < 2 && (skin || eyes || hair); ++k)
        {
            Four four = {0, 0, 0, 1};
            Fill(four, p[eyes ? "mirror" : hair ? "layer" : k == 0 ? "face tone" : "face detail"]);
            pictures[5 * i + 3 + k] = OneDot(four);
            pictures[5 * i + 3 + k].cube = eyes;
        }

        Numbers numbers{};
        LandOn(numbers.toScreen, i, width, p["to screen"], row.place); // An eye has none.
        card::Draw& draw = draws[i];
        draw.rows.assign(100, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        const std::string with = "_" + std::to_string(Give(p, numbers, rows)) +
                                 (deep                                    ? "_depth"
                                  : skin                                  ? "_skin"
                                  : hair || (i >= fineFrom && i < fineTo) ? "_fine"
                                                                          : "");
        if (moves)
        {
            Light white{};
            white.sky[0] = white.sky[1] = white.sky[2] = 1;
            numbers.light = rows.Put(white);
            numbers.has = 0;
        }
        draw.numbers = BytesOf(numbers);
        draw.vertex = "seen_thing" + with + ".vert";
        draw.pixel = "thing" + with +
                     (hair           ? "_hair.frag"
                      : deep || skin ? ".frag"
                                     : "_glow.frag"); // Without own light it gives none.
        draw.points = true;
        draw.mesh = &mesh;
        draw.pictures = {&pictures[5 * i], &pictures[5 * i + 1], &pictures[5 * i + 2]};
        if (skin || hair)
            draw.pictures = {&pictures[5 * i],
                             &pictures[5 * i + 1],
                             nullptr,
                             nullptr,
                             nullptr,
                             nullptr,
                             nullptr,
                             nullptr,
                             &pictures[5 * i + 3],
                             hair ? &band : &pictures[5 * i + 4]};
        if (eyes)
        {
            draw.vertex = "seen_mirror.vert";
            draw.pixel = "mirror.frag";
            draw.pictures = {&pictures[5 * i], &pictures[5 * i + 3]};
        }
    }
    std::vector<float> colour, depth, alpha, result;
    std::string error;
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error, &alpha))
        return Fail(error);
    for (std::size_t i = 0; i < points.size(); ++i)
        if (moves)
            result.insert(result.end(), {colour[3 * i] - 0.5f, colour[3 * i + 1] - 0.5f});
        else
            result.insert(result.end(), {colour[3 * i], colour[3 * i + 1], colour[3 * i + 2], alpha[i]});
    return Save(to, result) ? 0 : Fail("cannot write");
}

int TimeOne(card::Card& card, const char* path, const std::vector<Lamp>* lamps = nullptr, const char* kind = "")
{
    Case one;
    std::string error;
    std::vector<float> depth, colour;
    double nanoseconds = 0;
    if (!one.Read(path, error, lamps))
        return Fail(error);
    for (std::string* name : {&one.draw.vertex, &one.draw.pixel})
        name->insert(name->find('.'), kind);
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, &colour, depth, error) ||
        !card.Time(one.width, one.height, one.draw, true, nanoseconds, error))
        return Fail(error);
    std::size_t pixels = 0;
    for (const float z : depth)
        pixels += z < 1;
    std::printf("%-20s %5u corners %7zu pixels %3zu lamps%s  %6.2f microseconds a draw\n", one.c["name"].text.c_str(),
                one.mesh.Rows(), pixels, lamps ? lamps->size() : one.c["numbers"]["lamps"].list.size(), kind,
                nanoseconds / 1000);
    return 0;
}

// So many lamps that reach the whole thing.
std::vector<Lamp> LampsAround(int count)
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
    return lamps;
}

int TimeLamps(card::Card& card, const char* path)
{
    for (const int count : {0, 1, 2, 4, 8})
    {
        const std::vector<Lamp> lamps = LampsAround(count);
        for (const char* kind : {"", "_matt", "_fine"})
            if ((count > 0 || std::strcmp(kind, "_matt") != 0) && TimeOne(card, path, &lamps, kind))
                return 1;
    }
    return 0;
}

int TimeMany(card::Card& card, char** paths, std::size_t count)
{
    constexpr std::uint32_t WIDE = 1920, HIGH = 1080;
    constexpr std::size_t MANY = 500;
    std::string error;
    std::vector<float> depth, colour, first, firstDepth;
    std::vector<Case> cases(count);
    std::vector<std::array<float, 2>> middles(count); // Of the pixels that it covers, from -1 to 1.
    for (std::size_t i = 0; i < count; ++i)
    {
        Case& one = cases[i];
        if (!one.Read(paths[i], error) ||
            !card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, nullptr, depth, error))
            return Fail(error);
        if (one.draw.pixel.find("_holes") != std::string::npos || one.draw.pixel.find("_glow") != std::string::npos ||
            one.deep || one.draw.laid != card::Laid::Covers || one.c["numbers"]["has shine"].number != 0)
            return Fail("only for plain things without holes, shine, glow, depth and mixing");
        double x = 0, y = 0, pixels = 0;
        for (std::uint32_t at = 0; at < depth.size(); ++at)
            if (depth[at] < 1)
            {
                x += at % one.width;
                y += at / one.width;
                ++pixels;
            }
        middles[i] = {static_cast<float>(2 * x / pixels / one.width - 1),
                      static_cast<float>(1 - 2 * y / pixels / one.height)};
        std::printf("%-20s %5u corners %7.0f pixels\n", one.c["name"].text.c_str(), one.mesh.Rows(), pixels);
    }

    struct Room
    {
        const char* name;
        std::uint32_t slots; // 0: the smallest that is enough.
        const char* kind;
    };
    const Room rooms[] = {{"room for 8", 8, ""},
                          {"room for 4", 4, ""},
                          {"the smallest", 0, ""},
                          {"the smallest, matt", 0, "_matt"},
                          {"fine, room for 8", 8, "_fine"},
                          {"fine, the smallest", 0, "_fine"}};
    const std::vector<Lamp> none, four = LampsAround(4);
    for (const std::uint32_t outOf4 : {0u, 2u, 4u})
    {
        std::printf("%u %% with 4 lamps\n", 25 * outOf4);
        first.clear();
        // The same places and order each time.
        std::mt19937 chance(1);
        const auto between = [&](float low, float high)
        { return low + (high - low) * (static_cast<float>(chance() >> 8) / 16777216.0f); };
        std::vector<float> all(MANY * 300);
        Rows rows(all.data(), all.size() * 4);
        std::vector<card::Draw> things;
        std::vector<std::uint32_t> needs;
        for (std::size_t i = 0; i < MANY; ++i)
        {
            Case& one = cases[i % count];
            const bool lit = chance() % 4 < outOf4;
            Numbers numbers = one.PutIn(rows, lit ? &four : &none);
            // As large as in the case, somewhere else in the picture, and at a depth of its own.
            const float scale[2] = {static_cast<float>(one.width) / WIDE, static_cast<float>(one.height) / HIGH};
            const float nearer = between(0.5f, 1);
            for (std::size_t axis = 0; axis < 2; ++axis)
            {
                const float move = between(-1, 1) - scale[axis] * middles[i % count][axis];
                for (std::size_t k = 0; k < 4; ++k)
                    numbers.toScreen[axis][k] = scale[axis] * numbers.toScreen[axis][k] + move * numbers.toScreen[3][k];
            }
            for (float& x : numbers.toScreen[2])
                x *= nearer;
            card::Draw draw = one.draw;
            draw.rows.clear();
            draw.sharedRows = &all;
            draw.numbers = BytesOf(numbers);
            things.push_back(draw);
            needs.push_back(one.slots);
        }
        if (rows.Put(Light{}) == NONE)
            return Fail("too many rows");
        std::vector<std::size_t> order(MANY);
        for (std::size_t i = 0; i < MANY; ++i)
            order[i] = i;
        for (std::size_t i = MANY - 1; i > 0; --i)
            std::swap(order[i], order[chance() % (i + 1)]);

        for (const Room& room : rooms)
        {
            const bool matt = std::strcmp(room.kind, "_matt") == 0;
            if (matt && outOf4 == 0)
                continue;
            std::vector<card::Draw> draws;
            for (const std::size_t i : order)
            {
                card::Draw draw = things[i];
                const std::uint32_t slots = room.slots > 0 ? room.slots : needs[i];
                const std::string with = "_" + std::to_string(slots) + (matt && slots == 0 ? "" : room.kind);
                draw.vertex = draw.vertex.substr(0, draw.vertex.find('_')) + with + ".vert";
                draw.pixel = "thing" + with + ".frag";
                draws.push_back(draw);
            }
            for (const bool sorted : {false, true})
            {
                if (sorted)
                    std::stable_sort(draws.begin(), draws.end(),
                                     [](const card::Draw& a, const card::Draw& b) { return a.vertex < b.vertex; });
                std::size_t changes = 0;
                for (std::size_t i = 1; i < draws.size(); ++i)
                    changes += draws[i].vertex != draws[i - 1].vertex;
                card::Spent spent;
                if (!card.TimeAll(WIDE, HIGH, draws, spent, error) ||
                    !card.Render(WIDE, HIGH, {0, 0, WIDE, HIGH}, draws, &colour, depth, error))
                    return Fail(error);
                if (first.empty())
                {
                    first = colour;
                    firstDepth = depth;
                }
                // Whatever the shader, the picture must be the same. Only fine light is a little other light.
                std::size_t moved = 0, other = 0;
                float worst = 0;
                for (std::size_t i = 0; i < depth.size(); ++i)
                {
                    float off = 0;
                    for (std::size_t k = 3 * i; k < 3 * i + 3; ++k)
                        off = std::max(off, std::abs(colour[k] - first[k]));
                    if (depth[i] != firstDepth[i])
                        ++moved;
                    else
                    {
                        other += off > 1e-3f;
                        worst = std::max(worst, off);
                    }
                }
                std::printf(
                    "  %-20s %-8s %4zu changes  card %7.0f  processor %7.0f microseconds  other depth %zu, other "
                    "colour %zu, at most %.5f\n",
                    room.name, sorted ? "sorted" : "random", changes, spent.card / 1000, spent.processor / 1000, moved,
                    other, static_cast<double>(worst));
            }
        }
    }
    return 0;
}

// White light from straight above for a corner that faces up: its two other ways count for nothing here.
struct CrownRow
{
    Three place, facing{0, 0, 1}, right{}, up{}, colour{1, 1, 1}, weights{};
    float picture[2] = {0.5f, 0.5f};
    std::uint8_t bones[4] = {0, 1, 2, 3};
};

struct CrownPoint
{
    CrownRow row{};
    Light light{};
    Thing thing{};
    TurnedCrowns crowns{};
    Lamp lamp{};
    std::vector<float> bones;
    std::string kind; // Of the shader.
    Four colour{1, 1, 1, 0.5f}, bump{0.5f, 0.5f, 1, 0};
    bool lit = false, shines = false;
    float less = 0; // To be taken off the colour that comes out.
};

// What the point says about the light, given to the sun, the sky, a lamp and a glow as its kind has them.
CrownPoint LightPoint(const json::Value& p)
{
    CrownPoint c;
    const std::string& kind = p["kind"].text;
    const auto has = [&](const char* word) { return kind.find(word) != std::string::npos; };
    const bool skin = has("skin"), glows = has("glow");
    c.lit = has("lamp");
    c.shines = has("shine");
    c.kind = skin ? "_skin" : has("depth") ? "_depth" : glows ? "_glow" : has("all lamps") ? "_fine" : "";
    // Some colours are below zero, where light may not go. So there is more of it, and the same is taken off again.
    c.less = c.shines ? 0.0f : 4.0f;
    // A quarter of the sun comes from the shine.
    const float part = c.shines ? 0.75f : 1.0f;
    c.colour[0] = c.colour[1] = c.colour[2] = part;
    c.bump[3] = c.shines ? 0.25f : 0.0f;
    // Skin is seen from its edge, where every light counts for half more.
    const float more = skin ? 1.5f : 1.0f;
    c.thing.eye[skin ? 0 : 2] = 1e7f;
    c.thing.sunWay[2] = 1;
    c.thing.shinePower = 30;
    c.lamp.place[2] = 1000;
    float full[3] = {}, without[3] = {};
    Fill(full, p["with full sun"]);
    Fill(without, p["without the sun"]);
    for (int k = 0; k < 3; ++k)
    {
        const float rest = c.lit || glows ? without[k] / 2 : 0;
        c.light.sun[k] = (full[k] - without[k]) / more;
        c.light.sky[k] = (without[k] - rest) / part + c.less;
        c.lamp.light[k] = c.lit ? rest / more : 0;
        c.thing.ownLight[k] = glows ? rest : 0;
    }
    c.crowns.crowns = septim::common::CrownsOf({-10, -10}, 20, {0, 0}, 4);
    return c;
}

// A corner where the point says, in white light.
CrownPoint PlacePoint(const json::Value& p)
{
    CrownPoint c;
    c.kind = p["kind"].text == "skin" ? "_skin" : "";
    c.crowns = crowns::ReadTurned(p["crown shadow"], p["stands"]);
    for (std::size_t k = 0; k < 3; ++k)
    {
        c.row.place[k] = p["place in the model"].list.at(k).Float();
        c.light.sun[k] = 1;
    }
    Three faces = c.row.facing;
    if (!p["bones"].list.empty())
    {
        faces = {};
        for (std::size_t bone = 0; bone < 4; ++bone)
            for (std::size_t r = 0; r < 3; ++r)
            {
                float row[4] = {};
                Fill(row, p["bones"].list.at(bone).list.at(r));
                c.bones.insert(c.bones.end(), row, row + 4);
                faces[r] += p["weights"].list.at(bone).Float() * row[2];
            }
        for (std::size_t k = 0; k < 3; ++k)
            c.row.weights[k] = p["weights"].list.at(k).Float();
    }
    const float length = std::sqrt(faces[0] * faces[0] + faces[1] * faces[1] + faces[2] * faces[2]);
    for (std::size_t k = 0; k < 3; ++k)
    {
        c.thing.sunWay[k] = faces[k] / length;
        c.thing.eye[k] = 1e7f * faces[k] / length;
    }
    return c;
}

int CrownsAll(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no crown-shadow-more.json");
    std::vector<CrownPoint> points;
    std::vector<const json::Value*> origins;
    for (const json::Value& p : all["light"].list)
    {
        points.push_back(LightPoint(p));
        origins.push_back(&p);
    }
    for (const json::Value& p : all["places"].list)
        if (p["kind"].text != "trunk")
        {
            points.push_back(PlacePoint(p));
            origins.push_back(&p);
        }
    const std::size_t count = points.size() * crowns::LOOKS;
    const std::uint32_t width = static_cast<std::uint32_t>(count);
    const card::Picture white = OneDot({1, 1, 1, 1}), tone = OneDot({0.5f, 0.5f, 0.5f, 1}),
                        detail = OneDot({0.25f, 0.25f, 0.25f, 1});
    std::vector<card::Picture> colours, bumps;
    std::vector<card::Mesh> meshes;
    for (const CrownPoint& c : points)
    {
        colours.push_back(OneDot(c.colour));
        bumps.push_back(OneDot(c.bump));
        meshes.push_back(MeshOf(std::vector<CrownRow>{c.row}, {{PLACE, 3, offsetof(CrownRow, place)},
                                                               {PICTURE_PLACE, 2, offsetof(CrownRow, picture)},
                                                               {FACING, 3, offsetof(CrownRow, facing)},
                                                               {RIGHT, 3, offsetof(CrownRow, right)},
                                                               {UP, 3, offsetof(CrownRow, up)},
                                                               {CORNER_COLOUR, 3, offsetof(CrownRow, colour)}}));
        if (!c.bones.empty())
        {
            meshes.back().values.push_back({WEIGHTS, 3, offsetof(CrownRow, weights)});
            meshes.back().values.push_back({BONES, 0, offsetof(CrownRow, bones)});
        }
    }
    std::vector<card::Draw> draws(count);
    std::vector<crowns::Look> looks(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::size_t at = i / crowns::LOOKS;
        const CrownPoint& c = points[at];
        looks[i] = crowns::LookOf(*origins[at], i % crowns::LOOKS);
        looks[i].mask.repeats = false;
        card::Draw& draw = draws[i];
        draw.rows.assign(200, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        Numbers numbers{};
        LandOn(numbers.toScreen, i, width, {}, {});
        numbers.light = rows.Put(c.light);
        numbers.thing = rows.Put(c.thing, &c.lamp, c.lit ? 1 : 0, &c.crowns);
        numbers.firstBone = rows.PutBones(c.bones.data(), static_cast<std::uint32_t>(c.bones.size() / 12));
        numbers.has = HasLamps(c.lit ? 1 : 0) | (c.shines ? SHINE : 0);
        draw.numbers = BytesOf(numbers);
        const std::string room = c.lit ? "_2" : "_0";
        draw.vertex =
            (c.bones.empty() ? "seen_thing" : "seen_body") + room + (c.kind == "_glow" ? "" : c.kind) + ".vert";
        draw.pixel = "thing" + room + c.kind + "_crowns.frag";
        draw.points = true;
        draw.mesh = &meshes[at];
        draw.pictures.assign(CROWN_PATTERN + 1, nullptr);
        draw.pictures[PICTURE] = &colours[at];
        draw.pictures[BUMPS] = &bumps[at];
        draw.pictures[GLOW] = &white;
        draw.pictures[FACE_TONE] = &tone;
        draw.pictures[FACE_DETAIL] = &detail;
        draw.pictures[CROWN_MASK] = &looks[i].mask;
        draw.pictures[CROWN_PATTERN] = &looks[i].pattern;
    }
    std::vector<float> colour, depth;
    std::string error;
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error))
        return Fail(error);
    for (std::size_t i = 0; i < colour.size(); ++i)
        colour[i] -= points[i / (3 * crowns::LOOKS)].less;
    return Save(to, crowns::Answers(colour)) ? 0 : Fail("cannot write");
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
    if ((what == "light" || what == "moves") && count == 4)
        return LightAll(*card, words[2], words[3], what == "moves");
    if (what == "crowns" && count == 4)
        return CrownsAll(*card, words[2], words[3]);
    if ((what == "time" || what == "lamps") && count > 2)
    {
        for (int i = 2; i < count; ++i)
            if (what == "time" ? TimeOne(*card, words[i]) : TimeLamps(*card, words[i]))
                return 1;
        return 0;
    }
    if (what == "many" && count > 2)
        return TimeMany(*card, words + 2, static_cast<std::size_t>(count - 2));
    return Fail("things_case draw CASE RESULT SEEN, things_case light or moves LIGHT RESULT, things_case crowns POINTS "
                "RESULT, or things_case time, lamps "
                "or many CASE...");
}
