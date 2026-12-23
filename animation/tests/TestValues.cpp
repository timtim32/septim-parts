// What animation/BEHAVIOUR.md asks of the value of a track, and what the cases do not show.
#include "Check.h"
#include "septim/animation/Animation.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
Animation MakeOne(Track track)
{
    AnimationData data;
    data.tracks.push_back({std::move(track), {}, 0});
    std::string error;
    std::optional<Animation> made = Animation::Make(data, error);
    CHECK_EQ(error, "");
    return made ? std::move(*made) : Animation();
}

bool Near(double a, double b, double most = 1e-5) { return std::fabs(a - b) <= most; }
bool Near(const Vec3& a, const Vec3& b, double most = 1e-4)
{
    return Near(a.x, b.x, most) && Near(a.y, b.y, most) && Near(a.z, b.z, most);
}

Vec3 Turned(const Turn& t, const Vec3& v)
{
    // The matrix of chapter 2.2, times a column vector.
    const float w = t.w, x = t.x, y = t.y, z = t.z;
    return {(1 - 2 * (y * y + z * z)) * v.x + 2 * (x * y - w * z) * v.y + 2 * (x * z + w * y) * v.z,
            2 * (x * y + w * z) * v.x + (1 - 2 * (x * x + z * z)) * v.y + 2 * (y * z - w * x) * v.z,
            2 * (x * z - w * y) * v.x + 2 * (y * z + w * x) * v.y + (1 - 2 * (x * x + y * y)) * v.z};
}

template <typename V> Key<V> At(float time, V value)
{
    Key<V> key;
    key.time = time;
    key.value = value;
    return key;
}

Channel<float> Straight(float from, float to, float end = 1)
{
    Channel<float> channel;
    channel.keys = {At(0.0f, from), At(end, to)};
    return channel;
}

// A path of straight pieces: 1 unit along x, then 3 along y. Its moments are of no use.
PathTrack Corner(int followAxis)
{
    PathTrack path;
    path.curve.keys = {At(0.0f, Vec3{0, 0, 0}), At(0.9f, Vec3{1, 0, 0}), At(1.0f, Vec3{1, 3, 0})};
    path.share = Straight(0, 1, 4);
    path.followAxis = followAxis;
    return path;
}
} // namespace

TEST_CASE("values: a track shorter than its animation holds its first and last value")
{
    Channel<float> number;
    number.kind = KeyKind::Slopes;
    number.keys = {At(1.0f, 5.0f), At(2.0f, 7.0f)};
    number.keys[0].leaving = 9;
    const Animation a = MakeOne(number);
    CHECK_EQ(a.NumberAt(0, -3).value_or(0), 5.0f);
    CHECK_EQ(a.NumberAt(0, 0.99).value_or(0), 5.0f);
    CHECK_EQ(a.NumberAt(0, 2.01).value_or(0), 7.0f);
    CHECK_EQ(a.NumberAt(0, 1e300).value_or(0), 7.0f);
}

TEST_CASE("values: what a track does not say")
{
    constexpr float NONE = std::numeric_limits<float>::lowest();
    PoseTrack pose;
    pose.place.fixed = Vec3{NONE, NONE, NONE};
    pose.size.fixed = 2.0f;
    const Animation a = MakeOne(pose);
    const Pose said = a.PoseAt(0, 0);
    CHECK(!said.hasPlace);
    CHECK(!said.hasTurn);
    CHECK(said.hasSize);
    CHECK_EQ(said.size, 2.0f);
    // The wrong question, and a track that is not there.
    CHECK(!a.NumberAt(0, 0));
    CHECK(!a.PointAt(0, 0));
    CHECK(!a.YesNoAt(0, 0));
    CHECK(!a.PoseAt(1, 0).hasSize);
    CHECK(!MakeOne(Channel<float>()).NumberAt(0, 0));
    CHECK(!MakeOne(YesNoTrack()).YesNoAt(0, 0));
}

