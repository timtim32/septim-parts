// Data and moments that make no sense: each gives an error or a finite answer, never a crash or a hang.
#include "Check.h"
#include "septim/animation/Animation.h"
#include "septim/animation/Player.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
constexpr float MOST = std::numeric_limits<float>::max();
constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();
constexpr float ENDLESS = std::numeric_limits<float>::infinity();

std::optional<Animation> Try(Track track)
{
    AnimationData data;
    data.tracks.push_back({std::move(track), {}, 0});
    std::string error;
    std::optional<Animation> made = Animation::Make(data, error);
    CHECK_EQ(made.has_value(), error.empty());
    return made;
}

bool Refused(Track track) { return !Try(std::move(track)); }

Channel<float> Two()
{
    Channel<float> channel;
    channel.keys.resize(2);
    channel.keys[1].time = 1;
    return channel;
}

// A small row of random numbers, the same on every computer: a distribution of the library would not be.
class Dice
{
public:
    explicit Dice(std::uint32_t seed) : m_engine(seed) {}
    std::size_t Below(std::size_t n) { return static_cast<std::size_t>(m_engine()) % n; }
    float Wild()
    {
        constexpr std::array<float, 14> WILD{0,     -0.0f, 1,      -1,     1e-45f, 1e-30f, -1e-38f,
                                             1e10f, 0.5f,  -1e19f, 1e30f,  MOST,   -MOST,  3.14159f};
        return WILD[Below(WILD.size())];
    }
    void Fill(float& v) { v = Wild(); }
    void Fill(Vec3& v) { v = {Wild(), Wild(), Wild()}; }
    void Fill(Turn& v) { v = {Wild(), Wild(), Wild(), Wild()}; }

    template <typename V> Channel<V> Any()
    {
        constexpr std::array<KeyKind, 4> KINDS{KeyKind::Straight, KeyKind::Slopes, KeyKind::Tcb, KeyKind::Step};
        Channel<V> channel;
        channel.kind = KINDS[Below(4)];
        channel.begin = -1;
        channel.end = Below(4) == 0 ? -1.0f : 3.0f;
        const std::size_t count = Below(7);
        const std::size_t shape = Below(5);
        if (shape == 0)
            Fill(channel.fixed.emplace());
        else if (shape == 1)
        {
            channel.points.resize(4 + count);
            for (V& point : channel.points)
                Fill(point);
        }
        else if (shape == 2)
        {
            constexpr std::size_t PARTS = sizeof(V) / sizeof(float);
            for (std::size_t i = 0; i < (4 + count) * PARTS; ++i)
                channel.packedPoints.push_back(static_cast<std::int16_t>(static_cast<int>(Below(65536)) - 32768));
            channel.offset = Wild();
            channel.halfRange = Wild();
        }
        else
        {
            float time = Below(8) == 0 ? -MOST : -1.0f;
            for (std::size_t i = 0; i < count; ++i)
            {
                Key<V> key;
                key.time = time;
                Fill(key.value);
                Fill(key.arriving);
                Fill(key.leaving);
                key.tension = Wild();
                key.continuity = Wild();
                key.bias = Wild();
                channel.keys.push_back(key);
                constexpr std::array<float, 6> STEPS{0, 0, 1e-30f, 0.5f, 1, MOST};
                time = std::fmin(MOST, time + STEPS[Below(STEPS.size())]);
            }
        }
        return channel;
    }

private:
    std::mt19937 m_engine;
};

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool LengthOne(const Turn& t)
{
    return std::fabs(std::sqrt(static_cast<double>(t.w) * t.w + static_cast<double>(t.x) * t.x +
                               static_cast<double>(t.y) * t.y + static_cast<double>(t.z) * t.z) -
                     1) < 1e-5;
}

constexpr std::array<double, 14> MOMENTS{0, -1, 1e-30, 0.3, 0.5, 1, 2.7, 3, 1e300, -1e300, static_cast<double>(MOST),
                                         std::numeric_limits<double>::infinity(),
                                         -std::numeric_limits<double>::infinity(),
                                         std::numeric_limits<double>::quiet_NaN()};
} // namespace

