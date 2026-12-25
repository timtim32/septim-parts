// Draws recorded draws of the describing side on the graphics card, for compare_cases.py to judge.
//     foliage_case draw CASE RESULT SEEN [ROCK RUSTLE]
//         RESULT: the piece that the case names. SEEN: what the vertex half gives for each corner. Both plain floats.
//         ROCK and RUSTLE are added to the phases.
//     foliage_case light LIGHT RESULT
//         The light on the single points of light.json, three floats each. For those of trees that are one flat picture
//         eight: where the corner lands, 1 when it is shown, and the light.
//     foliage_case crowns POINTS RESULT
//         The trunks among the "places" of crown-shadow-more.json: seven numbers for each, see CrownCase.h.
//     foliage_case time CASE...
//         The time on the card for one draw of each.
#include "CrownCase.h"
#include "septim/foliage/Foliage.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

using namespace septim::foliage;
using namespace recording;

namespace
{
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

// ---- Trees that are one flat picture ----

constexpr std::uint32_t FLAT_FLOATS = 11; // What the vertex half gives for a corner.

card::Mesh MeshOf(const std::vector<FarTree>& trees)
{
    return made::MeshOf(
        trees, {{TREE_STANDS, 4, offsetof(FarTree, place)}, {TREE_BRIGHTNESS, 1, offsetof(FarTree, brightness)}});
}

FarTree FarTreeOf(const json::Value& from)
{
    FarTree tree{};
    Fill(tree.place, from["place"]);
    tree.size = from["size"].Float();
    tree.brightness = from["brightness"].Float();
    return tree;
}

// What a case and a point of light.json have alike: the light, the camera and the far end. Without `ends` no tree is
// too far away.
void PutFlat(const json::Value& n, bool far, bool ends, FlatNumbers& numbers, card::Draw& draw)
{
    draw.rows.assign(20, 0.0f);
    Rows rows(draw.rows.data(), draw.rows.size() * 4);
    Fill(numbers.sunWay, n["sun way"]);
    Light light{};
    Fill(light.sky, n["sky light"]);
    Fill(light.sun, n["sun light"]);
    Fill(light.fog, n["fog"]["colour"]);
    SetFog(light, n["fog"]["near end"].Float(), n["fog"]["far end"].Float());
    numbers.light = rows.Put(light);
    if (far)
    {
        Woods woods{};
        float eye[3] = {}, look[3] = {};
        Fill(eye, n["eye"]);
        Fill(look, n["look"]);
        SetView(woods, eye, look);
        SetEnd(woods, ends ? n["fade"]["begins"].Float() : 1e9f, n["fade"]["over"].Float());
        numbers.woods = rows.Put(woods);
    }
    numbers.sizeShift = far ? FAR_SIZE_SHIFT : CARD_SIZE_SHIFT; // The recordings were made with the game as it comes.
    draw.vertex = far ? "far_tree.vert" : "tree_card.vert";
    draw.pixel = far ? "far_tree.frag" : "tree_card.frag";
}

struct Case : Recorded
{
    card::Picture pictures[2];
    card::Mesh trees;         // Far trees only.
    std::uint32_t floats = 0; // What the vertex half gives for a corner.
    bool shadow = false;

    bool Read(const std::string& path, float rock, float rustle, std::string& error)
    {
        if (!Open(path, error))
            return false;
        const std::string& kind = c["kind"].text;
        if (kind == "far trees" || kind == "tree card")
            return ReadFlat(kind == "far trees", error);
        if (c["numbers"]["group wind"].list.empty())
        {
            error = "no case of leaves, a trunk or a flat tree: " + path;
            return false;
        }
        shadow = c["side"].kind == json::Value::Kind::Number;
        const json::Value& n = c["numbers"];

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
        FillRows(numbers.toScreen, n["to screen"]);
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
        draw.numbers = BytesOf(numbers);

        const std::string names[2] = {(shadow ? c["picture"]["file"] : c["pictures"]["colour"]).text,
                                      c["pictures"]["bump"].text};
        for (int i = 0; i < 2; ++i)
            if (!names[i].empty())
            {
                if (!Take(names[i], pictures[i], error))
                    return false;
                draw.pictures.push_back(&pictures[i]);
            }
        return true;
    }

