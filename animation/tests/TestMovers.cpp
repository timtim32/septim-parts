// What moves by itself: the cases of chapter 13 of animation/BEHAVIOUR.md, on made-up movers.
#include "Check.h"
#include "septim/animation/Movers.h"
#include "septim/animation/Shapes.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
bool Near(double a, double b, double most = 1e-6) { return std::fabs(a - b) <= most; }

// Limits of time only hold in a build that is made fast, without a checker that slows it down.
#if defined(NDEBUG) && !defined(__SANITIZE_ADDRESS__) && !defined(__SANITIZE_THREAD__)
constexpr double SLOWER = 1;
#else
constexpr double SLOWER = 100;
#endif

template <typename V> Key<V> At(float time, V value)
{
    Key<V> key;
    key.time = time;
    key.value = value;
    return key;
}

Mover Made(Track track, double length, AtEnd atEnd, bool sinceStart = false)
{
    AnimationData data;
    data.end = static_cast<float>(length);
    data.tracks.push_back({std::move(track), {}, 0});
    std::string error;
    std::optional<Animation> made = Animation::Make(data, error);
    CHECK_EQ(error, "");
    Mover mover;
    mover.values = std::make_shared<const Animation>(std::move(*made));
    mover.controller.end = length;
    mover.controller.atEnd = atEnd;
    mover.sinceStart = sinceStart;
    return mover;
}

// A number that goes from one value to another in a straight line.
Mover Line(double length, float from, float to, AtEnd atEnd, bool sinceStart = false)
{
    Channel<float> channel;
    channel.keys = {At(0.0f, from), At(static_cast<float>(length), to)};
    return Made(channel, length, atEnd, sinceStart);
}
Mover Fixed(std::optional<float> value, double length, AtEnd atEnd)
{
    Channel<float> channel;
    channel.fixed = value;
    return Made(channel, length, atEnd);
}
// Blood that sprays: since its start, once, 0.9 s, and its value is its own time.
Mover Spray() { return Line(0.9, 0, 0.9f, AtEnd::Stay, true); }

Movers Of(std::vector<Mover> movers)
{
    Movers made(MoverList::Make(std::move(movers)));
    CHECK(made.IsGood());
    return made;
}

// The value that a step tells about the only mover, or nothing.
std::optional<double> Told(Movers& movers, double clock)
{
    const Row<std::uint32_t> told = movers.Step(clock);
    if (told.size() == 0)
        return std::nullopt;
    CHECK_EQ(told.size(), 1u);
    CHECK_EQ(told[0], 0u);
    return movers.ValueOf(0).number;
}
bool Tells(Movers& movers, double clock, double value, double most = 1e-5)
{
    const std::optional<double> told = Told(movers, clock);
    return told && Near(*told, value, most);
}
} // namespace

TEST_CASE("mover 1, 2, 3: a waterfall by the clock")
{
    Movers water = Of({Line(3.3, 0, -1, AtEnd::StartAgain)});
    CHECK(!water.TimeOf(0));
    CHECK(Tells(water, 1000, -0.0303, 0.0001));
    CHECK(Near(water.TimeOf(0).value_or(-1), 0.1, 1e-9));
    Movers other = Of({Line(3.3, 0, -1, AtEnd::StartAgain)});
    CHECK(Tells(other, 3.3, 0));
    CHECK_EQ(other.TimeOf(0).value_or(-1), 0.0);
    CHECK(!Told(other, 6.6)); // At its begin again: the same value.
    CHECK_EQ(other.TimeOf(0).value_or(-1), 0.0);
    CHECK(Tells(water, 16000, -1.6 / 3.3, 0.001));
    CHECK(Near(water.TimeOf(0).value_or(-1), 1.6, 0.001));
}