TEST_CASE("hostile: damaged keys are refused, and say which track")
{
    Channel<float> keys = Two();
    keys.keys[1].time = -1;
    CHECK(Refused(keys));
    for (const float bad : {NOT_A_NUMBER, ENDLESS, -ENDLESS})
    {
        keys = Two();
        keys.keys[1].time = bad;
        CHECK(Refused(keys));
        keys = Two();
        keys.keys[1].value = bad;
        CHECK(Refused(keys));
        keys = Two();
        keys.keys[1].arriving = bad;
        CHECK(!Refused(keys)); // Not used by this kind.
        keys.kind = KeyKind::Slopes;
        CHECK(Refused(keys));
        keys = Two();
        keys.kind = KeyKind::Tcb;
        keys.keys[0].bias = bad;
        CHECK(Refused(keys));
        keys = Channel<float>();
        keys.fixed = bad;
        CHECK(Refused(keys));
    }
    for (const std::uint32_t kind : {0u, 4u, 6u, 4000000000u})
    {
        keys = Two();
        keys.kind = static_cast<KeyKind>(kind);
        CHECK(Refused(keys));
    }

    AnimationData data;
    for (Track track : {Track(Two()), Track(Two()), Track(keys)})
        data.tracks.push_back({std::move(track), {}, 0});
    std::string error;
    CHECK(!Animation::Make(data, error));
    CHECK(error.find("track 2") != std::string::npos);
}

TEST_CASE("hostile: damaged splines are refused")
{
    Channel<float> spline;
    spline.end = 1;
    spline.points = {1, 2, 3};
    CHECK(Refused(spline));
    spline.points.push_back(4);
    CHECK(!Refused(spline));
    spline.points[2] = NOT_A_NUMBER;
    CHECK(Refused(spline));
    spline.points[2] = 3;
    spline.end = -1;
    CHECK(Refused(spline));
    spline.end = ENDLESS;
    CHECK(Refused(spline));
    spline.end = 1;
    spline.keys = Two().keys;
    CHECK(Refused(spline));

    Channel<Vec3> packed;
    packed.end = 1;
    packed.packedPoints.assign(13, 0);
    CHECK(Refused(packed));
    packed.packedPoints.pop_back();
    CHECK(!Refused(packed));
    packed.halfRange = NOT_A_NUMBER;
    CHECK(Refused(packed));
}

TEST_CASE("hostile: damaged paths are refused")
{
    PathTrack path;
    CHECK(!Refused(path));
    path.followAxis = 3;
    CHECK(Refused(path));
    path.followAxis = -1;
    CHECK(Refused(path));
    path.followAxis = 0;
    path.curve.end = 1;
    path.curve.points.resize(4);
    CHECK(Refused(path));
}

TEST_CASE("hostile: an empty animation, and one of empty tracks")
{
    AnimationData data;
    std::string error;
    const std::optional<Animation> none = Animation::Make(data, error);
    REQUIRE(none.has_value());
    CHECK_EQ(none->TrackCount(), std::size_t{0});
    CHECK(!none->PoseAt(0, 0).hasPlace);
    CHECK(!Animation().NumberAt(0, 0));

    for (Track track : {Track(PoseTrack()), Track(Channel<float>()), Track(Channel<Vec3>()), Track(YesNoTrack()),
                        Track(PathTrack())})
        data.tracks.push_back({std::move(track), {}, 0});
    const std::optional<Animation> empty = Animation::Make(data, error);
    REQUIRE(empty.has_value());
    YesNoMemory memory;
    for (std::size_t i = 0; i < 6; ++i)
    {
        const Pose pose = empty->PoseAt(i, 0);
        CHECK(!pose.hasPlace && !pose.hasTurn && !pose.hasSize);
        CHECK(!empty->NumberAt(i, 0) && !empty->PointAt(i, 0) && !empty->YesNoSeen(i, memory, 0));
    }
}

