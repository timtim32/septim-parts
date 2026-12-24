// What the made-up cases do not say.
#include "CaseFiles.h"
#include "Check.h"
#include "CountMemory.h"

#include <limits>
#include <random>

using namespace septim::faces;

namespace
{
template <class T> T Good(const char* name)
{
    const File bytes = Load(std::string("files/") + name);
    T file;
    std::string error;
    CHECK(Read(bytes.data(), bytes.size(), file, error));
    return file;
}

constexpr float NONE = std::numeric_limits<float>::quiet_NaN(), ENDLESS = std::numeric_limits<float>::infinity();

std::uint32_t Next(void* source) { return static_cast<std::uint32_t>((*static_cast<std::mt19937*>(source))()); }
} // namespace

TEST_CASE("reading: a file that is refused leaves nothing behind, and says why")
{
    const File bytes = Load("files/count-moves-both.tri");
    MovementFile file = Good<MovementFile>("moves-both.tri");
    std::string error;
    CHECK(!Read(bytes.data(), bytes.size(), file, error));
    CHECK(!error.empty());
    CHECK(file.points == 0 && file.places.empty() && file.differences.empty() && file.positions.empty());
    CHECK(file.steps.empty() && file.which.empty());
    CHECK(!Read(nullptr, 0, file, error));

    ShapeFile shape;
    CHECK(!Read(bytes.data(), bytes.size(), shape, error)); // A good file, but of another kind.
}

TEST_CASE("reading: the number of directions in the file stays known when fewer are kept")
{
    const auto file = Good<ColourFile>("colour-as-the-game.egt");
    CHECK_EQ(file.even, 50u);
    CHECK_EQ(file.scales.size(), 30u);
    CHECK_EQ(file.colours.size(), std::size_t{30} * 3 * file.rows * file.columns);
    std::vector<std::uint8_t> picture(std::size_t{file.rows} * file.columns * 4);
    const std::vector<float> face(50, 1.0f);
    CHECK(MakeColours(&file, {face.data(), 50}, 0, picture.data(), picture.size()));
    CHECK(!MakeColours(&file, {face.data(), 49}, 0, picture.data(), picture.size()));
    CHECK(!MakeColours(&file, {face.data(), 50}, 31, picture.data(), picture.size()));
    CHECK(!MakeColours(&file, {face.data(), 50}, 0, picture.data(), picture.size() - 1));
    CHECK(!MakeColours(nullptr, {face.data(), 50}, 0, picture.data(), picture.size()));
}

TEST_CASE("colour: numbers that are far too large, or no numbers")
{
    const auto file = Good<ColourFile>("colour-as-the-game.egt");
    std::vector<std::uint8_t> picture(std::size_t{file.rows} * file.columns * 4), plain(picture.size(), 127);
    for (const float number : {1e30f, -1e30f, ENDLESS, -ENDLESS})
    {
        const std::vector<float> face(50, number);
        CHECK(MakeColours(&file, RowOf(face), 0, picture.data(), picture.size()));
    }
    const std::vector<float> face(50, NONE);
    CHECK(MakeColours(&file, RowOf(face), 0, picture.data(), picture.size()));
    CHECK(picture == plain);
}

TEST_CASE("shape: equal points stay equal, wherever they stand")
{
    ShapeFile file;
    file.points = 1300;
    file.even = 50;
    file.uneven = 29;
    std::mt19937 chance(1);
    for (std::uint32_t i = 0; i < file.even + file.uneven; ++i)
    {
        file.scales.push_back(static_cast<float>(chance() % 1000) * 1e-6f);
        const std::int16_t step[3] = {static_cast<std::int16_t>(chance() % 65536 - 32768),
                                      static_cast<std::int16_t>(chance() % 65536 - 32768),
                                      static_cast<std::int16_t>(chance() % 65536 - 32768)};
        for (std::uint32_t k = 0; k < file.points; ++k)
            file.steps.insert(file.steps.end(), step, step + 3);
    }
    std::vector<float> face(50);
    for (float& number : face)
        number = static_cast<float>(chance() % 1000) * 0.002f - 1;
    std::vector<float> points;
    for (std::uint32_t k = 0; k < file.points; ++k)
        points.insert(points.end(), {1.1f, -7.3f, 70.07f});
    CHECK(MoveToShape(&file, RowOf(face), {face.data(), 29}, points.data(), file.points));
    bool same = true;
    for (std::size_t i = 3; i < points.size(); ++i)
        same = same && points[i] == points[i - 3];
    CHECK(same);
    CHECK(points[0] != 1.1f);

    std::vector<float> few = {1.1f, -7.3f, 70.07f}; // And whatever the number of points is.
    CHECK(MoveToShape(&file, RowOf(face), {face.data(), 29}, few.data(), 1));
    CHECK(few[0] == points[0] && few[1] == points[1] && few[2] == points[2]);
}