TEST_CASE("mover 4: two flames of which one is half a round ahead")
{
    Channel<float> pictures;
    pictures.kind = KeyKind::Step;
    for (int i = 0; i < 10; ++i)
        pictures.keys.push_back(At(static_cast<float>(i) * 0.05f, static_cast<float>(i)));
    const Mover flame = Made(pictures, 0.5, AtEnd::StartAgain);
    Movers flames = Of({flame, flame});
    flames.SetPhase(1, 0.25);
    int told = 0;
    for (int i = 0; i < 1000; ++i)
    {
        const double clock = 50 + 0.0101 + i * 0.0167; // Never within rounding of a key.
        const Row<std::uint32_t> now = flames.Step(clock);
        told += static_cast<int>(now.size());
        const int a = static_cast<int>(PictureOf(flames.ValueOf(0).number, 10));
        const int b = static_cast<int>(PictureOf(flames.ValueOf(1).number, 10));
        const double off = std::fmod(clock, 0.05);
        if (off > 0.0001 && off < 0.0499)
            CHECK_EQ((b - a + 10) % 10, 5);
    }
    CHECK(told > 600 && told < 700); // Each of the 334 pictures once for both, and not at every step.
}

TEST_CASE("mover 5: the number of a picture")
{
    CHECK_EQ(PictureOf(2.995f, 10), 3u);
    CHECK_EQ(PictureOf(2.98f, 10), 2u);
    CHECK_EQ(PictureOf(9.7f, 10), 9u);
    CHECK_EQ(PictureOf(57, 10), 9u);
    CHECK_EQ(PictureOf(-1, 10), 9u);
    CHECK_EQ(PictureOf(0, 10), 0u);
    CHECK_EQ(PictureOf(3, 0), 0u);
    CHECK_EQ(PictureOf(std::nanf(""), 10), 9u);
}

TEST_CASE("mover 6 and 7: blood that sprays since its start")
{
    Movers spray = Of({Spray()});
    CHECK(!spray.IsOn(0));
    CHECK(!Told(spray, 100));
    CHECK(!Told(spray, 100.1));
    spray.Start(0);
    CHECK(Tells(spray, 100.2, 0));
    CHECK(!Told(spray, 100.2)); // The same clock again.
    CHECK(Tells(spray, 100.65, 0.45));
    CHECK(Tells(spray, 101.2, 0.9));
    CHECK(!Told(spray, 101.3));
    CHECK(!Told(spray, 104));
    spray.Start(0);
    CHECK(Tells(spray, 105.03, 0));
    CHECK(Tells(spray, 105.13, 0.1));

    // From a moment on the clock.
    spray.Start(0, 200.0);
    CHECK(Tells(spray, 200.3, 0.3));
    spray.Start(0, 300.0);
    CHECK(Tells(spray, 299, 0)); // Not begun yet.
    CHECK(Tells(spray, 300.5, 0.5));
}

TEST_CASE("mover 8: a beam of light tells its value once")
{
    Movers beam = Of({Fixed(0.75f, 0, AtEnd::Stay)});
    CHECK(Tells(beam, 1000, 0.75));
    for (int i = 0; i < 100; ++i)
        CHECK(!Told(beam, 1000 + i));
    Movers second = Of({Line(0, 0.25f, 0.25f, AtEnd::StartAgain)});
    CHECK(Tells(second, 1000, 0.25));
    CHECK(!Told(second, 1001));
}

TEST_CASE("mover 9: a colour, and the place of a picture")
{
    const Vec3 colour = ColourOf({1.4f, -0.2f, 0.5f});
    CHECK(colour.x == 1 && colour.y == 0 && colour.z == 0.5f);
    CHECK_EQ(ColourOf({std::nanf(""), 0, 0}).x, 0.0f);
    PicturePlace place;
    place.Set(PicturePlace::ShiftUp, -0.3f);
    CHECK(place.parts[0] == 0 && place.parts[1] == -0.3f && place.parts[2] == 0 && place.parts[3] == 1 &&
          place.parts[4] == 1);
}

TEST_CASE("mover 10: off and on again")
{
    Movers loop = Of({Line(5, 0, 5, AtEnd::StartAgain), Line(5, 0, 5, AtEnd::Stay, true)});
    loop.GoOn(1); // It waits for its start.
    CHECK(!loop.IsOn(1));
    loop.Start(1);
    loop.Step(100);
    CHECK(loop.Step(101).size() == 2u);
    CHECK(Near(loop.ValueOf(0).number, 1));
    loop.StopAll();
    CHECK(loop.Step(102).size() == 0u);
    CHECK(Near(loop.ValueOf(0).number, 1)); // The value stays.
    CHECK(Near(loop.TimeOf(0).value_or(-1), 1));
    loop.GoOn(0);
    loop.GoOn(1);
    CHECK(loop.Step(102.5).size() == 2u);
    CHECK(Near(loop.ValueOf(0).number, 2.5));
    CHECK(Near(loop.ValueOf(1).number, 2.5)); // It has run on in between.
    loop.StopAll();
    loop.StartAll();
    CHECK(loop.Step(103).size() == 2u);
    CHECK(Near(loop.ValueOf(0).number, 3)); // Where the clock says.
    CHECK(Near(loop.ValueOf(1).number, 0)); // From its begin.
}