TEST_CASE("hostile: turns of no length give a turn all the same")
{
    for (const KeyKind kind : {KeyKind::Straight, KeyKind::Slopes, KeyKind::Tcb, KeyKind::Step})
    {
        Channel<Turn> turn;
        turn.kind = kind;
        turn.keys.resize(3);
        for (std::size_t i = 0; i < 3; ++i)
        {
            turn.keys[i].time = static_cast<float>(i);
            turn.keys[i].value = {0, 0, 0, i == 1 ? 1e-30f : 0.0f};
        }
        PoseTrack pose;
        pose.turn = turn;
        const std::optional<Animation> a = Try(pose);
        REQUIRE(a.has_value());
        for (const double time : MOMENTS)
            CHECK(LengthOne(a->PoseAt(0, time).turn));
    }
    // Points of a spline that cancel each other out.
    Channel<Turn> spline;
    spline.end = 1;
    spline.points = {{1, 0, 0, 0}, {-1, 0, 0, 0}, {1, 0, 0, 0}, {-1, 0, 0, 0}};
    PoseTrack pose;
    pose.turn = spline;
    const std::optional<Animation> a = Try(pose);
    REQUIRE(a.has_value());
    for (int i = 0; i <= 64; ++i)
        CHECK(LengthOne(a->PoseAt(0, i / 64.0).turn));
}

TEST_CASE("hostile: wild numbers at wild moments give finite answers")
{
    Dice dice(20061);
    std::size_t made = 0;
    for (int round = 0; round < 20000; ++round)
    {
        PoseTrack pose;
        pose.place = dice.Any<Vec3>();
        pose.size = dice.Any<float>();
        if (dice.Below(3) == 0)
            pose.turn = Angles{dice.Any<float>(), dice.Any<float>(), dice.Any<float>()};
        else
            pose.turn = dice.Any<Turn>();
        PathTrack path;
        path.curve = dice.Any<Vec3>();
        path.curve.points.clear();
        path.curve.packedPoints.clear();
        path.share = dice.Any<float>();
        path.followAxis = static_cast<int>(dice.Below(3));
        YesNoTrack yesNo;
        for (const Key<float>& key : dice.Any<float>().keys)
            yesNo.keys.push_back({key.time, key.value > 0});

        AnimationData data;
        for (Track track : {Track(pose), Track(dice.Any<float>()), Track(dice.Any<Vec3>()), Track(path), Track(yesNo)})
            data.tracks.push_back({std::move(track), {}, 0});
        std::string error;
        const std::optional<Animation> a = Animation::Make(data, error);
        if (!a)
        {
            check::Report(false, "every one of these is allowed", __FILE__, __LINE__, error);
            return;
        }
        ++made;
        YesNoMemory memory;
        bool good = true;
        for (const double time : MOMENTS)
        {
            for (const std::size_t i : {std::size_t{0}, std::size_t{3}})
            {
                const Pose got = a->PoseAt(i, time);
                good = good && Finite(got.place) && std::isfinite(got.size) && LengthOne(got.turn);
            }
            good = good && std::isfinite(a->NumberAt(1, time).value_or(0)) &&
                   Finite(a->PointAt(2, time).value_or(Vec3{}));
            a->YesNoSeen(4, memory, time, dice.Below(2) == 0);
        }
        if (!good)
        {
            check::Report(false, "finite", __FILE__, __LINE__, "round " + std::to_string(round));
            return;
        }
    }
    CHECK_EQ(made, std::size_t{20000});
}