TEST_CASE("movements: one asks for no memory, nor does anything else here")
{
    const auto moves = Good<MovementFile>("moves-both.tri");
    const auto shape = Good<ShapeFile>("shape-as-the-game.egm");
    const auto colour = Good<ColourFile>("colour-as-the-game.egt");
    const auto control = Good<ControlFile>("control-as-the-game.ctl");
    std::vector<float> points = moves.places, face(50, 0.5f), head(std::size_t{shape.points} * 3);
    std::vector<std::uint8_t> picture(std::size_t{colour.rows} * colour.columns * 4);
    std::mt19937 chance(1);
    CHECK(MemoryAsked().times > 0); // Reading did ask, so the count works. It begins anew here.
    for (std::size_t i = 0; i < moves.differences.size(); ++i)
        AddDifference(moves, i, 1, points.data(), moves.points);
    for (std::size_t i = 0; i < moves.positions.size(); ++i)
        AddPosition(moves, i, 1, moves.places.data(), moves.places.size() / 3, points.data(), moves.points);
    const Asked moving = MemoryAsked(); // Not inside CHECK_EQ: that looks twice, and asks for memory itself.
    const bool made = MoveToShape(&shape, RowOf(face), RowOf(face), head.data(), shape.points) &&
                      MakeColours(&colour, RowOf(face), 0, picture.data(), picture.size());
    SetSlider(control.shape, 0, 1, face.data(), face.size());
    SetTraits(control.shapeTraits, 40, 0, face.data(), face.size());
    AddChance({Next, &chance}, 0.5f, face.data(), face.size());
    const Asked others = MemoryAsked();
    CHECK_EQ(moving.times, 0u);
    CHECK_EQ(others.times, 0u);
    CHECK(made);
    CHECK(points != moves.places);
}

TEST_CASE("movements: what does not fit moves nothing")
{
    auto file = Good<MovementFile>("moves-both.tri");
    const std::vector<float> rest = file.places;
    std::vector<float> points = rest;
    const std::size_t all = rest.size() / 3;
    for (const float strength : {0.0f, -0.5f, 1.001f, NONE, ENDLESS})
    {
        AddDifference(file, 0, strength, points.data(), file.points);
        AddPosition(file, 0, strength, rest.data(), all, points.data(), file.points);
    }
    AddDifference(file, file.differences.size(), 1, points.data(), file.points);
    AddPosition(file, file.positions.size(), 1, rest.data(), all, points.data(), file.points);
    AddPosition(file, 0, 1, rest.data(), all - 1, points.data(), file.points);
    CHECK(points == rest);

    // A model with fewer points: only those move, and nothing behind them.
    AddDifference(file, 0, 1, points.data(), 2);
    CHECK(points[0] != rest[0]);
    CHECK(std::equal(points.begin() + 6, points.end(), rest.begin() + 6));

    // A movement that names a point that is not there leaves it out, and still moves the other.
    points = rest;
    file.which[0] = file.points;
    AddPosition(file, 0, 1, rest.data(), all, points.data(), file.points);
    const std::size_t other = file.which[1] * std::size_t{3}, extra = file.positions[0].first * std::size_t{3} + 3;
    CHECK(Apart({points[other]}, {rest[extra]}) <= 1);
    points[other] = rest[other];
    points[other + 1] = rest[other + 1];
    points[other + 2] = rest[other + 2];
    CHECK(points == rest);
}

TEST_CASE("control: what is not there changes nothing")
{
    const auto file = Good<ControlFile>("control-small.ctl");
    std::vector<float> face(file.shape.numbers, 0.5f);
    const std::vector<float> before = face;
    CHECK_EQ(ValueOf(file.shape, file.shape.names.size(), RowOf(face)), 0.0f);
    SetSlider(file.shape, file.shape.names.size(), 1, face.data(), face.size());
    SetSlider(file.shape, 0, 1, face.data(), face.size() - 1);
    SetTraits(file.shapeTraits, 30, 0, face.data(), face.size() - 1);
    SetTraits(file.shapeTraits, NONE, 0, face.data(), face.size());
    SetTraits(file.shapeTraits, 30, NONE, face.data(), face.size());
    Traits same = file.shapeTraits;
    same.gender.direction = same.age.direction;
    for (float& number : same.gender.direction)
        number *= 0.3f; // The same way, only rounded otherwise.
    SetTraits(same, 30, 0, face.data(), face.size());
    SetTraits(Traits(), 30, 0, face.data(), face.size());
    CHECK(face == before);
    CHECK_EQ(ValueOf(file.shapeTraits.age, {face.data(), 1}), file.shapeTraits.age.base);
}

TEST_CASE("chance: normal, as wide as asked, and the same for the same source")
{
    std::mt19937 chance(7);
    std::vector<float> face(100001, 2.0f);
    AddChance({Next, &chance}, 0.5f, face.data(), face.size());
    double sum = 0, square = 0;
    int within = 0;
    for (const float number : face)
    {
        const double off = double{number} - 2;
        sum += off;
        square += off * off;
        within += std::fabs(off) < 0.75;
    }
    const auto count = static_cast<double>(face.size());
    CHECK(std::fabs(sum / count) < 0.01);
    CHECK(std::fabs(std::sqrt(square / count) - 0.75) < 0.01);
    CHECK(std::fabs(within / count - 0.6827) < 0.01); // As many as the normal distribution has within one spread.

    std::mt19937 again(7);
    std::vector<float> other(100001, 2.0f);
    AddChance({Next, &again}, 0.5f, other.data(), other.size());
    CHECK(other == face);
    AddChance({}, 0.5f, other.data(), other.size());
    CHECK(other == face);
}