    bool ReadFlat(bool far, std::string& error)
    {
        const json::Value& n = c["numbers"];
        Add("place", PLACE, 3);
        Add("picture place", PICTURE_PLACE, 2);
        Add("facing", FACING, 3);
        FlatNumbers numbers{};
        FillRows(numbers.toScreen, n["to screen"]);
        numbers.cutOff =
            far ? FAR_CUT_OFF : CutOffFor(static_cast<std::uint8_t>(std::lround(c["cut-off"].number * 255)));
        PutFlat(n, far, true, numbers, draw);
        if (far)
        {
            // The case repeats the four corners for each tree, with the number of the tree. Here they are there once.
            const std::size_t bytes = 4 * std::size_t{mesh.rowBytes}, count = n["copies"].list.size(),
                              copy = At("copy");
            bool alike = mesh.rows.size() == bytes * count && mesh.triangles.size() == 6 * count;
            for (std::size_t i = 0; alike && i < 4 * count; ++i)
            {
                const std::uint8_t* const row = &mesh.rows[i * mesh.rowBytes];
                float of;
                std::memcpy(&of, row + copy, 4);
                alike = std::memcmp(row, &mesh.rows[i % 4 * mesh.rowBytes], copy) == 0 &&
                        static_cast<std::size_t>(of) == i / 4;
            }
            if (!alike)
            {
                error = "the trees do not stand behind each other with the same four corners";
                return false;
            }
            mesh.rows.resize(bytes);
            mesh.triangles.resize(6);
            std::vector<FarTree> all;
            for (const json::Value& tree : n["copies"].list)
                all.push_back(FarTreeOf(tree));
            trees = MeshOf(all);
            draw.copies = &trees;
        }
        draw.numbers = BytesOf(numbers);
        floats = FLAT_FLOATS;
        if (!Take(c["pictures"]["colour"].text, pictures[0], error))
            return false;
        pictures[0].repeats = false;
        draw.pictures = {&pictures[0]};
        return true;
    }
};

int DrawOne(card::Card& card, char** words, float rock, float rustle)
{
    Case one;
    std::string error;
    if (!one.Read(words[0], rock, rustle, error))
        return Fail(error);
    std::vector<float> depth, colour, seen;
    card::Draw corners = one.draw;
    corners.vertex = "seen_" + corners.vertex;
    if (!card.Render(one.width, one.height, {0, 0, one.width, one.height}, {one.draw}, one.shadow ? nullptr : &colour,
                     depth, error) ||
        !card.Corners(corners, one.floats, seen, error))
        return Fail(error);
    const json::Value& d = one.c[one.shadow ? "depth" : "colours"];
    // What was drawn beside the piece would be missed otherwise.
    std::printf("%s: %zu pixels beside the piece\n", card.Name().c_str(), Drawn(depth) - Drawn(one.Cut(d, depth, 1)));
    return Save(words[1], one.shadow ? one.Cut(d, depth, 1) : one.Cut(d, colour, 3)) && Save(words[2], seen)
               ? 0
               : Fail("cannot write");
}

// The points of trees that are one flat picture, as LightAll does those of leaves and trunks: far trees first, then
// tree cards.
int LightFlat(card::Card& card, const json::Value& all, const char* to)
{
    std::vector<json::Value> points = all["far trees"].list;
    const std::size_t far = points.size();
    points.insert(points.end(), all["tree card"].list.begin(), all["tree card"].list.end());
    const std::uint32_t width = static_cast<std::uint32_t>(points.size());
    struct Row
    {
        float place[3], picture[2], facing[3];
    };
    std::vector<card::Mesh> meshes(points.size()), trees(points.size());
    std::vector<card::Picture> pictures(points.size());
    std::vector<card::Draw> draws(points.size());
    std::vector<float> lands, seen, colour, depth, result;
    std::string error;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const json::Value& p = points[i];
        Row row{};
        Fill(row.place, p["corner"]);
        Fill(row.facing, p["facing"]);
        meshes[i] = made::MeshOf(std::vector<Row>{row}, {{PLACE, 3, offsetof(Row, place)},
                                                         {PICTURE_PLACE, 2, offsetof(Row, picture)},
                                                         {FACING, 3, offsetof(Row, facing)}});
        Four dot = {};
        Fill(dot, p["picture"]);
        pictures[i] = OneDot(dot);
        card::Draw& draw = draws[i];
        draw.mesh = &meshes[i];
        draw.pictures = {&pictures[i]};
        if (i < far)
        {
            trees[i] = MeshOf(std::vector<FarTree>{FarTreeOf(p["tree"])});
            draw.copies = &trees[i];
        }
        FlatNumbers numbers{};
        numbers.cutOff = i < far ? FAR_CUT_OFF : CutOffFor(static_cast<std::uint8_t>(p["cut-off"].number));

        // Where it lands, with its own camera, also when it is too far away to be there.
        FillRows(numbers.toScreen, p["to screen"]);
        PutFlat(p, i < far, false, numbers, draw);
        draw.numbers = BytesOf(numbers);
        draw.vertex = "seen_" + draw.vertex;
        if (!card.Corners(draw, FLAT_FLOATS, seen, error))
            return Fail(error);
        lands.insert(lands.end(), seen.begin(), seen.begin() + 4);

        // And its light, on a dot of its own.
        std::memset(numbers.toScreen, 0, sizeof(numbers.toScreen));
        LandOn(numbers.toScreen, i, width, {seen[0], seen[1], seen[2], seen[3]});
        PutFlat(p, i < far, true, numbers, draw);
        draw.numbers = BytesOf(numbers);
        draw.vertex = "seen_" + draw.vertex;
        draw.points = true;
    }
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error))
        return Fail(error);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        for (std::size_t k = 0; k < 4; ++k)
            result.push_back(lands[4 * i + k]);
        result.push_back(depth[i] < 1 ? 1.0f : 0.0f);
        for (std::size_t k = 0; k < 3; ++k)
            result.push_back(colour[3 * i + k]);
    }
    return Save(to, result) ? 0 : Fail("cannot write");
}