TEST_CASE("hostile: anything asked of a player in any order gives finite answers")
{
    Dice dice(77);
    const Layout layout{{"Root", "A", "B"}, {{"V", "", "", "", ""}, {"W", "", "", "", ""}}};
    for (int round = 0; round < 3000; ++round)
    {
        Player player;
        for (int i = 0; i < 4; ++i)
        {
            AnimationData data;
            data.begin = dice.Below(4) == 0 ? -1.0f : 0.0f;
            constexpr std::array<float, 6> ENDS{0, 1e-30f, 0.4f, 1, 50, MOST};
            data.end = ENDS[dice.Below(ENDS.size())];
            constexpr std::array<float, 4> SPEEDS{1, 1, 1e-30f, MOST};
            data.speed = SPEEDS[dice.Below(SPEEDS.size())];
            data.loops = dice.Below(3) > 0;
            data.root = "root";
            for (const char* bone : {"Root", "A", "B"})
            {
                PoseTrack pose;
                pose.place = dice.Any<Vec3>();
                pose.turn = dice.Any<Turn>();
                pose.size = dice.Any<float>();
                constexpr std::array<std::uint8_t, 4> PRIORITIES{10, 10, 20, 255};
                data.tracks.push_back({pose, {bone, "", "", "", ""}, PRIORITIES[dice.Below(4)]});
            }
            YesNoTrack yesNo;
            yesNo.missesNothing = true;
            for (const Key<float>& key : dice.Any<float>().keys)
                yesNo.keys.push_back({key.time, key.value > 0});
            data.tracks.push_back({dice.Any<float>(), {"V", "", "", "", ""}, 1});
            data.tracks.push_back({yesNo, {"W", "", "", "", ""}, 1});
            for (const char* mark : {"m:R", "m:L", "m:R"})
                data.textKeys.push_back({dice.Below(3) == 0 ? dice.Wild() : 0.1f * static_cast<float>(i), mark});
            std::string error;
            std::optional<Animation> made = Animation::Make(data, error);
            REQUIRE(made.has_value());
            CHECK(player.Add(Bind(std::make_shared<const Animation>(std::move(*made)), layout)) != NOBODY);
        }

        if (dice.Below(3) > 0)
            CHECK(player.SetSoftChanges(static_cast<double>(1 + dice.Below(3))));
        double clock = dice.Below(5) == 0 ? 1e15 : 0;
        std::array<Pose, 4> poses;
        std::array<Value, 3> values;
        for (int step = 0; step < 60; ++step)
        {
            const Id a = static_cast<Id>(dice.Below(5)), b = static_cast<Id>(dice.Below(5));
            StartSettings settings;
            constexpr std::array<double, 5> LENGTHS{0, 0.1, 0.5, 1e-9, 1e300};
            settings.length = LENGTHS[dice.Below(LENGTHS.size())];
            settings.weight = std::fabs(dice.Wild());
            settings.afresh = dice.Below(2) == 0;
            switch (dice.Below(9))
            {
            case 0:
                player.Start(a, settings);
                break;
            case 1:
                player.Stop(a, settings.length);
                break;
            case 2:
                player.CrossFade(a, b, settings);
                break;
            case 3:
            case 4:
                player.MatchedChange(a, b, settings);
                break;
            case 5:
                player.Poses(poses.data(), poses.size());
                player.ChangeFromPose(a, poses.data(), dice.Below(5), settings, dice.Wild());
                break;
            case 6:
                player.SetOffset(a, dice.Wild());
                break;
            case 7:
            {
                Playing playing = player.Get(a).value_or(Playing());
                playing.state = static_cast<State>(dice.Below(7));
                playing.length = settings.length;
                playing.from = 0.5f;
                playing.follows = b;
                playing.marksAhead = dice.Wild();
                if (dice.Below(2) == 0)
                    playing.time = dice.Wild();
                if (dice.Below(2) == 0)
                    playing.standsAt = dice.Wild();
                player.Set(a, playing);
                break;
            }
            default:
                break;
            }
            constexpr std::array<double, 6> STEPS{0, 0.016, 0.016, 0.4, 100, -5};
            clock += STEPS[dice.Below(STEPS.size())];
            player.Step(dice.Below(30) == 0 ? 1e300 : clock);

            player.Poses(poses.data(), poses.size());
            player.Values(values.data(), values.size());
            bool good = std::isfinite(values[0].number);
            for (const Pose& pose : poses)
                good = good && Finite(pose.place) && std::isfinite(pose.size) && LengthOne(pose.turn);
            if (dice.Below(4) > 0)
            {
                std::array<Pose, 5> shown;
                const std::size_t count = dice.Below(20) == 0 ? dice.Below(6) : 4;
                player.ShownPoses(shown.data(), count);
                for (std::size_t i = 0; i < count; ++i)
                    good = good && Finite(shown[i].place) && std::isfinite(shown[i].size) && LengthOne(shown[i].turn);
            }
            const RootMotion root = player.Root();
            good = good && std::isfinite(root.x) && std::isfinite(root.y) && std::isfinite(root.z);
            good = good && LengthOne(root.turn);
            double shares = 0;
            for (Id id = 0; id < 5; ++id)
            {
                const double share = player.ShareOf(id, 1);
                good = good && share >= 0 && share <= 1;
                shares += share;
                std::array<std::uint32_t, 2> keys{};
                good = good && player.Passed(id, keys.data(), keys.size()) <= 3;
            }
            good = good && shares <= 1.000001;
            if (!good)
            {
                check::Report(false, "finite", __FILE__, __LINE__,
                              "round " + std::to_string(round) + " step " + std::to_string(step));
                return;
            }
        }
    }
}