TEST_CASE("values: keys count before the fixed value")
{
    Channel<float> number = Straight(1, 3);
    number.fixed = 8.0f;
    CHECK_EQ(MakeOne(number).NumberAt(0, 0.5).value_or(0), 2.0f);
    number.keys.clear();
    CHECK_EQ(MakeOne(number).NumberAt(0, 0.5).value_or(0), 8.0f);
}

TEST_CASE("values: a jump, for every way from key to key")
{
    for (const KeyKind kind : {KeyKind::Straight, KeyKind::Slopes, KeyKind::Tcb, KeyKind::Step})
    {
        Channel<float> number;
        number.kind = kind;
        number.keys = {At(0.0f, 1.0f), At(1.0f, 1.0f), At(1.0f, 5.0f), At(2.0f, 5.0f)};
        const Animation a = MakeOne(number);
        CHECK_EQ(a.NumberAt(0, 1).value_or(0), 1.0f);
        CHECK(Near(a.NumberAt(0, 1 + 1e-9).value_or(0), 5));
    }
}

TEST_CASE("values: first about x, then y, then z")
{
    constexpr float QUARTER = 1.57079633f;
    PoseTrack pose;
    Angles angles;
    angles[0].fixed = QUARTER;
    angles[2] = Straight(QUARTER, QUARTER);
    pose.turn = angles;
    const Turn turn = MakeOne(pose).PoseAt(0, 0.5).turn;
    // y goes to z by x and stays there; x goes to y by z.
    CHECK(Near(Turned(turn, {0, 1, 0}), {0, 0, 1}));
    CHECK(Near(Turned(turn, {1, 0, 0}), {0, 1, 0}));
}

TEST_CASE("values: three angles that are all empty say nothing")
{
    PoseTrack pose;
    pose.turn = Angles();
    CHECK(!MakeOne(pose).PoseAt(0, 0).hasTurn);
}

TEST_CASE("values: a turn goes the short way, also after several changes of sign")
{
    PoseTrack pose;
    Channel<Turn> turn;
    // 0, 40, 80 and 120 degrees about z, with every sign turned that can be.
    turn.keys = {At(0.0f, Turn{-1, 0, 0, 0}), At(1.0f, Turn{0.93969262f, 0, 0, 0.34202014f}),
                 At(2.0f, Turn{-0.76604444f, 0, 0, -0.64278761f}), At(3.0f, Turn{0.5f, 0, 0, 0.86602540f})};
    for (const KeyKind kind : {KeyKind::Straight, KeyKind::Tcb, KeyKind::Slopes})
    {
        turn.kind = kind;
        pose.turn = turn;
        const Animation a = MakeOne(pose);
        for (int i = 0; i <= 30; ++i)
        {
            const Turn got = a.PoseAt(0, i / 10.0).turn;
            const double degrees = 2 * std::atan2(std::fabs(got.z), std::fabs(got.w)) * 57.29577951;
            if (kind == KeyKind::Straight || i % 10 == 0)
                CHECK(Near(degrees, 4 * i, 0.00002));
            else // A bent way has a speed of its own, but goes from key to key.
                CHECK(degrees > 4 * (i - i % 10) && degrees < 4 * (i - i % 10 + 10));
        }
    }
}

TEST_CASE("values: a straight turn goes at even speed, however near or far the keys are")
{
    for (const double degrees : {0.0, 0.00001, 0.01, 0.16, 0.17, 1.0, 45.0, 90.0, 150.0, 179.0, 179.99})
    {
        const double half = degrees / 57.29577951308232 / 2;
        PoseTrack pose;
        Channel<Turn> turn;
        turn.kind = KeyKind::Straight;
        turn.keys = {At(0.0f, Turn{1, 0, 0, 0}),
                     At(1.0f, Turn{static_cast<float>(std::cos(half)), 0, static_cast<float>(std::sin(half)), 0})};
        pose.turn = turn;
        const Animation a = MakeOne(pose);
        for (int i = 0; i <= 64; ++i)
        {
            const Turn got = a.PoseAt(0, i / 64.0).turn;
            const double now =
                2 * std::atan2(static_cast<double>(got.y), static_cast<double>(got.w)) * 57.29577951308232;
            CHECK(Near(now, degrees * i / 64, 0.00002));
            CHECK(got.x == 0 && got.z == 0);
        }
    }
}

