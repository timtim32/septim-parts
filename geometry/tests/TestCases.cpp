// The cases and the table of layouts of the describing side.
#include "Check.h"
#include "Json.h"

#include "septim/geometry/Rows.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

using namespace septim::geometry;

namespace
{

std::string FileText(const char* name)
{
    std::ifstream in(std::string(SEPTIM_GEOMETRY_TESTS "/") + name, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

Value ValueOf(const std::string& name)
{
    const int number = name.back() - '0';
    if (name.compare(0, 8, "picture ") == 0)
        return Picture(number);
    if (name.compare(0, 6, "extra ") == 0)
        return Extra(number);
    return name == "place" ? Value::Place
           : name == "normal" ? Value::Normal
           : name == "colour" ? Value::Colour
           : name == "weights" ? Value::Weights
           : name == "bones" ? Value::Bones
                             : Value::Count;
}
Form FormOf(const std::string& name)
{
    return name == "4b" ? Form::Numbers4 : static_cast<Form>(name[0] - '1');
}

struct List
{
    std::vector<float> numbers;
    Floats Get(const json::Value& rows)
    {
        for (const json::Value& row : rows.list)
        {
            for (const json::Value& number : row.list)
                numbers.push_back(number.Float());
        }
        if (rows.list.empty())
            return {};
        return {numbers.data(), numbers.size(), static_cast<std::uint8_t>(rows.list[0].list.size())};
    }
};

std::vector<std::uint8_t> FromHex(const std::string& hex)
{
    std::vector<std::uint8_t> bytes;
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2)
        bytes.push_back(static_cast<std::uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return bytes;
}

} // namespace

TEST_CASE("geometry cases of the describing side")
{
    json::Value cases;
    const std::string text = FileText("cases.json");
    REQUIRE(json::Reader::Read(text, cases));
    REQUIRE(cases.list.size() == 16);
    for (const json::Value& c : cases.list)
    {
        const json::Value& m = c["mesh"];
        List lists[16];
        Mesh mesh;
        mesh.vertices = static_cast<std::uint32_t>(m["place"].list.size());
        mesh.inUse = static_cast<std::uint32_t>(m["in use"].number);
        mesh.place = lists[0].Get(m["place"]);
        mesh.normal = lists[1].Get(m["normal"]);
        mesh.colour = lists[2].Get(m["colour"]);
        for (int i = 0; i < PICTURE_SETS; ++i)
            mesh.pictures[i] = lists[3 + i].Get(m["picture " + std::to_string(i)]);
        for (int i = 0; i < EXTRA_LISTS; ++i)
            mesh.extras[i] = lists[11 + i].Get(m["extra " + std::to_string(i)]);

        BodyPart part;
        std::vector<std::uint16_t> vertices;
        std::vector<std::uint8_t> bones;
        const json::Value& p = c["part"];
        const bool hasPart = p.kind == json::Value::Kind::Object;
        if (hasPart)
        {
            for (const json::Value& v : p["vertices"].list)
                vertices.push_back(static_cast<std::uint16_t>(v.number));
            for (const json::Value& row : p["bones"].list)
            {
                for (const json::Value& bone : row.list)
                    bones.push_back(static_cast<std::uint8_t>(bone.number));
            }
            part.vertices = vertices.data();
            part.vertexCount = static_cast<std::uint32_t>(vertices.size());
            part.weights = lists[15].Get(p["weights"]);
            part.bones = bones.data();
            part.boneNumbers = bones.size();
            part.bonesWidth = static_cast<std::uint8_t>(bones.size() / vertices.size());
            part.boneCount = 18;
        }

        std::vector<Element> elements;
        for (const json::Value& e : c["layout"].list)
            elements.push_back({ValueOf(e.list[0].text), FormOf(e.list[1].text)});
        std::string error;
        const std::optional<Layout> layout =
            elements.empty() ? LayoutWithout(mesh) : Layout::Make(elements.data(), elements.size(), error);
        REQUIRE(layout.has_value());

        const std::vector<std::uint8_t> expected = FromHex(c["rows"].text);
        std::vector<std::uint8_t> rows(expected.size(), 0xCD);
        RowsWanted wanted;
        if (!c["changed"].list.empty())
        {
            REQUIRE(c["changed"].list.size() == 1 && c["changed"].list[0].text == "colours");
            wanted.groups = COLOURS;
            rows = FromHex(c["before"].text);
        }
        CHECK_EQ(expected.size(), std::size_t{RowCount(mesh, hasPart ? &part : nullptr)} * layout->RowSize());
        CHECK(WriteRows(mesh, hasPart ? &part : nullptr, *layout, wanted, rows.data(), rows.size(), error));
        if (!CHECK(rows == expected))
            std::printf("  %s\n", c["name"].text.c_str());
    }
}

TEST_CASE("geometry layouts of the game")
{
    const std::string text = FileText("layouts.csv");
    std::istringstream lines(text);
    std::string line;
    std::getline(lines, line);
    int layout = 0;
    while (std::getline(lines, line))
    {
        const std::size_t comma = line.find(','), quote = line.find('"');
        const std::string values = line.substr(quote + 1, line.find('"', quote + 1) - quote - 1);
        std::uint32_t bytes = 0;
        std::size_t at = 0;
        // Rain has rows in two buffers.
        for (std::size_t bar = 0; bar != std::string::npos; at = bar + 2)
        {
            bar = values.find(" | ", at);
            REQUIRE(layout < static_cast<int>(GameLayout::Count));
            const Layout made = LayoutOf(static_cast<GameLayout>(layout++));
            std::string back;
            for (const Layout::Placed& e : made)
            {
                static const char* const NAMES[] = {"place", "normal", "tangent", "bitangent", "colour"};
                static const char* const FORMS[] = {"1f", "2f", "3f", "4f", "4b"};
                const int v = static_cast<int>(e.value);
                back += back.empty() ? "" : "; ";
                back += v < 5                         ? NAMES[v]
                        : e.value < Value::Extra0     ? "picture " + std::to_string(v - 5)
                        : e.value < Value::Weights    ? "extra " + std::to_string(v - 13)
                        : e.value == Value::Weights ? "weights"
                                                    : "bones";
                back += std::string(":") + FORMS[static_cast<int>(e.form)];
            }
            CHECK_EQ(back, values.substr(at, bar == std::string::npos ? bar : bar - at));
            bytes += made.RowSize();
            if (bar != std::string::npos)
                ++bar;
        }
        CHECK_EQ(bytes, static_cast<std::uint32_t>(std::stoi(line.substr(comma + 1))));
    }
    CHECK_EQ(layout, static_cast<int>(GameLayout::Count));
}