TEST_CASE("mover 11: shapes")
{
    const auto shapes = Shapes::Make({{{1, 0, 0}, {5, 5, 5}}, {{0, 1, 0}, {0, 0, 0}}, {{0, 0, 2}, {1, 1, 1}}});
    REQUIRE(shapes != nullptr);
    ShapedSurface bow(shapes);
    std::array<Vec3, 2> points;
    CHECK(bow.AddUp(points.data())); // Before any share is set it is the shape in rest.
    CHECK(points[0].x == 1 && points[0].y == 0 && points[0].z == 0);
    bow.SetShare(0, 0.3f);
    CHECK(!bow.AddUp(points.data())); // The first counts fully, whatever is set.
    bow.SetShare(1, 0.5f);
    bow.SetShare(2, 0.0005f);
    CHECK(bow.AddUp(points.data()));
    CHECK(points[0].x == 1 && points[0].y == 0.5f && points[0].z == 0);
    CHECK_EQ(points[1].x, 5.0f);
    points[0].x = 77;
    bow.SetShare(1, 0.5f);
    bow.SetShare(2, -0.0009f);
    bow.SetShare(1, std::nullopt);
    bow.SetShare(1, std::nanf(""));
    CHECK(!bow.HasChanged());
    CHECK(!bow.AddUp(points.data()));
    CHECK_EQ(points[0].x, 77.0f); // Nothing was added up.
    bow.SetShare(1, 1.5f);
    bow.SetShare(2, -1.0f);
    CHECK(bow.AddUp(points.data()));
    CHECK(points[0].x == 1 && points[0].y == 1.5f && points[0].z == -2);
    CHECK_EQ(points[1].z, 4.0f);

    CHECK(!Shapes::Make({}));
    CHECK(!Shapes::Make({{{1, 0, 0}}, {}}));
    CHECK(!Shapes::Make({{{1, 0, 0}}}, {{0, 0, 1}}));
    CHECK(!ShapedSurface(nullptr).AddUp(nullptr));
}

