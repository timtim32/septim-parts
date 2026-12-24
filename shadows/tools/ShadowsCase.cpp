// shadows_case CASE DEPTH CORNERS: draws one recorded draw of the describing side on the graphics card. Writes the
// piece of the map that the case names, and the four numbers of each corner, as plain floats. compare_cases.py judges
// them.
#include "Drawing.h"
#include "Recording.h"

using namespace drawing;
using namespace recording;

int main(int count, char** words)
{
    if (count != 4)
        return Fail("shadows_case CASE DEPTH CORNERS");
    const std::string path = words[1];
    json::Value c;
    if (!json::Reader::Read(Load(path), c))
        return Fail("no case: " + path);

    card::Mesh mesh;
    mesh.rows = FromHex(c["rows"].text);
    mesh.rowBytes = Whole(c["row_bytes"]);
    mesh.strip = c["strip"].number != 0;
    for (const json::Value& t : c["triangles"].list)
        mesh.triangles.push_back(static_cast<std::uint16_t>(t.number));
    const auto value = [&](const char* name, std::uint32_t location, std::uint32_t floats)
    {
        if (!c["values"][name].list.empty())
            mesh.values.push_back({location, floats, Whole(c["values"][name].list[0])});
    };
    value("place", PLACE, 3);
    value("picture place", PICTURE_PLACE, 2);
    value("weights", WEIGHTS, 3);
    value("bones", BONE_NUMBERS, card::WHOLE_BYTES);

    const json::Value& bones = c["numbers"]["bones"];
    const bool holes = c["picture"].kind == json::Value::Kind::Object, body = !bones.list.empty();
    const Shape shape = body ? (holes ? Shape::BodyHoles : Shape::Body) : holes ? Shape::Holes : Shape::Solid;
    Numbers numbers{};
    for (std::size_t r = 0; r < 4; ++r)
        Fill(numbers.toScreen[r], c["numbers"]["to screen"].list.at(r));

    // Not at the beginning, so that the number of the first row counts too.
    std::vector<float> inRows((bones.list.size() + 1) * 12, 0.0f);
    BoneRows rows(inRows.data(), inRows.size() * 4);
    std::vector<float> all;
    for (const json::Value& bone : bones.list)
        for (const json::Value& row : bone.list)
            for (const json::Value& number : row.list)
                all.push_back(number.Float());
    if (body)
    {
        rows.Put(std::vector<float>(12, 1e9f).data(), 1);
        numbers.firstBoneRow = rows.Put(all.data(), static_cast<std::uint32_t>(bones.list.size()));
        if (numbers.firstBoneRow == NONE)
            return Fail("too many bones");
    }
    card::Picture picture;
    if (holes)
    {
        const std::size_t slash = path.find_last_of("/\\");
        const std::string folder = slash == std::string::npos ? "" : path.substr(0, slash + 1);
        if (!LoadPicture(folder + "../pictures/" + c["picture"]["file"].text, picture))
            return Fail("no picture");
        picture.onEdge = c["picture"]["on_edge"].Float();
        const CutOff cut = CutOffFor(Test::Above, static_cast<std::uint8_t>(c["picture"]["cut_off"].number));
        numbers.cutOff = cut.number;
    }

    card::Draw draw = DrawOf(shape, mesh, numbers, &picture);
    draw.rows = inRows;
    std::string error;
    const auto card = card::Card::Find(SHADOWS_COMPILED, error);
    if (!card)
        return Fail(error);
    const std::uint32_t side = Whole(c["side"]);
    std::vector<float> depth, piece;
    std::vector<std::array<float, 4>> corners;
    if (!card->Render(side, side, {0, 0, side, side}, {draw}, nullptr, depth, error) ||
        !Corners(*card, draw, corners, error))
        return Fail(error);
    const json::Value& d = c["depth"];
    for (std::uint32_t y = 0; y < Whole(d["height"]); ++y)
        for (std::uint32_t x = 0; x < Whole(d["width"]); ++x)
            piece.push_back(depth.at(std::size_t{Whole(d["y"]) + y} * side + Whole(d["x"]) + x));
    // What was drawn beside the piece would be missed otherwise.
    std::size_t inside = 0, everywhere = 0;
    for (const float z : piece)
        inside += z < 1;
    for (const float z : depth)
        everywhere += z < 1;
    std::printf("%s: %zu pixels beside the piece\n", card->Name().c_str(), everywhere - inside);
    return Save(words[2], piece) && Save(words[3], corners) ? 0 : Fail("cannot write");
}