TEST_CASE("values: along a curve at even speed, with the corner where it belongs")
{
    const Animation a = MakeOne(Corner(0));
    CHECK(Near(a.PoseAt(0, 0.5).place, {0.5f, 0, 0}));
    CHECK(Near(a.PoseAt(0, 1).place, {1, 0, 0}));
    CHECK(Near(a.PoseAt(0, 2).place, {1, 1, 0}));
    CHECK(Near(a.PoseAt(0, 4).place, {1, 3, 0})); // The end is the end, not the begin again.
    CHECK(!a.PoseAt(0, 4).hasSize);
}

TEST_CASE("values: a bent curve is covered at even speed")
{
    PathTrack path;
    path.curve.kind = KeyKind::Slopes;
    path.curve.keys = {At(0.0f, Vec3{0, 0, 0}), At(1.0f, Vec3{100, 0, 0})};
    path.curve.keys[0].leaving = {50, 200, 0}; // A wide bow, slow in the middle and faster at the end.
    path.curve.keys[1].arriving = {150, -200, 0};
    path.share = Straight(0, 1);
    const Animation a = MakeOne(path);
    double least = 1e9, most = 0;
    Vec3 last = a.PoseAt(0, 0).place;
    for (int i = 1; i <= 100; ++i)
    {
        const Vec3 now = a.PoseAt(0, i / 100.0).place;
        const double way = std::hypot(now.x - last.x, now.y - last.y, now.z - last.z);
        least = std::fmin(least, way);
        most = std::fmax(most, way);
        last = now;
    }
    CHECK(most < least * 1.05);
}

TEST_CASE("values: the length along a curve is worked out precisely")
{
    PathTrack path;
    path.curve.kind = KeyKind::Slopes; // x is 100 u to the third power, so a share of the length is that share of 100.
    path.curve.keys = {At(0.0f, Vec3{0, 0, 0}), At(1.0f, Vec3{100, 0, 0})};
    path.curve.keys[1].arriving = {300, 0, 0};
    path.share = Straight(0, 1);
    const Animation a = MakeOne(path);
    for (int i = 0; i <= 100; ++i)
        CHECK(Near(a.PoseAt(0, i / 100.0).place, {static_cast<float>(i), 0, 0}, 0.01));
}

TEST_CASE("values: a share beyond 1 or below 0 starts the curve again")
{
    PathTrack path = Corner(0);
    path.share = Straight(-1, 3, 4);
    const Animation a = MakeOne(path);
    CHECK(Near(a.PoseAt(0, 0.125).place, {0.5f, 0, 0}));
    CHECK(Near(a.PoseAt(0, 2.125).place, {0.5f, 0, 0}));
    CHECK(Near(a.PoseAt(0, 2).place, {1, 3, 0}));
    CHECK(Near(a.PoseAt(0, 3).place, {1, 3, 0}));
}