TEST_CASE("mover: new directions of a surface that changes its shape")
{
    // A square of two triangles, level in rest. The second shape lifts one side by its width.
    const std::vector<Vec3> rest{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {9, 9, 9}};
    const std::vector<Vec3> lift{{0, 0, 0}, {0, 0, 1}, {0, 0, 1}, {0, 0, 0}, {0, 0, 0}};
    ShapedSurface pin(Shapes::Make({rest, lift}, {{0, 1, 2}, {0, 2, 3}}));
    std::array<Vec3, 5> points, directions;
    CHECK(pin.AddUp(points.data(), directions.data()));
    CHECK(directions[0].z == 1 && directions[3].z == 1);
    CHECK(directions[4].x == 0 && directions[4].y == 0 && directions[4].z == 0); // In no triangle.
    pin.SetShare(1, 1.0f);
    CHECK(pin.AddUp(points.data(), directions.data()));
    for (std::size_t i = 0; i < 4; ++i)
        CHECK(Near(directions[i].x, -std::sqrt(0.5)) && Near(directions[i].z, std::sqrt(0.5)) &&
              Near(directions[i].y, 0));
    // Where two that stand square to each other meet, it is in the middle.
    ShapedSurface corner(Shapes::Make({{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}, {{0, 1, 2}, {0, 2, 3}}));
    CHECK(corner.AddUp(points.data(), directions.data()));
    CHECK(Near(directions[0].x, std::sqrt(0.5)) && Near(directions[0].z, std::sqrt(0.5)));
    CHECK(Near(directions[1].z, 1) && Near(directions[3].x, 1));
}

TEST_CASE("mover 12: the clock is set back")
{
    Movers both = Of({Spray(), Line(3.3, 0, 3.3f, AtEnd::StartAgain)});
    both.Start(0);
    both.Step(16383.75);
    both.Step(16384.2);
    const double water = both.TimeOf(1).value_or(-1);
    CHECK(Near(both.TimeOf(0).value_or(-1), 0.45));
    both.ShiftClock(512.2 - 16384.2);
    CHECK(both.Step(512.2).size() == 0u);
    CHECK(Near(both.TimeOf(0).value_or(-1), 0.45));
    CHECK(Near(both.TimeOf(1).value_or(-1), water));
    CHECK(both.Step(512.3).size() == 2u);
    CHECK(Near(both.TimeOf(0).value_or(-1), 0.55));
    CHECK(Near(both.TimeOf(1).value_or(-1), water + 0.1));
    // A new one runs together with the old one after the same call.
    Movers late = Of({Line(3.3, 0, 3.3f, AtEnd::StartAgain)});
    late.ShiftClock(512.2 - 16384.2);
    late.Step(512.3);
    CHECK(Near(late.TimeOf(0).value_or(-1), water + 0.1));
    // A moment on the clock is one on the clock of now.
    both.Start(0, 600.0);
    both.Step(600.25);
    CHECK(Near(both.TimeOf(0).value_or(-1), 0.25));
}

TEST_CASE("mover 13: thousands at rest and hundreds that loop")
{
    const std::shared_ptr<const Animation> line = Line(1, 0, 1, AtEnd::StartAgain).values;
    std::vector<Mover> movers;
    for (int i = 0; i < 5300; ++i)
    {
        Mover mover;
        mover.values = line;
        mover.controller.end = 1 + i % 7 * 0.3;
        mover.controller.phase = i * 0.01;
        mover.controller.atEnd = i % 53 < 3 ? AtEnd::StartAgain : AtEnd::Stay;
        if (mover.controller.atEnd == AtEnd::StartAgain)
            mover.controller.end = 0.9; // Its value never stands still.
        movers.push_back(mover);
    }
    const auto list = MoverList::Make(movers);
    Movers town(list);
    CHECK(town.Step(1000).size() == 5300u);
    double best = 1;
    bool right = true;
    // The fastest of many: the other times say how busy the computer was.
    for (int i = 1; i <= 500; ++i)
    {
        const auto begin = std::chrono::steady_clock::now();
        const std::size_t told = town.Step(1000 + i / 60.0).size();
        best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
        right = right && told == 300;
    }
    CHECK(right);
    std::printf("5,000 movers at rest and 300 loops: %.4f ms a step\n", best * 1000);
    CHECK(best < 0.00005 * SLOWER);

    // The same as a town of 1,000 things: with one thing for each five at rest, and one for each loop.
    std::vector<Movers> things;
    for (std::size_t i = 0; i < 1300; ++i)
    {
        std::vector<Mover> own;
        for (int j = 0; j < (i < 300 ? 1 : 5); ++j)
            own.push_back(movers[i < 300 ? 0 : 10]);
        things.emplace_back(MoverList::Make(own));
        things.back().Step(1000);
    }
    best = 1;
    for (int i = 1; i <= 500; ++i)
    {
        std::size_t told = 0;
        const auto begin = std::chrono::steady_clock::now();
        for (Movers& thing : things)
            told += thing.Step(1000 + i / 60.0).size();
        best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
        right = right && told == 300;
    }
    CHECK(right);
    std::printf("the same in 1,300 things: %.4f ms a step\n", best * 1000);
    CHECK(best < 0.00005 * SLOWER);
}

TEST_CASE("mover: one without a value never comes by")
{
    Movers silent = Of({Fixed(std::nullopt, 3, AtEnd::StartAgain), Fixed(4.0f, 3, AtEnd::StartAgain)});
    const Row<std::uint32_t> first = silent.Step(7);
    CHECK_EQ(first.size(), 1u);
    CHECK_EQ(first[0], 1u);
    CHECK(silent.ValueOf(0).sort == MoverValue::Sort::Nothing);
    for (int i = 8; i < 20; ++i)
        CHECK(silent.Step(i).size() == 0u);
    CHECK(Near(silent.TimeOf(1).value_or(-1), 1)); // 19 is 6 rounds and 1; its time still runs.
}

TEST_CASE("mover: bones, points, and yes or no")
{
    PoseTrack bone;
    bone.place.keys = {At(0.0f, Vec3{0, 0, 0}), At(1.0f, Vec3{0, 4, 0})};
    Channel<Vec3> colour;
    colour.keys = {At(0.0f, Vec3{0, 0, 0}), At(1.0f, Vec3{2, 1, 0})};
    YesNoTrack seen;
    seen.keys = {{0, true}, {0.5f, false}};
    Movers all = Of({Made(bone, 1, AtEnd::Stay), Made(colour, 1, AtEnd::Stay), Made(seen, 1, AtEnd::Stay)});
    CHECK(all.Step(0).size() == 3u);
    CHECK(all.Step(0.25).size() == 2u); // It is still seen.
    CHECK(all.ValueOf(0).sort == MoverValue::Sort::Bone);
    CHECK(all.ValueOf(0).bone.hasPlace && !all.ValueOf(0).bone.hasTurn && !all.ValueOf(0).bone.hasSize);
    CHECK_EQ(all.ValueOf(0).bone.place.y, 1.0f);
    CHECK_EQ(all.ValueOf(1).point.x, 0.5f);
    CHECK(all.ValueOf(2).yes);
    CHECK(all.Step(5).size() == 3u);
    CHECK(!all.ValueOf(2).yes);
    CHECK(all.Step(6).size() == 0u);
}

TEST_CASE("mover: there and back, backwards, and other speeds")
{
    Mover swings = Line(2, 0, 2, AtEnd::ThereAndBack), back = Line(2, 0, 2, AtEnd::Stay),
          fast = Line(2, 0, 2, AtEnd::Stay);
    back.controller.backwards = true;
    fast.controller.speed = -1;
    fast.controller.phase = 2;
    Movers all = Of({swings, back, fast});
    all.Step(0);
    CHECK(Near(all.ValueOf(1).number, 2) && Near(all.ValueOf(2).number, 2));
    CHECK(all.Step(1.5).size() == 3u);
    CHECK(Near(all.ValueOf(0).number, 1.5) && Near(all.ValueOf(1).number, 0.5) && Near(all.ValueOf(2).number, 0.5));
    CHECK(all.Step(3).size() == 3u);
    CHECK(Near(all.ValueOf(0).number, 1) && Near(all.ValueOf(1).number, 0) && Near(all.ValueOf(2).number, 0));
    CHECK(all.Step(3.5).size() == 1u);
    // A clock that goes back without a word: also those that were done go along.
    CHECK(all.Step(1).size() == 3u);
    CHECK(Near(all.ValueOf(1).number, 1));
}

TEST_CASE("mover: how long an effect lasts, and what makes no sense")
{
    CHECK(Near(MoverList::Make({Spray(), Line(1.67, 0, 1, AtEnd::Stay)})->Longest().value_or(-1), 1.67));
    CHECK(!MoverList::Make({})->Longest());
    CHECK(!MoverList::Make({Mover()}));
    Mover wrong = Spray();
    wrong.track = 1;
    CHECK(!MoverList::Make({wrong}));
    wrong = Spray();
    wrong.controller.phase = std::nan("");
    CHECK(!MoverList::Make({wrong}));

    Movers nothing(nullptr);
    CHECK(!nothing.IsGood());
    CHECK(nothing.Step(1).size() == 0u);
    nothing.StartAll();
    Movers spray = Of({Spray()});
    spray.Start(7);
    spray.Stop(7);
    spray.GoOn(7);
    spray.SetPhase(7, 1);
    spray.Start(0, std::nan(""));
    CHECK(!spray.IsOn(0) && !spray.IsOn(7) && !spray.TimeOf(7));
    spray.Start(0);
    spray.Stop(0); // Before any step: it has not begun.
    spray.GoOn(0);
    CHECK(!spray.IsOn(0));
    spray.Start(0);
    CHECK(spray.Step(std::nan("")).size() == 0u);
    CHECK(spray.Step(std::numeric_limits<double>::infinity()).size() == 0u);
    spray.ShiftClock(std::nan(""));
    CHECK(Tells(spray, 10, 0));
    CHECK(Tells(spray, 1e300, 0.9));
}
