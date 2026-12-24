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
    Recorded one;
    std::string error;
    if (!one.Open(words[1], error))
        return Fail(error);
    const json::Value& c = one.c;
    one.Add("place", PLACE, 3);
    one.Add("picture place", PICTURE_PLACE, 2);
    one.Add("weights", WEIGHTS, 3);
    one.Add("bones", BONE_NUMBERS, card::WHOLE_BYTES);

    const json::Value& bones = c["numbers"]["bones"];
    const bool holes = c["picture"].kind == json::Value::Kind::Object, body = !bones.list.empty();
    const Shape shape = body ? (holes ? Shape::BodyHoles : Shape::Body) : holes ? Shape::Holes : Shape::Solid;
    Numbers numbers{};
    FillRows(numbers.toScreen, c["numbers"]["to screen"]);

    // Not at the beginning, so that the number of the first row counts too.
    std::vector<float> inRows((bones.list.size() + 1) * 12, 0.0f);
    BoneRows rows(inRows.data(), inRows.size() * 4);
    const std::vector<float> all = one.Bones();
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
        if (!one.Take(c["picture"]["file"].text, picture, error))
            return Fail(error);
        picture.onEdge = c["picture"]["on_edge"].Float();
        const CutOff cut = CutOffFor(Test::Above, static_cast<std::uint8_t>(c["picture"]["cut_off"].number));
        numbers.cutOff = cut.number;
    }

    card::Draw draw = DrawOf(shape, one.mesh, numbers, &picture);
    draw.rows = inRows;
    const auto card = card::Card::Find(SHADERS_COMPILED, error);
    if (!card)
        return Fail(error);
    std::vector<float> depth;
    std::vector<std::array<float, 4>> corners;
    if (!card->Render(one.width, one.height, {0, 0, one.width, one.height}, {draw}, nullptr, depth, error) ||
        !Corners(*card, draw, corners, error))
        return Fail(error);
    const std::vector<float> piece = one.Cut(c["depth"], depth, 1);
    // What was drawn beside the piece would be missed otherwise.
    std::printf("%s: %zu pixels beside the piece\n", card->Name().c_str(), Drawn(depth) - Drawn(piece));
    return Save(words[2], piece) && Save(words[3], corners) ? 0 : Fail("cannot write");
}
