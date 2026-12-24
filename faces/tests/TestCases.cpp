// Every made-up case of the describing side. The answers in them come from the present functions.
#include "CaseFiles.h"
#include "Check.h"

using namespace septim::faces;

namespace
{
constexpr std::uint32_t ALL = 0xFFFFFFFF;

template <class T> std::vector<int> Whole(const std::vector<T>& values)
{
    return std::vector<int>(values.begin(), values.end());
}
void Whole(const json::Value& value, std::vector<int>& to)
{
    for (const json::Value& v : value.list)
        if (v.kind == json::Value::Kind::Number)
            to.push_back(static_cast<int>(v.number));
        else
            Whole(v, to);
}

// Bit for bit, so that also a zero with a minus counts.
bool Same(const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}

void CheckShape(const ShapeFile& file, const json::Value& answer)
{
    CHECK_EQ(file.key, answer["key"].number);
    CHECK_EQ(file.even, answer["even"].list.size());
    CHECK_EQ(file.uneven, answer["uneven"].list.size());
    std::vector<float> scales;
    std::vector<int> steps;
    for (const char* kind : {"even", "uneven"})
        for (const json::Value& direction : answer[kind].list)
        {
            scales.push_back(Bits(direction["scale"]));
            Whole(direction["moves"], steps);
        }
    CHECK_EQ(file.scales.size(), scales.size());
    if (file.points != 0) // The case does not tell the scales of a file without points.
        CHECK(Same(file.scales, scales));
    CHECK(Whole(file.steps) == steps);
    CHECK_EQ(file.steps.size(), scales.size() * file.points * 3);
}

void CheckColour(const ColourFile& file, const json::Value& answer)
{
    CHECK_EQ(file.key, answer["key"].number);
    CHECK_EQ(file.even, answer["even"].list.size());
    CHECK_EQ(file.uneven, answer["uneven"].list.size());
    std::vector<float> scales;
    std::vector<int> colours;
    for (const char* kind : {"even", "uneven"})
        for (const json::Value& direction : answer[kind].list)
        {
            scales.push_back(Bits(direction["scale"]));
            for (const char* colour : {"r", "g", "b"})
                Whole(direction[colour], colours);
        }
    CHECK(Same(file.scales, scales));
    CHECK(Whole(file.colours) == colours);
}

void CheckMovements(const MovementFile& file, const json::Value& answer)
{
    CHECK_EQ(file.points, answer["points_of_model"].number);
    CHECK(Same(file.places, Numbers(answer["points"])));
    REQUIRE(file.differences.size() == answer["differences"].list.size());
    std::vector<float> now, then;
    for (std::size_t i = 0; i < file.differences.size(); ++i)
    {
        const json::Value& move = answer["differences"].list[i];
        CHECK_EQ(file.differences[i].name, move["name"].text);
        Flatten(move["moves"], then);
        for (std::size_t k = 0; k < std::size_t{file.points} * 3; ++k)
            now.push_back(file.steps[i * file.points * 3 + k] * file.differences[i].scale);
    }
    CHECK(Same(now, then));
    REQUIRE(file.positions.size() == answer["positions"].list.size());
    std::vector<int> which;
    for (std::size_t i = 0; i < file.positions.size(); ++i)
    {
        const json::Value& move = answer["positions"].list[i];
        CHECK_EQ(file.positions[i].name, move["name"].text);
        CHECK_EQ(file.positions[i].first, move["first"].number);
        CHECK_EQ(file.positions[i].count, move["which"].list.size());
        Whole(move["which"], which);
    }
    CHECK(Whole(file.which) == which);
}

void CheckSliders(const Sliders& sliders, const json::Value& answer)
{
    std::vector<float> directions;
    REQUIRE(sliders.names.size() == answer.list.size());
    for (std::size_t i = 0; i < sliders.names.size(); ++i)
    {
        CHECK_EQ(sliders.names[i], answer.list[i]["name"].text);
        Flatten(answer.list[i]["weights"], directions);
    }
    CHECK(Same(sliders.directions, directions));
}

void CheckControl(const ControlFile& file, const json::Value& answer)
{
    CHECK_EQ(file.shapeKey, answer["keys"].list[0].number);
    CHECK_EQ(file.colourKey, answer["keys"].list[1].number);
    CheckSliders(file.shape, answer["shape_even"]);
    CheckSliders(file.colour, answer["colour_even"]);
    CHECK_EQ(file.unevenSliders, answer["shape_uneven"].list.size());
}

template <class T, class... More> bool ReadCase(const std::string& name, T& file, More... more)
{
    const File bytes = Load("files/" + name);
    std::string error;
    const bool ok = Read(bytes.data(), bytes.size(), file, error, more...);
    CHECK_EQ(ok, error.empty());
    return ok;
}

// Reads a file, and holds it to the answer when both say yes.
template <class T, class... More>
void Check(const json::Value& c, void (*hold)(const T&, const json::Value&), More... more)
{
    T file;
    const bool ok = ReadCase(c["file"].text, file, more...);
    if (check::Report(ok == (c["answer"]["ok"].number != 0), "reads or refuses", __FILE__, __LINE__, c["file"].text) &&
        ok)
        hold(file, c["answer"]);
}
} // namespace

TEST_CASE("cases: what is in every file, and which are refused")
{
    const std::vector<json::Value> cases = Cases("reading.json");
    CHECK_EQ(cases.size(), 52u);
    for (const json::Value& c : cases)
    {
        const std::string name = c["file"].text;
        if (EndsWith(name, ".egm"))
            Check(c, CheckShape);
        else if (EndsWith(name, ".egt"))
            Check(c, CheckColour, ALL);
        else if (EndsWith(name, ".tri"))
            Check(c, CheckMovements);
        else
            Check(c, CheckControl);
    }
}