TEST_CASE("values: a thing turns with its curve, along the axis it asks for")
{
    // At the end the curve goes along y; level, `up x ahead`, is then minus x.
    const Vec3 ahead{0, 1, 0}, level{-1, 0, 0}, third{0, 0, 1};
    const Turn x = MakeOne(Corner(0)).PoseAt(0, 3).turn;
    CHECK(Near(Turned(x, {1, 0, 0}), ahead));
    CHECK(Near(Turned(x, {0, 1, 0}), level));
    CHECK(Near(Turned(x, {0, 0, 1}), third));
    const Turn y = MakeOne(Corner(1)).PoseAt(0, 3).turn;
    CHECK(Near(Turned(y, {1, 0, 0}), {1, 0, 0}));
    CHECK(Near(Turned(y, {0, 1, 0}), ahead));
    CHECK(Near(Turned(y, {0, 0, 1}), third));
    // At first it goes along x, and level is y.
    const Turn atFirst = MakeOne(Corner(1)).PoseAt(0, 0.5).turn;
    CHECK(Near(Turned(atFirst, {1, 0, 0}), {0, -1, 0}));
    CHECK(Near(Turned(atFirst, {0, 1, 0}), {1, 0, 0}));
    const Turn z = MakeOne(Corner(2)).PoseAt(0, 3).turn;
    CHECK(Near(Turned(z, {1, 0, 0}), {0, 0, -1}));
    CHECK(Near(Turned(z, {0, 1, 0}), level));
    CHECK(Near(Turned(z, {0, 0, 1}), ahead));
}

TEST_CASE("values: a curve that stands still or stands upright still gives a turn")
{
    PathTrack path;
    path.share = Straight(0, 1);
    path.curve.kind = KeyKind::Slopes; // Slopes of 0: no speed at the keys.
    path.curve.keys = {At(0.0f, Vec3{0, 0, 0}), At(1.0f, Vec3{0, 5, 0})};
    for (const double time : {0.0, 0.5, 1.0})
        CHECK(Near(Turned(MakeOne(path).PoseAt(0, time).turn, {1, 0, 0}), {0, 1, 0}));

    path.curve.kind = KeyKind::Straight;
    path.curve.keys[1].value = {0, 0, 5};
    CHECK(Near(Turned(MakeOne(path).PoseAt(0, 0.5).turn, {1, 0, 0}), {0, 0, 1}));

    path.curve.keys[1].value = {0, 0, 0};
    CHECK(Near(MakeOne(path).PoseAt(0, 0.5).place, {0, 0, 0}));
}

TEST_CASE("values: nothing between two questions is missed, once each")
{
    YesNoTrack track;
    track.keys = {{0, true}, {0.5f, false}, {0.6f, true}, {1, true}};
    const Animation a = MakeOne(track);
    YesNoMemory memory;
    CHECK(a.YesNoSeen(0, memory, 0.55) == false);
    CHECK(a.YesNoSeen(0, memory, 0.58) == false);
    CHECK(a.YesNoSeen(0, memory, 0.7) == true);
    CHECK(a.YesNoSeen(0, memory, 0.9) == true);
    // Longer than a whole round, so that the moment is later although everything passed by.
    CHECK(a.YesNoSeen(0, memory, 0.95, true) == false);
    CHECK(a.YesNoSeen(0, memory, 0.96) == true);
    // Asked exactly at the key where the other answer begins and ends.
    memory = {};
    CHECK(a.YesNoSeen(0, memory, 0.5) == false);
    CHECK(a.YesNoSeen(0, memory, 0.6f) == true);
}

TEST_CASE("values: an answer that holds just after a question is not missed either")
{
    YesNoTrack track;
    track.keys = {{0, true}, {1, false}, {2, true}, {3, false}, {4, false}};
    const Animation a = MakeOne(track);
    YesNoMemory memory;
    CHECK(a.YesNoSeen(0, memory, 0.5) == true);
    CHECK(a.YesNoSeen(0, memory, 2.5) == false); // It is true now, but no came and went.
    CHECK(a.YesNoSeen(0, memory, 3.5) == true);  // It is no now, but the yes of 2.5 was not told yet.
    CHECK(a.YesNoSeen(0, memory, 3.6) == false);
    CHECK(a.YesNoSeen(0, memory, 3.6) == false); // The same moment again.
    // Over the end, with the other answer only after the begin.
    CHECK(a.YesNoSeen(0, memory, 1.5) == true);
    CHECK(a.YesNoSeen(0, memory, 1.6) == false);
}

