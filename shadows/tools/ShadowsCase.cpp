// shadows_case CASE DEPTH CORNERS: draws one recorded draw of the describing side on the graphics card. Writes the
// piece of the map that the case names, and the four numbers of each corner, as plain floats. compare_cases.py judges
// them.
#include "Card.h"
#include "Json.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace septim::shadows;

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
    std::vector<std::uint8_t> bytes(text.size() / 2);
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(std::strtoul(text.substr(2 * i, 2).c_str(), nullptr, 16));
    return bytes;
}

std::uint32_t Whole(const json::Value& v) { return static_cast<std::uint32_t>(v.number); }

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
} // namespace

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
    const char* const names[] = {"place", "picture place", "weights", "bones"};
    for (int i = 0; i < 4; ++i)
        if (!c["values"][names[i]].list.empty())
            mesh.at[i] = Whole(c["values"][names[i]].list[0]);

    card::Draw draw;
    draw.mesh = &mesh;
    const json::Value& bones = c["numbers"]["bones"];
    const bool holes = c["picture"].kind == json::Value::Kind::Object, body = !bones.list.empty();
    draw.shape = body ? (holes ? Shape::BodyHoles : Shape::Body) : holes ? Shape::Holes : Shape::Solid;
    for (int r = 0; r < 4; ++r)
        for (int k = 0; k < 4; ++k)
            draw.numbers.toScreen[r][k] = c["numbers"]["to screen"].list.at(r).list.at(k).Float();

    // Not at the beginning, so that the number of the first row counts too.
    draw.boneRows.assign((bones.list.size() + 1) * 12, 0.0f);
    BoneRows rows(draw.boneRows.data(), draw.boneRows.size() * 4);
    std::vector<float> all;
    for (const json::Value& bone : bones.list)
        for (const json::Value& row : bone.list)
            for (const json::Value& number : row.list)
                all.push_back(number.Float());
    if (body)
    {
        rows.Put(std::vector<float>(12, 1e9f).data(), 1);
        draw.numbers.firstBoneRow = rows.Put(all.data(), static_cast<std::uint32_t>(bones.list.size()));
        if (draw.numbers.firstBoneRow == NONE)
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
        draw.picture = &picture;
        const CutOff cut = CutOffFor(Test::Above, static_cast<std::uint8_t>(c["picture"]["cut_off"].number));
        draw.numbers.cutOff = cut.number;
    }

    std::string error;
    const auto card = card::Card::Find(error);
    if (!card)
        return Fail(error);
    const std::uint32_t side = Whole(c["side"]);
    std::vector<float> depth, piece;
    std::vector<std::array<float, 4>> corners;
    if (!card->Depth(side, side, {0, 0, side, side}, {draw}, depth, error) || !card->Corners(draw, corners, error))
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