TEST_CASE("cases: points moved to a shape")
{
    const std::vector<json::Value> cases = Cases("shaped.json");
    CHECK_EQ(cases.size(), 30u);
    for (const json::Value& c : cases)
    {
        ShapeFile file;
        const bool there = c["file"].text != "not-there.egm";
        const bool read = there && ReadCase(c["file"].text, file);
        const std::vector<float> even = Numbers(c["even"]), uneven = Numbers(c["uneven"]);
        const std::vector<float> before = Numbers(c["points"]);
        std::vector<float> points = before;
        const bool moved = (read || !there) && MoveToShape(there ? &file : nullptr, RowOf(even), RowOf(uneven),
                                                           points.data(), points.size() / 3);
        const bool ok = c["answer"]["ok"].number != 0;
        CHECK_EQ(moved, ok);
        CHECK(Apart(points, ok ? Numbers(c["answer"]["points"]) : before, Largest(before)) <= 1);
    }
}

TEST_CASE("cases: the colour picture, byte for byte")
{
    const std::vector<json::Value> cases = Cases("coloured.json");
    CHECK_EQ(cases.size(), 90u);
    for (const json::Value& c : cases)
    {
        ColourFile file;
        REQUIRE(ReadCase(c["file"].text, file, ALL));
        const std::vector<float> colour = Numbers(c["colour"]);
        const auto most = static_cast<std::uint32_t>(c["most"].number);
        std::vector<std::uint8_t> picture(std::size_t{file.rows} * file.columns * 4);
        const bool ok = MakeColours(&file, RowOf(colour), most, picture.data(), picture.size());
        CHECK_EQ(ok, c["answer"]["ok"].number != 0);
        if (!ok)
            continue;
        std::vector<int> then;
        Whole(c["answer"]["rgba"], then);
        CHECK(Whole(picture) == then);

        // The same from a file of which only the first directions are kept.
        ColourFile some;
        REQUIRE(ReadCase(c["file"].text, some));
        CHECK_EQ(some.scales.size(), std::min(file.even, COLOUR_DIRECTIONS));
        std::vector<std::uint8_t> again(picture.size());
        const bool enough = std::min(most, file.even) <= some.scales.size();
        CHECK_EQ(MakeColours(&some, RowOf(colour), most, again.data(), again.size()), enough);
        CHECK(!enough || again == picture);
    }
}

TEST_CASE("cases: one movement")
{
    const std::vector<json::Value> cases = Cases("moved.json");
    CHECK_EQ(cases.size(), 45u);
    for (const json::Value& c : cases)
    {
        MovementFile file;
        REQUIRE(ReadCase(c["file"].text, file));
        std::vector<float> points(file.places.begin(), file.places.begin() + file.points * std::ptrdiff_t{3});
        const auto number = static_cast<std::size_t>(c["number"].number);
        const float strength = Bits(c["strength"]);
        if (c["list"].text == "differences")
            AddDifference(file, number, strength, points.data(), file.points);
        else
            AddPosition(file, number, strength, file.places.data(), file.places.size() / 3, points.data(), file.points);
        CHECK(Apart(points, Numbers(c["answer"]["points"]), Largest(file.places)) <= 1);
    }
}

TEST_CASE("cases: sliders")
{
    const std::vector<json::Value> cases = Cases("sliders.json");
    CHECK_EQ(cases.size(), 76u);
    for (const json::Value& c : cases)
    {
        ControlFile file;
        REQUIRE(ReadCase(c["file"].text, file));
        const Sliders& sliders = c["kind"].text == "shape" ? file.shape : file.colour;
        const auto slider = static_cast<std::size_t>(c["slider"].number);
        std::vector<float> face = Numbers(c["face"]);
        const double largest = std::max(Largest(face), std::fabs(double{Bits(c["set"])}));
        const json::Value& answer = c["answer"];
        CHECK(Apart({ValueOf(sliders, slider, RowOf(face))}, {Bits(answer["now"])}, largest) <= 1);
        SetSlider(sliders, slider, Bits(c["set"]), face.data(), face.size());
        CHECK(Apart(face, Numbers(answer["face"]), largest) <= 1);
        CHECK(Apart({ValueOf(sliders, slider, RowOf(face))}, {Bits(answer["then"])}, largest) <= 1);
    }
}

TEST_CASE("cases: age and man or woman")
{
    const std::vector<json::Value> cases = Cases("general.json");
    CHECK_EQ(cases.size(), 28u);
    for (const json::Value& c : cases)
    {
        ControlFile file;
        REQUIRE(ReadCase(c["file"].text, file));
        const Traits& traits = c["kind"].text == "shape" ? file.shapeTraits : file.colourTraits;
        const auto now = [&](const std::vector<float>& face) -> std::vector<float>
        { return {ValueOf(traits.age, RowOf(face)), ValueOf(traits.gender, RowOf(face))}; };
        std::vector<float> face = Numbers(c["face"]);
        const float age = Bits(c["age"]), gender = Bits(c["gender"]);
        const double largest = std::max({Largest(face), std::fabs(double{age}), std::fabs(double{gender})});
        const json::Value& answer = c["answer"];
        CHECK(Apart(now(face), Numbers(answer["now"]), largest) <= 1);
        SetTraits(traits, age, gender, face.data(), face.size());
        CHECK(Apart(face, Numbers(answer["face"]), largest) <= 1);
        CHECK(Apart(now(face), Numbers(answer["then"]), largest) <= 1);
    }
}