TEST_CASE("values: asked exactly at a jump, the answer after it has not occurred yet")
{
    YesNoTrack track;
    track.keys = {{0, true}, {1, true}, {1, false}, {2, false}};
    const Animation a = MakeOne(track);
    YesNoMemory memory;
    CHECK(a.YesNoSeen(0, memory, 0.5) == true);
    CHECK(a.YesNoSeen(0, memory, 1) == true);
    CHECK(a.YesNoSeen(0, memory, 1) == true);
    CHECK(a.YesNoSeen(0, memory, 1.1) == false);
}

TEST_CASE("values: splines of different lengths in one track")
{
    PoseTrack pose;
    for (int i = 0; i < 9; ++i)
    {
        const float v = static_cast<float>(i * i);
        if (i < 5)
            pose.place.points.push_back({v, -v, 1});
        pose.size.points.push_back(v);
    }
    pose.place.end = 2;
    pose.size.end = 2;
    Channel<float> alone = pose.size;
    CHECK(Near(MakeOne(pose).PoseAt(0, 0.7).size, MakeOne(alone).NumberAt(0, 0.7).value_or(-1)));
    pose.size.points.resize(5);
    pose.size.end = 1;
    alone = pose.size;
    CHECK(Near(MakeOne(pose).PoseAt(0, 0.7).size, MakeOne(alone).NumberAt(0, 0.7).value_or(-1)));
}

TEST_CASE("values: two equal turns after each other are nearly the same as two that hardly differ")
{
    Channel<Turn> turn;
    turn.keys = {At(0.0f, Turn{1, 0, 0, 0}), At(1.0f, Turn{1, 0, 0, 0}), At(2.0f, Turn{0.8f, 0, 0.6f, 0})};
    for (const KeyKind kind : {KeyKind::Slopes, KeyKind::Tcb})
    {
        turn.kind = kind;
        PoseTrack equal, close;
        equal.turn = turn;
        Channel<Turn> other = turn;
        other.keys[1].value = {1, 0, 0.00001f, 0};
        close.turn = other;
        for (const double time : {0.4, 1.3, 1.8})
        {
            const Turn a = MakeOne(equal).PoseAt(0, time).turn, b = MakeOne(close).PoseAt(0, time).turn;
            CHECK(Near(a.w, b.w, 0.0001));
            CHECK(Near(a.y, b.y, 0.0001));
        }
    }
}

TEST_CASE("values: many tracks in one animation do not disturb each other")
{
    AnimationData data;
    PoseTrack pose;
    pose.place.keys = {At(0.0f, Vec3{0, 0, 0}), At(1.0f, Vec3{2, 4, 6})};
    pose.size = Straight(1, 2);
    Channel<Turn> packed;
    packed.end = 1;
    packed.halfRange = 1;
    for (int i = 0; i < 5; ++i)
        packed.packedPoints.insert(packed.packedPoints.end(), {0, 0, 0, 32767});
    pose.turn = packed;
    Channel<float> number;
    number.end = 1;
    number.offset = 1;
    number.halfRange = 2;
    number.packedPoints = {32767, 32767, 32767, 32767};
    for (Track track : {Track(pose), Track(number), Track(Corner(0)), Track(Straight(5, 6)), Track(pose)})
        data.tracks.push_back({std::move(track), {}, 0});
    std::string error;
    const std::optional<Animation> a = Animation::Make(data, error);
    REQUIRE(a.has_value());
    CHECK_EQ(a->TrackCount(), std::size_t{5});
    for (const std::size_t i : {std::size_t{0}, std::size_t{4}})
    {
        const Pose got = a->PoseAt(i, 0.5);
        CHECK(Near(got.place, {1, 2, 3}));
        CHECK(Near(got.size, 1.5));
        CHECK(Near(got.turn.z, 1));
    }
    CHECK(!a->PoseAt(1, 0.5).hasPlace);
    CHECK(Near(a->NumberAt(1, 0.3).value_or(0), 3));
    CHECK(Near(a->PoseAt(2, 1).place, {1, 0, 0}));
    CHECK(Near(a->NumberAt(3, 0.5).value_or(0), 5.5));
}