// Each point is a corner of its own that lands on one pixel, with everything as light.json gives it. So the light comes
// from both halves as they are.
int LightAll(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no light.json");
    if (!all["far trees"].list.empty())
        return LightFlat(card, all, to);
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
        mesh.rows = BytesOf(row);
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
            Four four = {1, 1, 1, 1};
            Fill(four, p[names[k]]);
            pictures[2 * i + k] = OneDot(four);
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
        draw.numbers = BytesOf(numbers);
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
    const std::size_t pixels = Drawn(depth);
    std::printf("%-26s %5u corners %7zu pixels  %6.2f microseconds a draw\n", one.c["name"].text.c_str(),
                one.mesh.Rows() * (one.draw.copies ? one.trees.Rows() : 1), pixels, nanoseconds / 1000);
    return 0;
}

// Bark in white light from straight above, that faces up: its two other ways count for nothing here.
struct CrownRow
{
    Three place, facing{0, 0, 1}, right{}, up{};
    float picture[2] = {0.5f, 0.5f}, share = 0, group = 0, shade = 1, unused = 0;
};

int CrownsAll(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no crown-shadow-more.json");
    std::vector<const json::Value*> points;
    for (const json::Value& p : all["places"].list)
        if (p["kind"].text == "trunk")
            points.push_back(&p);
    const std::size_t count = points.size() * crowns::LOOKS;
    const std::uint32_t width = static_cast<std::uint32_t>(count);
    const card::Picture white = OneDot({1, 1, 1, 1}), flat = OneDot({0.5f, 0.5f, 1, 0});
    std::vector<card::Mesh> meshes(count);
    std::vector<card::Draw> draws(count);
    std::vector<crowns::Look> looks(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const json::Value& p = *points[i / crowns::LOOKS];
        looks[i] = crowns::LookOf(p, i % crowns::LOOKS);
        looks[i].mask.repeats = false;
        CrownRow row;
        for (std::size_t k = 0; k < 3; ++k)
            row.place[k] = p["place in the model"].list.at(k).Float();
        row.share = p["share"].Float();
        meshes[i] = made::MeshOf(std::vector<CrownRow>{row}, {{PLACE, 3, offsetof(CrownRow, place)},
                                                              {PICTURE_PLACE, 2, offsetof(CrownRow, picture)},
                                                              {TREE_VALUES, 4, offsetof(CrownRow, share)},
                                                              {FACING, 3, offsetof(CrownRow, facing)},
                                                              {BARK_RIGHT, 3, offsetof(CrownRow, right)},
                                                              {BARK_UP, 3, offsetof(CrownRow, up)}});
        card::Draw& draw = draws[i];
        draw.rows.assign(200, 0.0f);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        Wind wind = NoWind();
        FillRows(wind.group[0], p["bent wholly"]);
        Light light{};
        light.sun[0] = light.sun[1] = light.sun[2] = 1;
        TreeLight tree{};
        tree.sunWay[2] = 1;
        const TurnedCrowns turned = crowns::ReadTurned(p["crown shadow"], p["stands"]);
        Numbers numbers{};
        LandOn(numbers.toScreen, i, width, {}, {});
        numbers.wind = rows.Put(wind);
        numbers.light = rows.Put(light);
        numbers.tree = rows.Put(tree, &turned);
        draw.numbers = BytesOf(numbers);
        draw.vertex = "seen_trunk.vert";
        draw.pixel = "trunk_crowns.frag";
        draw.points = true;
        draw.mesh = &meshes[i];
        draw.pictures.assign(CROWN_PATTERN + 1, nullptr);
        draw.pictures[0] = &white;
        draw.pictures[1] = &flat;
        draw.pictures[CROWN_MASK] = &looks[i].mask;
        draw.pictures[CROWN_PATTERN] = &looks[i].pattern;
    }
    std::vector<float> colour, depth;
    std::string error;
    if (!card.Render(width, 1, {0, 0, width, 1}, draws, &colour, depth, error))
        return Fail(error);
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
    if (what == "draw" && (count == 5 || count == 7))
        return DrawOne(*card, words + 2, count == 7 ? std::strtof(words[5], nullptr) : 0,
                       count == 7 ? std::strtof(words[6], nullptr) : 0);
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
    return Fail("foliage_case draw CASE RESULT SEEN [ROCK RUSTLE], foliage_case light LIGHT RESULT, foliage_case "
                "crowns POINTS RESULT, or foliage_case "
                "time CASE...");
}
