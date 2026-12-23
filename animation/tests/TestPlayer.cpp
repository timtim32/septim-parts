// Several animations at once, on made-up ones: what chapters 5 to 9 of animation/BEHAVIOUR.md ask.
#include "Check.h"
#include "septim/animation/Clock.h"
#include "septim/animation/Player.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
bool Near(double a, double b, double most = 1e-5) { return std::fabs(a - b) <= most; }

template <typename V> Key<V> At(float time, V value)
{
    Key<V> key;
    key.time = time;
    key.value = value;
    return key;
}

// The bones of all these tests, and one value.
const Layout LAYOUT{{"Root", "Root NonAccum", "Arm", "Leg", "Tail"}, {{"Face", "", "Morpher", "", "Smile"}}};
constexpr std::size_t ROOT = 0, BODY = 1, ARM = 2, LEG = 3, TAIL = 4;

// An animation of `length` seconds in which the root goes `way` along x at even speed. Arm and leg stand at a place of
// their own, so that an answer shows how much each animation counts.
AnimationData Plain(float length, float way, float mark, std::uint8_t priority = 20)
{
    AnimationData data;
    data.name = "plain";
    data.end = length;
    data.loops = true;
    data.root = "Root";
    PoseTrack root, arm;
    root.place.keys = {At(0.0f, Vec3{0, 0, 0}), At(length, Vec3{way, 0, 0})};
    arm.place.fixed = Vec3{mark, 0, 0};
    arm.size.fixed = 1.0f;
    data.tracks.push_back({root, {"Root", "", "", "", ""}, priority});
    data.tracks.push_back({arm, {"Arm", "", "", "", ""}, priority});
    data.tracks.push_back({arm, {"Leg", "", "", "", ""}, priority});
    return data;
}

// One whose arm shows its own time.
AnimationData Clocked(float length, bool loops)
{
    AnimationData data = Plain(length, 0, 0);
    PoseTrack arm;
    arm.place.keys = {At(0.0f, Vec3{0, 0, 0}), At(length, Vec3{length, 0, 0})};
    data.tracks[ARM - 1].values = arm;
    data.loops = loops;
    return data;
}

std::shared_ptr<const Binding> Made(const AnimationData& data)
{
    std::string error;
    std::optional<Animation> made = Animation::Make(data, error);
    CHECK_EQ(error, "");
    if (!made)
        return nullptr;
    return Bind(std::make_shared<const Animation>(std::move(*made)), LAYOUT);
}

Pose PoseOf(const Player& player, std::size_t bone)
{
    std::array<Pose, 5> poses;
    player.Poses(poses.data(), poses.size());
    return poses[bone];
}
double PlaceOf(const Player& player, std::size_t bone) { return PoseOf(player, bone).place.x; }
double TimeOf(const Player& player, Id id) { return player.Get(id).value_or(Playing()).time.value_or(-1); }

StartSettings Over(double length, float weight = 1)
{
    StartSettings settings;
    settings.length = length;
    settings.weight = weight;
    return settings;
}

std::vector<std::string> KeysOf(const Player& player, Id id, const Binding& binding)
{
    std::array<std::uint32_t, 32> keys{};
    const std::size_t count = std::min(player.Passed(id, keys.data(), keys.size()), keys.size());
    std::vector<std::string> texts;
    for (std::size_t i = 0; i < count; ++i)
        texts.push_back(binding.animation->TextKeys()[keys[i]].text);
    return texts;
}
using Texts = std::vector<std::string>;
} // namespace

TEST_CASE("clock: loop, stay, there and back")
{
    CHECK_EQ(Within(1, 3, AtEnd::StartAgain, 2.5), 2.5);
    CHECK_EQ(Within(1, 3, AtEnd::StartAgain, 3), 3.0); // Exactly at the end it is the end.
    CHECK_EQ(Within(1, 3, AtEnd::StartAgain, 3.5), 1.5);
    CHECK_EQ(Within(1, 3, AtEnd::StartAgain, 5), 3.0);
    CHECK_EQ(Within(1, 3, AtEnd::StartAgain, 0.5), 2.5);
    CHECK_EQ(Within(1, 3, AtEnd::Stay, 7), 3.0);
    CHECK_EQ(Within(1, 3, AtEnd::Stay, -7), 1.0);
    CHECK_EQ(Within(1, 3, AtEnd::ThereAndBack, 3.5), 2.5);
    CHECK_EQ(Within(1, 3, AtEnd::ThereAndBack, 5), 1.0);
    CHECK_EQ(Within(1, 3, AtEnd::ThereAndBack, 5.5), 1.5);
    CHECK_EQ(Within(1, 1, AtEnd::StartAgain, 5), 1.0);
    CHECK_EQ(Within(1, 0, AtEnd::StartAgain, 5), 1.0);

    Controller flame;
    flame.end = 2;
    flame.speed = 0.5;
    flame.phase = 1.5;
    CHECK_EQ(septim::animation::TimeOf(flame, 0), 1.5);
    CHECK_EQ(septim::animation::TimeOf(flame, 3), 1.0);
    CHECK_EQ(septim::animation::TimeOf(flame, 1), 0.0); // At the end it has begun again already.
    flame.backwards = true;
    CHECK_EQ(septim::animation::TimeOf(flame, 0), 0.5);
}

TEST_CASE("clock: what makes no sense still gives a moment of the animation")
{
    constexpr double MOST = std::numeric_limits<double>::max(), ENDLESS = std::numeric_limits<double>::infinity();
    for (const AtEnd atEnd : {AtEnd::Stay, AtEnd::StartAgain, AtEnd::ThereAndBack})
        for (const double time : {MOST, -MOST, ENDLESS, -ENDLESS, std::nan(""), 1e-300, -1e-300, 1e17})
        {
            const double own = Within(0, 0.866666794, atEnd, time);
            CHECK(own >= 0 && own <= 0.866666794);
        }
}

TEST_CASE("player: its own time begins at the first step after the start")
{
    const auto loop = Made(Clocked(2, true)), once = Made(Clocked(2, false));
    Player player;
    const Id a = player.Add(loop), b = player.Add(once);
    player.Step(5);
    CHECK(player.Start(a));
    CHECK(player.Start(b));
    CHECK(!player.Get(a)->time);
    player.Step(10);
    CHECK_EQ(TimeOf(player, a), 0.0);
    player.Step(11.5);
    CHECK_EQ(TimeOf(player, a), 1.5);
    player.Step(12);
    CHECK_EQ(TimeOf(player, a), 2.0); // The end, not the begin.
    player.Step(12.5);
    CHECK_EQ(TimeOf(player, a), 0.5); // No time is lost at the seam.
    CHECK_EQ(TimeOf(player, b), 2.0);
    player.Step(1000);
    CHECK_EQ(TimeOf(player, b), 2.0);
    CHECK(player.Get(b)->state == State::On); // It does not stop by itself.
}

TEST_CASE("player: an offset that grows each step makes it faster, also while it fades")
{
    const auto binding = Made(Clocked(100, true));
    Player player;
    const Id id = player.Add(binding);
    player.Start(id, Over(4));
    player.Step(0);
    for (int i = 1; i <= 100; ++i)
    {
        CHECK(player.SetOffset(id, player.Get(id)->offset + 0.3 * 0.1));
        player.Step(i * 0.1);
    }
    CHECK(Near(TimeOf(player, id), 13));
}

TEST_CASE("player: started again without afresh it goes on where it was")
{
    const auto binding = Made(Clocked(10, false));
    Player player;
    const Id id = player.Add(binding);
    player.Start(id);
    player.Step(0);
    player.Step(3);
    player.Stop(id);
    player.Step(50);
    CHECK_EQ(TimeOf(player, id), 3.0);
    StartSettings again;
    again.afresh = false;
    player.Start(id, again);
    player.Step(60);
    CHECK_EQ(TimeOf(player, id), 3.0);
    player.Step(61);
    CHECK_EQ(TimeOf(player, id), 4.0);
}

TEST_CASE("player: one animation alone counts fully, whatever its weight and however far it has faded")
{
    const auto binding = Made(Plain(1, 0, 10));
    Player player;
    const Id id = player.Add(binding);
    player.Start(id, Over(1, 0.25f));
    for (const double clock : {0.0, 0.1, 0.9, 1.5})
    {
        player.Step(clock);
        CHECK_EQ(PlaceOf(player, ARM), 10.0);
        CHECK_EQ(player.ShareOf(id, ARM), 1.0);
    }
    player.Stop(id, 1);
    player.Step(2);
    player.Step(2.9);
    CHECK_EQ(PlaceOf(player, ARM), 10.0);
    player.Step(3);
    CHECK(!PoseOf(player, ARM).hasPlace);
}

TEST_CASE("player: a cross-fade goes in a straight line")
{
    const auto one = Made(Plain(1, 0, 0)), other = Made(Plain(1, 0, 100));
    Player player;
    const Id a = player.Add(one), b = player.Add(other);
    player.Start(a);
    player.Step(0);
    CHECK(player.CrossFade(a, b, Over(1)));
    player.Step(2);
    CHECK(Near(PlaceOf(player, ARM), 0));
    CHECK(player.Get(a)->state == State::FadingOut);
    CHECK(player.Get(b)->state == State::FadingIn);
    player.Step(2.25);
    CHECK(Near(PlaceOf(player, ARM), 25));
    player.Step(2.75);
    CHECK(Near(PlaceOf(player, ARM), 75));
    player.Step(2.99995); // So near to the end is past it.
    CHECK_EQ(PlaceOf(player, ARM), 100.0);
    CHECK(player.Get(a)->state == State::Off);
    CHECK(player.Get(b)->state == State::On);
}

TEST_CASE("player: weights divide what has the same priority")
{
    const auto one = Made(Plain(1, 0, 0)), other = Made(Plain(1, 0, 100));
    Player player;
    const Id a = player.Add(one), b = player.Add(other);
    player.Start(a);
    player.Start(b, Over(0, 3));
    player.Step(0);
    CHECK(Near(PlaceOf(player, ARM), 75));
}

TEST_CASE("player: a higher priority hides a lower one, and fades in over it as chapter 6.2 says")
{
    const auto walk = Made(Plain(1, 0, 0, 20)), hit = Made(Plain(1, 0, 100, 50)), low = Made(Plain(1, 0, 5000, 10));
    Player player;
    const Id a = player.Add(walk), b = player.Add(hit), c = player.Add(low);
    player.Start(a);
    player.Start(c);
    player.Step(0);
    player.Start(b, Over(1));
    player.Step(1);
    CHECK(Near(PlaceOf(player, ARM), 0));
    for (const double e : {0.25, 0.5, 0.75})
    {
        player.Step(1 + e);
        CHECK(Near(PlaceOf(player, ARM), 100 * e * e / (e * e + 1 - e)));
    }
    player.Step(2);
    CHECK_EQ(PlaceOf(player, ARM), 100.0);
}

TEST_CASE("player: two that change at the highest priority leave nothing for the lower one")
{
    const auto walk = Made(Plain(1, 0, 5000, 20)), one = Made(Plain(1, 0, 0, 50)), other = Made(Plain(1, 0, 100, 50));
    Player player;
    const Id a = player.Add(walk), b = player.Add(one), c = player.Add(other);
    player.Start(a);
    player.Start(b);
    player.Step(0);
    player.CrossFade(b, c, Over(1));
    player.Step(1);
    player.Step(1.5);
    CHECK(Near(PlaceOf(player, ARM), 50));
}

TEST_CASE("player: when everything higher only just begins, the lower one still counts")
{
    const auto walk = Made(Plain(1, 0, 7, 20)), one = Made(Plain(1, 0, 0, 50)), other = Made(Plain(1, 0, 100, 60));
    Player player;
    const Id a = player.Add(walk), b = player.Add(one), c = player.Add(other);
    player.Start(a);
    player.Step(0);
    player.Start(b, Over(1));
    player.Start(c, Over(1));
    player.Step(1);
    CHECK_EQ(PlaceOf(player, ARM), 7.0);
    // The same with the lowest one last.
    player.Stop(a);
    player.Stop(b);
    player.Stop(c);
    const Id d = player.Add(walk);
    player.Start(d);
    player.Start(b, Over(1));
    player.Start(c, Over(1));
    player.Step(2);
    CHECK_EQ(PlaceOf(player, ARM), 7.0);
    player.Start(d, Over(0, 0)); // Even without any weight: it is the only one left.
    player.Step(2);
    CHECK_EQ(PlaceOf(player, ARM), 7.0);
    // Weights of 0 everywhere: still an answer.
    player.Stop(b);
    player.Stop(c);
    player.Start(a, Over(0, 0));
    player.Start(d, Over(0, 0));
    player.Step(3);
    CHECK_EQ(PlaceOf(player, ARM), 7.0);
}

TEST_CASE("player: priority 255 is the one given at the start, and the root's child has that of the root")
{
    AnimationData open = Plain(1, 0, 100, 255), body = Plain(1, 0, 0, 20);
    PoseTrack child;
    child.place.fixed = Vec3{3, 0, 0};
    body.tracks.push_back({child, {"root nonaccum", "", "", "", ""}, 90});
    child.place.fixed = Vec3{4, 0, 0};
    AnimationData strong = Plain(1, 0, 50, 50);
    strong.tracks.push_back({child, {"Root NonAccum", "", "", "", ""}, 1});
    Player player;
    const Id a = player.Add(Made(body)), b = player.Add(Made(open)), c = player.Add(Made(strong));
    player.Start(a);
    StartSettings settings;
    settings.priority = 10;
    player.Start(b, settings);
    player.Step(0);
    CHECK_EQ(PlaceOf(player, ARM), 0.0);
    settings.priority = 30;
    player.Start(b, settings);
    player.Step(1);
    CHECK_EQ(PlaceOf(player, ARM), 100.0);
    player.Start(c);
    player.Step(2);
    CHECK_EQ(PlaceOf(player, BODY), 4.0);
}

TEST_CASE("player: each part of a pose is mixed over those who say something about it")
{
    AnimationData one = Plain(1, 0, 10), other = Plain(1, 0, 20);
    PoseTrack turned, sized;
    Channel<Turn> turn;
    turn.fixed = Turn{0.70710678f, 0, 0, 0.70710678f};
    turned.turn = turn;
    sized.size.fixed = 3.0f;
    sized.place.fixed = Vec3{8, 0, 0};
    // The same turn as none at all, with the other sign.
    turn.fixed = Turn{-1, 0, 0, 0};
    sized.turn = turn;
    one.tracks[2].values = turned;
    other.tracks[2].values = sized;
    Player player;
    const Id a = player.Add(Made(one)), b = player.Add(Made(other));
    player.Start(a);
    player.Start(b);
    player.Step(0);
    const Pose leg = PoseOf(player, LEG);
    CHECK(leg.hasPlace && Near(leg.place.x, 8));
    CHECK(leg.hasSize && Near(leg.size, 3));
    CHECK(leg.hasTurn && Near(2 * std::atan2(std::fabs(leg.turn.z), std::fabs(leg.turn.w)), 0.78539816));
    CHECK(Near(PlaceOf(player, ARM), 15));
    const Pose tail = PoseOf(player, TAIL);
    CHECK(!tail.hasPlace && !tail.hasTurn && !tail.hasSize);
}

TEST_CASE("player: between a start and the first step the new one does not count")
{
    const auto walk = Made(Plain(1, 0, 1, 20)), hit = Made(Plain(1, 0, 2, 50)), low = Made(Plain(1, 0, 3, 10));
    Player player;
    const Id a = player.Add(walk), b = player.Add(hit), c = player.Add(low);
    player.Start(a);
    CHECK(!PoseOf(player, ARM).hasPlace);
    player.Step(0);
    player.Start(c);
    CHECK_EQ(PlaceOf(player, ARM), 1.0);
    player.Start(b);
    CHECK(!PoseOf(player, ARM).hasPlace); // It has the highest priority: the bone stays as it is.
    player.Step(0);
    CHECK_EQ(PlaceOf(player, ARM), 2.0);
}

TEST_CASE("player: what is half in goes on from there")
{
    const auto walk = Made(Plain(1, 0, 0, 20)), hit = Made(Plain(1, 0, 100, 50));
    Player player;
    const Id a = player.Add(walk), b = player.Add(hit);
    player.Start(a);
    player.Start(b, Over(1));
    player.Step(0);
    player.Step(0.5);
    const double before = PlaceOf(player, ARM);
    player.Stop(b, 1);
    CHECK(Near(PlaceOf(player, ARM), before));
    player.Step(0.5);
    CHECK(Near(PlaceOf(player, ARM), before));
    player.Step(1);
    const double e = 0.25;
    CHECK(Near(PlaceOf(player, ARM), 100 * e * e / (e * e + 1 - e)));
    StartSettings back = Over(1);
    back.afresh = false;
    player.Start(b, back);
    player.Step(1);
    CHECK(Near(PlaceOf(player, ARM), 100 * e * e / (e * e + 1 - e)));
    CHECK(Near(TimeOf(player, b), 1));
}

TEST_CASE("root: it adds up its way over the seam, and never puts it in the pose")
{
    const auto binding = Made(Plain(2, 100, 0));
    Player player;
    const Id id = player.Add(binding);
    player.Start(id);
    player.Step(0);
    CHECK_EQ(player.Root().x, 0.0);
    player.Step(1.5);
    CHECK(Near(player.Root().x, 75));
    player.Step(2);
    CHECK(Near(player.Root().x, 100));
    player.Step(2.5);
    CHECK(Near(player.Root().x, 125));
    CHECK(!PoseOf(player, ROOT).hasPlace && !PoseOf(player, ROOT).hasTurn);
    CHECK(Near(player.TakeRoot().x, 125));
    CHECK_EQ(player.Root().x, 0.0);
    player.Step(23.5); // Ten rounds and a half in one step.
    CHECK(Near(player.Root().x, 1050, 0.001));
    player.SetOffset(id, player.Get(id)->offset - 3); // Set back over a seam.
    player.Step(23.5);
    CHECK(Near(player.Root().x, 900, 0.001));
    CHECK(Near(binding->animation->RootWay().x, 100));
}

TEST_CASE("root: one that joins or leaves does not hold the others up")
{
    const auto walk = Made(Plain(10, 100, 0)), run = Made(Plain(10, 300, 0));
    Player player;
    const Id a = player.Add(walk), b = player.Add(run);
    player.Start(a);
    player.Step(0);
    player.Step(1);
    player.Start(b);
    player.Step(2);
    CHECK(Near(player.Root().x, 20)); // The run only begins: no jump and no standstill.
    player.Step(3);
    CHECK(Near(player.Root().x, 40));
    player.Stop(a);
    player.Step(4);
    CHECK(Near(player.Root().x, 70));
    // Started again it counts from nothing, not from its last place.
    player.Start(a, {});
    player.Stop(b);
    player.Step(5);
    CHECK(Near(player.Root().x, 70));
    player.Step(6);
    CHECK(Near(player.Root().x, 80));
}

TEST_CASE("root: two that start at once do not jump to the middle of their places")
{
    AnimationData far = Plain(1, 10, 0);
    PoseTrack root;
    root.place.keys = {At(0.0f, Vec3{500, 0, 0}), At(1.0f, Vec3{510, 0, 0})};
    far.tracks[0].values = root;
    Player player;
    const Id a = player.Add(Made(far)), b = player.Add(Made(Plain(1, 30, 0)));
    player.Start(a);
    player.Start(b);
    player.Step(0);
    CHECK_EQ(player.Root().x, 0.0);
    player.Step(0.5);
    CHECK(Near(player.Root().x, 10));
}

TEST_CASE("root: one that turns goes on in the direction it has")
{
    // A quarter turn to the left in each round, and then 10 forward in that direction: along a square.
    AnimationData data = Plain(2, 0, 0);
    PoseTrack root;
    Channel<Turn> turn;
    turn.keys = {At(0.0f, Turn{1, 0, 0, 0}), At(1.0f, Turn{0.70710678f, 0, 0, 0.70710678f}),
                 At(2.0f, Turn{0.70710678f, 0, 0, 0.70710678f})};
    root.turn = turn;
    root.place.keys = {At(0.0f, Vec3{0, 0, 0}), At(1.0f, Vec3{0, 0, 0}), At(2.0f, Vec3{0, 10, 0})};
    data.tracks[0].values = root;
    const auto binding = Made(data);
    for (const double length : {2.0, 0.5, 6.0})
    {
        Player player;
        const Id id = player.Add(binding);
        player.Start(id);
        for (double clock = 0; clock <= 6; clock += length)
            player.Step(clock);
        // Up by 10, to the left by 10, down by 10.
        CHECK(Near(player.Root().x, -10, 0.001));
        CHECK(Near(player.Root().y, 0, 0.001));
        CHECK(Near(std::fabs(player.Root().turn.z), 0.70710678, 0.001));
    }
}

TEST_CASE("text keys: once for each round, whatever the steps are")
{
    AnimationData data = Plain(1, 0, 0);
    data.textKeys = {{0, "start"}, {0.25f, "m:L\r\nSound: foot"}, {0.5f, "Hit"}, {1, "end"}};
    const auto binding = Made(data);
    CHECK_EQ(binding->animation->TextKeys().size(), std::size_t{5});
    CHECK(binding->animation->FindText("hIT") == std::size_t{3});
    CHECK(!binding->animation->FindText("hit", 4));

    for (const double step : {1.0 / 3, 0.25, 0.1, 1.0 / 144, 0.7})
    {
        Player player;
        const Id id = player.Add(binding);
        player.Start(id);
        std::array<int, 5> told{};
        const int steps = static_cast<int>(std::floor(20.6 / step));
        for (int i = 0; i <= steps; ++i)
        {
            player.Step(i * step);
            std::array<std::uint32_t, 8> keys{};
            const std::size_t count = player.Passed(id, keys.data(), keys.size());
            REQUIRE(count <= keys.size());
            for (std::size_t k = 0; k < count; ++k)
                ++told[keys[k]];
        }
        const double end = steps * step;
        for (std::size_t k = 0; k < told.size(); ++k)
        {
            const int want = static_cast<int>(std::floor(end - binding->animation->TextKeys()[k].time + 1e-9)) + 1;
            CHECK_EQ(told[k], want);
        }
    }
}

TEST_CASE("player: whole rounds off the offset are no way back")
{
    AnimationData data = Plain(1.5f, 300, 0);
    data.textKeys = {{0.0f, "start"}, {0.4f, "left"}, {1.1f, "right"}, {1.5f, "end"}};
    const auto walk = Made(data);
    // How long a step is, how much faster it goes, and whether the clock takes part.
    struct
    {
        double step, faster;
        bool setsClock;
    } const tries[] = {{0.01, 0, false}, {0.03, 0.3, false}, {0.3, 0.3, false}, {0.9, 0, false},
                       {1.35, 0, false}, {0.03, 0.3, true},  {0.7, 0, true}};
    for (const auto& one : tries)
    {
        Player player, plain;
        const Id id = player.Add(walk), same = plain.Add(walk);
        player.Start(id);
        plain.Start(same);
        double clock = 100, plainClock = 100, wrong = 0;
        std::size_t told = 0, toldPlain = 0;
        player.Step(clock);
        plain.Step(plainClock);
        for (int i = 0; i < 401; ++i)
        {
            clock += one.step;
            plainClock += one.step * (1 + one.faster);
            double offset = player.Get(id)->offset + one.step * one.faster;
            if (clock + offset > 1.5)
                offset -= 1.5;
            if (one.setsClock && i % 7 == 3)
            {
                clock -= 20;
                offset += 20;
            }
            player.SetOffset(id, offset);
            player.Step(clock);
            plain.Step(plainClock);
            told += KeysOf(player, id, *walk).size();
            toldPlain += KeysOf(plain, same, *walk).size();
            wrong = std::max(wrong, std::fabs(player.TakeRoot().x - plain.TakeRoot().x));
        }
        CHECK(wrong < 1e-6);
        CHECK_EQ(told, toldPlain);
    }

    // Many rounds ahead is a real way, and less than half a round back too.
    Player player;
    const Id id = player.Add(walk);
    player.Start(id);
    player.Step(0);
    player.Step(1);
    player.TakeRoot();
    player.SetOffset(id, 15);
    player.Step(1);
    CHECK(Near(player.TakeRoot().x, 3000));
    player.SetOffset(id, 14.9);
    player.Step(1);
    CHECK(Near(player.TakeRoot().x, -20));
    player.SetOffset(id, 14.9 - 1.5 - 0.5); // More than a round, to another place, while the clock stands still.
    player.Step(1);
    CHECK(Near(player.TakeRoot().x, -400));
    player.SetOffset(id, 14.9);
    player.Step(1);
    player.TakeRoot();
    // The clock leaps and the offset goes against it: time stood still.
    player.SetOffset(id, 14.9 - 1000.25);
    player.Step(1001.25);
    CHECK(Near(player.TakeRoot().x, 0));
}

TEST_CASE("player: whole rounds off the offset during a matched change, and at the last step")
{
    AnimationData walkData = Plain(1.5f, 300, 0), runData = Plain(1, 500, 1);
    walkData.textKeys = {{0.3f, "m:L"}, {1.0f, "m:R"}};
    runData.textKeys = {{0.1f, "m:L"}, {0.6f, "m:R"}};
    const auto walk = Made(walkData), run = Made(runData);
    Player player, plain;
    for (Player* one : {&player, &plain})
    {
        one->Add(walk);
        one->Add(run);
        one->Start(0);
    }
    double wrong = 0;
    const auto step = [&](int i)
    {
        const double clock = i * 0.05;
        for (const Id id : {Id{0}, Id{1}})
            if (const Playing now = *player.Get(id); now.time && clock + now.offset > (id == 0 ? 1.5 : 1.0))
                player.SetOffset(id, now.offset - (id == 0 ? 1.5 : 1.0));
        player.Step(clock);
        plain.Step(clock);
        const RootMotion a = player.TakeRoot(), b = plain.TakeRoot();
        wrong = std::max(wrong, std::fabs(a.x - b.x));
        for (const Id id : {Id{0}, Id{1}})
            CHECK(Near(TimeOf(player, id), TimeOf(plain, id), 1e-9));
    };
    for (int i = 0; i < 60; ++i)
        step(i);
    for (Player* one : {&player, &plain})
        CHECK(one->MatchedChange(0, 1, Over(2.5)));
    for (int i = 60; i < 130; ++i)
        step(i);
    for (Player* one : {&player, &plain})
        one->Stop(1, 0.52);
    for (int i = 130; i < 145; ++i)
        step(i);
    CHECK(wrong < 1e-4); // Places are 32-bit numbers.
}

TEST_CASE("player: an offset that is set between the start and the first step counts")
{
    const auto idle = Made(Clocked(3, true)), door = Made(Clocked(3, false));
    for (const double length : {0.0, 0.5})
        for (const auto& binding : {idle, door})
        {
            Player player;
            const Id id = player.Add(binding);
            player.Step(50);
            player.Start(id, Over(length));
            CHECK(player.SetOffset(id, -47.6));
            // It can be kept and put back in between.
            Player other;
            other.Add(binding);
            CHECK(other.Set(id, *player.Get(id)));
            for (Player* one : {&player, &other})
            {
                one->Step(50);
                CHECK(Near(TimeOf(*one, id), 2.4));
                if (length == 0)
                    CHECK(Near(PlaceOf(*one, ARM), 2.4));
                CHECK_EQ(one->TakeRoot().x, 0.0);
                one->Step(50.5);
                CHECK(Near(TimeOf(*one, id), 2.9));
            }
            // Only for that one start.
            player.Start(id, Over(length));
            player.Step(51);
            CHECK_EQ(TimeOf(player, id), 0.0);
        }

    // Without `SetOffset` it begins at its begin, whatever offset is left from before.
    Player player;
    const Id id = player.Add(idle);
    player.SetOffset(id, 7);
    player.Start(id);
    player.Step(50);
    CHECK_EQ(TimeOf(player, id), 0.0);
    // The clock may be set back in between.
    player.Start(id);
    player.SetOffset(id, -48);
    player.ShiftClock(-10);
    player.Step(40);
    CHECK(Near(TimeOf(player, id), 2));
    // One that stands still in a change from a pose stays there.
    player.ChangeFromPose(id, nullptr, 0, Over(0.5), 1.25);
    player.SetOffset(id, -39);
    player.Step(40.1);
    CHECK_EQ(TimeOf(player, id), 1.25);
}

TEST_CASE("text keys: in the order they were passed, and not twice for the same moment")
{
    AnimationData data = Plain(1, 0, 0);
    data.textKeys = {{0.9f, "late"}, {0.1f, "early"}, {0.5f, "middle"}};
    const auto binding = Made(data);
    Player player;
    const Id id = player.Add(binding);
    player.Start(id);
    CHECK(KeysOf(player, id, *binding).empty());
    player.Step(0);
    CHECK(KeysOf(player, id, *binding).empty());
    player.Step(0.5);
    CHECK((KeysOf(player, id, *binding) == Texts{"early", "middle"}));
    player.Step(0.5);
    CHECK(KeysOf(player, id, *binding).empty());
    player.Step(1.2);
    CHECK((KeysOf(player, id, *binding) == Texts{"late", "early"}));
    player.Step(4.3); // Longer than a round: each once.
    CHECK((KeysOf(player, id, *binding) == Texts{"middle", "late", "early"}));
    player.SetOffset(id, player.Get(id)->offset - 0.7);
    player.Step(4.3);
    CHECK(KeysOf(player, id, *binding).empty()); // Set back: nothing was passed.
}

TEST_CASE("text keys: a key exactly at a step is told once, also when it stops and goes on there")
{
    AnimationData data = Plain(2, 0, 0);
    data.loops = false;
    data.textKeys = {{0, "start"}, {0.5f, "Hit"}, {0.5f, "Sound"}, {2, "end"}};
    const auto binding = Made(data);
    Player player;
    const Id id = player.Add(binding);
    StartSettings goOn;
    goOn.afresh = false; // It never played, so it begins at its begin all the same.
    player.Start(id, goOn);
    player.Step(0);
    CHECK((KeysOf(player, id, *binding) == Texts{"start"}));
    player.Step(0.5);
    std::array<std::uint32_t, 2> keys{77, 77};
    CHECK_EQ(player.Passed(id, keys.data(), 1), std::size_t{2}); // More than there is room for.
    CHECK_EQ(keys[0], 1u);
    CHECK_EQ(keys[1], 77u);
    player.Stop(id);
    player.Start(id, goOn);
    player.Step(1);
    CHECK(KeysOf(player, id, *binding).empty());
    player.Step(1.25);
    CHECK(KeysOf(player, id, *binding).empty());
    player.Step(2.5);
    CHECK((KeysOf(player, id, *binding) == Texts{"end"}));
    player.Step(3.5);
    CHECK(KeysOf(player, id, *binding).empty());
}

TEST_CASE("player: what is stopped before its first step was never there")
{
    const auto binding = Made(Plain(1, 0, 1));
    Player player;
    const Id id = player.Add(binding);
    player.Start(id);
    player.Stop(id, 1);
    CHECK(player.Get(id)->state == State::Off);
}

TEST_CASE("text keys: one that leaves tells its keys up to the end of the change")
{
    AnimationData data = Plain(4, 0, 0);
    data.textKeys = {{1.4f, "before"}, {1.6f, "after"}};
    const auto binding = Made(data);
    Player player;
    const Id id = player.Add(binding);
    player.Start(id);
    player.Step(0);
    player.Step(1);
    player.Stop(id, 0.5);
    player.Step(1);
    player.Step(2);
    CHECK(player.Get(id)->state == State::Off);
    CHECK((KeysOf(player, id, *binding) == Texts{"before"}));
    player.Step(3);
    CHECK(KeysOf(player, id, *binding).empty());
}

namespace
{
// Two feet: the marks at the given moments. The leg shows the own time.
std::shared_ptr<const Binding> Feet(float length, float way, std::vector<TextKey> keys)
{
    AnimationData data = Plain(length, way, 0);
    PoseTrack leg;
    leg.place.keys = {At(0.0f, Vec3{0, 0, 0}), At(length, Vec3{length, 0, 0})};
    data.tracks[2].values = leg;
    data.textKeys = std::move(keys);
    return Made(data);
}
} // namespace

TEST_CASE("matched change: the feet come down together, also over the seam")
{
    const auto walk = Feet(1, 100, {{0.2f, "m:R"}, {0.6f, "m:L"}});
    const auto run = Feet(0.8f, 300, {{0.3f, "M:r"}, {0.5f, "m:l"}});
    for (const double begin : {0.3, 0.9, 0.1})
    {
        Player player;
        const Id a = player.Add(walk), b = player.Add(run);
        player.Start(a);
        player.Step(0);
        player.Step(begin);
        CHECK(player.CanMatch(a, b));
        CHECK(player.MatchedChange(a, b, Over(1)));
        for (int i = 0; i < 40; ++i)
        {
            player.Step(begin + i / 40.0);
            // Where each is between its own two marks.
            const auto share = [](double time, double right, double left, double length)
            {
                if (time >= right && time <= left)
                    return (time - right) / (left - right);
                return 1 + (time > left ? time - left : time + length - left) / (right + length - left);
            };
            const double one = share(TimeOf(player, a), 0.2, 0.6, 1), other = share(TimeOf(player, b), 0.3, 0.5, 0.8);
            CHECK(Near(std::remainder(one - other, 2), 0, 1e-5));
            CHECK(Near(player.ShareOf(b, ARM), i / 40.0));
        }
        CHECK(Near(player.Get(b)->offset + begin + 39 / 40.0, TimeOf(player, b) + 0.8, 0.81));
        player.Step(begin + 1);
        CHECK(player.Get(a)->state == State::Off);
        CHECK(player.Get(b)->state == State::On);
        CHECK(player.Get(a)->follows == NOBODY);
    }
}

TEST_CASE("matched change: the root goes on without a jump when the old one goes over its seam")
{
    const auto walk = Feet(1, 100, {{0.2f, "m:R"}, {0.6f, "m:L"}});
    const auto run = Feet(0.5f, 100, {{0.1f, "m:R"}, {0.3f, "m:L"}}); // The same steps, twice as fast.
    Player player;
    const Id a = player.Add(walk), b = player.Add(run);
    player.Start(a);
    player.Step(0);
    player.Step(0.9);
    CHECK(player.MatchedChange(a, b, Over(1)));
    player.Step(0.9);
    double last = player.Root().x;
    for (int i = 1; i <= 100; ++i)
    {
        player.Step(0.9 + i / 100.0);
        CHECK(Near(player.Root().x - last, 2, 0.001)); // Both go at the speed of the run.
        last = player.Root().x;
    }
}

TEST_CASE("matched change: of two marks that are the same, the one with the same next mark")
{
    const auto walk = Feet(1, 0, {{0.2f, "m:R"}, {0.6f, "m:L"}});
    const auto run = Feet(1, 0, {{0.1f, "m:R"}, {0.3f, "m:R"}, {0.5f, "m:L"}});
    Player player;
    const Id a = player.Add(walk), b = player.Add(run);
    player.Start(a);
    player.Step(0);
    player.Step(0.4);
    CHECK(player.MatchedChange(a, b, Over(1)));
    player.Step(0.4);
    CHECK(Near(TimeOf(player, b), 0.4));
}

TEST_CASE("matched change: the old one tells its keys up to the end of the change and no further")
{
    const auto walk = Feet(1, 0, {{0.2f, "m:R"}, {0.58f, "in"}, {0.62f, "out"}, {0.7f, "m:L"}});
    const auto run = Feet(1, 0, {{0.2f, "m:R"}, {0.7f, "m:L"}});
    Player player;
    const Id a = player.Add(walk), b = player.Add(run);
    player.Start(a);
    player.Step(0);
    player.Step(0.4);
    CHECK(player.MatchedChange(a, b, Over(0.2)));
    player.Step(0.4);
    player.Step(0.65);
    CHECK((KeysOf(player, a, *walk) == Texts{"in"}));
}

TEST_CASE("matched change: not without marks that match")
{
    const auto walk = Feet(1, 0, {{0.2f, "m:R"}, {0.6f, "m:L"}});
    const auto none = Feet(1, 0, {{0.2f, "R"}}), front = Feet(1, 0, {{0.2f, "m:FR"}, {0.6f, "m:FL"}});
    const auto half = Feet(1, 0, {{0.2f, "m:R"}});
    const auto turned = Feet(1, 0, {{0.2f, "m:L"}, {0.6f, "m:R"}}); // It has both, but begins with the other foot.
    AnimationData more = Plain(1, 0, 0);
    more.textKeys = {{0.2f, "m:R"}, {0.6f, "m:L"}};
    more.tracks.push_back(more.tracks.back());
    Player player;
    const Id a = player.Add(walk), b = player.Add(none), c = player.Add(front), d = player.Add(half),
             e = player.Add(Made(more)), f = player.Add(walk), g = player.Add(turned);
    player.Start(a);
    player.Step(0);
    for (const Id other : {a, b, c, d, e, g, NOBODY})
        CHECK(!player.MatchedChange(a, other, Over(1)));
    CHECK(!player.MatchedChange(a, f, Over(0)));
    CHECK(player.Get(a)->state == State::On);
    CHECK(player.MatchedChange(a, f, Over(1)));
    // When the new one goes away the old one goes on by itself.
    player.Step(0.5);
    player.Remove(f);
    player.Step(0.75);
    CHECK(Near(TimeOf(player, a), 0.75));
}

TEST_CASE("frozen pose: the new one stands still until the change is over")
{
    AnimationData data = Clocked(2, true);
    data.textKeys = {{0, "start"}, {0.4f, "Hit"}};
    const auto binding = Made(data);
    Player player;
    const Id id = player.Add(binding);
    std::array<Pose, 5> now;
    now[ARM].place = {100, 0, 0};
    now[ARM].hasPlace = true;
    now[TAIL].place = {1, 0, 0};
    now[TAIL].hasPlace = true;
    CHECK(player.ChangeFromPose(id, now.data(), now.size(), Over(1), 1));
    player.Step(10);
    CHECK_EQ(PlaceOf(player, ARM), 100.0);
    player.Step(10.25);
    CHECK_EQ(TimeOf(player, id), 1.0);
    CHECK(Near(PlaceOf(player, ARM), 75.25));
    CHECK(!PoseOf(player, TAIL).hasPlace); // The animation has nothing to say there.
    CHECK(Near(player.ShareOf(id, ARM), 0.25));
    player.Step(11.5); // Half a second past the end of the change.
    CHECK(Near(TimeOf(player, id), 1.5));
    CHECK(Near(PlaceOf(player, ARM), 1.5));
    CHECK(player.Get(id)->state == State::On);

    // A pose that is damaged says nothing.
    now[ARM].place = {std::numeric_limits<float>::quiet_NaN(), 0, 0};
    now[LEG].hasTurn = true;
    now[LEG].turn = {0, 0, 0, std::numeric_limits<float>::infinity()};
    CHECK(player.ChangeFromPose(id, now.data(), now.size(), Over(1)));
    player.Step(11.5);
    player.Step(11.7);
    CHECK_EQ(PlaceOf(player, ARM), 0.0);
    CHECK(std::isfinite(PoseOf(player, LEG).turn.z));

    // From the begin when nothing else is said, and without a length at once.
    CHECK(player.ChangeFromPose(id, now.data(), now.size(), Over(1)));
    player.Step(12);
    CHECK_EQ(TimeOf(player, id), 0.0);
    CHECK((KeysOf(player, id, *binding) == Texts{"start"}));
    CHECK(player.ChangeFromPose(id, now.data(), now.size(), Over(0)));
    player.Step(13);
    CHECK_EQ(PlaceOf(player, ARM), 0.0);
    CHECK(player.Get(id)->state == State::On);
}

TEST_CASE("frozen pose: stopped before the change is over, it fades out standing still")
{
    AnimationData data = Clocked(2, true), low = Plain(2, 0, 500, 1);
    data.tracks[ROOT].values = Plain(2, 8, 0).tracks[ROOT].values;
    data.textKeys = {{0, "start"}, {1.1f, "Hit"}};
    const auto binding = Made(data), below = Made(low);
    std::array<Pose, 5> now;
    now[ARM].place = {100, 0, 0};
    now[ARM].hasPlace = true;

    Player player;
    const Id under = player.Add(below), id = player.Add(binding);
    CHECK(player.Start(under));
    CHECK(player.ChangeFromPose(id, now.data(), now.size(), Over(1), 1));
    player.Step(10);
    player.Step(10.25);
    CHECK(Near(PlaceOf(player, ARM), 75.25));
    CHECK(player.Stop(id, 0.5));
    CHECK(Near(PlaceOf(player, ARM), 75.25)); // Nothing jumps, not now and not at the next step.
    player.Step(10.5);
    CHECK(Near(PlaceOf(player, ARM), 75.25));
    CHECK_EQ(TimeOf(player, id), 1.0);
    double before = PlaceOf(player, ARM);
    for (double clock = 10.55; clock < 10.74; clock += 0.05)
    {
        player.Step(clock);
        CHECK_EQ(TimeOf(player, id), 1.0);
        CHECK(PlaceOf(player, ARM) > before && PlaceOf(player, ARM) < 500);
        CHECK(KeysOf(player, id, *binding).empty());
        before = PlaceOf(player, ARM);
    }

    // It can be saved there, and stopped again without a jump.
    player.Step(10.75);
    const Playing saved = *player.Get(id);
    CHECK(saved.state == State::FadingOut && saved.standsAt == 1.0);
    CHECK(player.Set(id, saved));
    before = PlaceOf(player, ARM);
    CHECK(player.Stop(id, 1));
    CHECK(Near(PlaceOf(player, ARM), before));
    player.Step(10.8);
    CHECK(Near(PlaceOf(player, ARM), before));
    player.Step(11.7);
    CHECK(player.Get(id)->state == State::FadingOut);
    CHECK_EQ(TimeOf(player, id), 1.0);
    player.Step(11.85);
    CHECK(player.Get(id)->state == State::Off);
    CHECK(KeysOf(player, id, *binding).empty());
    CHECK_EQ(PlaceOf(player, ARM), 500.0);
    CHECK_EQ(player.Root().x, 0.0); // What stands still goes nowhere.

    // A later start is a start like any other.
    CHECK(player.Start(id));
    player.Step(12);
    player.Step(12.25);
    CHECK_EQ(PlaceOf(player, ARM), 0.25);

    // Stopped at once it is off, and started again it runs, also from where it stood.
    CHECK(player.ChangeFromPose(id, now.data(), now.size(), Over(1), 1));
    player.Step(13);
    player.Step(13.25);
    CHECK(player.Stop(id));
    player.Step(13.5);
    CHECK_EQ(PlaceOf(player, ARM), 500.0);
    StartSettings on;
    on.afresh = false;
    CHECK(player.Start(id, on));
    player.Step(14);
    player.Step(14.25);
    CHECK_EQ(PlaceOf(player, ARM), 1.25);
}

TEST_CASE("frozen pose: it goes along to other numbers of the bones")
{
    const auto binding = Made(Clocked(2, true));
    std::array<Pose, 5> now;
    now[ARM].place = {100, 0, 0};
    now[LEG].place = {50, 0, 0};
    now[ARM].hasPlace = now[LEG].hasPlace = true;
    Player player;
    const Id id = player.Add(binding);
    CHECK(player.ChangeFromPose(id, now.data(), now.size(), Over(1)));
    player.Step(1);
    player.Step(1.25);
    CHECK(player.Rebind(id, Bind(binding->animation, {{"Leg", "Hat", "Root", "Arm"}, {}})));
    CHECK(Near(PlaceOf(player, 0), 37.5));
    CHECK(!PoseOf(player, 1).hasPlace);
    CHECK(Near(PlaceOf(player, 3), 75));
    player.Step(1.5);
    CHECK(Near(PlaceOf(player, 3), 50));
}

TEST_CASE("player: a save in the middle of a change goes on as if nothing had happened")
{
    const auto walk = Feet(1, 100, {{0.2f, "m:R"}, {0.6f, "m:L"}});
    const auto run = Feet(0.8f, 300, {{0.3f, "m:R"}, {0.5f, "m:L"}});
    for (const bool matched : {false, true})
    {
        Player first;
        const Id a = first.Add(walk), b = first.Add(run);
        first.Start(a);
        first.Step(100);
        first.Step(100.7);
        CHECK(matched ? first.MatchedChange(a, b, Over(1)) : first.CrossFade(a, b, Over(1)));
        first.Step(100.8);
        first.Step(101.1);
        first.TakeRoot();

        Player second;
        for (const Id id : {a, b})
        {
            second.Add(id == a ? walk : run);
            CHECK(second.Set(id, *first.Get(id)));
        }
        second.Step(101.1);
        CHECK(Near(second.Root().x, 0, 1e-9));
        for (const double clock : {101.1, 101.2, 101.5, 101.8, 103.0})
        {
            first.Step(clock);
            second.Step(clock);
            CHECK(Near(first.Root().x, second.Root().x));
            for (const std::size_t bone : {ARM, LEG})
                CHECK(Near(PlaceOf(first, bone), PlaceOf(second, bone)));
            for (const Id id : {a, b})
            {
                CHECK(first.Get(id)->state == second.Get(id)->state);
                CHECK(KeysOf(first, id, *walk) == KeysOf(second, id, *walk));
            }
        }
    }
}

TEST_CASE("player: after loading, the first step may be a later one, also over the seam")
{
    AnimationData data = Plain(1, 100, 0);
    data.textKeys = {{0.1f, "Left"}, {0.95f, "Right"}};
    const auto binding = Made(data);
    Player first;
    const Id a = first.Add(binding);
    first.Start(a);
    first.Step(0);
    first.Step(3.9);
    Player second;
    const Id b = second.Add(binding);
    CHECK(second.Set(b, *first.Get(a)));
    second.Step(4.2);
    CHECK(Near(TimeOf(second, b), 0.2));
    CHECK(Near(second.Root().x, 30, 0.001));
    CHECK((KeysOf(second, b, *binding) == Texts{"Right", "Left"}));
}

TEST_CASE("player: the clock may be set back when the offsets go along")
{
    const auto one = Made(Clocked(7, true)), other = Made(Clocked(5, true));
    Player player;
    const Id a = player.Add(one), b = player.Add(other);
    player.Start(a);
    player.Step(1000);
    player.CrossFade(a, b, Over(1));
    player.Step(1001);
    player.Step(1001.5);
    const double before = PlaceOf(player, ARM);
    for (const Id id : {a, b})
        player.SetOffset(id, player.Get(id)->offset + 1000);
    player.Step(1.5);
    CHECK(Near(PlaceOf(player, ARM), before));
    player.Step(2);
    CHECK(player.Get(b)->state == State::On);
    CHECK(Near(TimeOf(player, b), 1));
}

TEST_CASE("player: when the clock is shifted, everything goes on as if it was not")
{
    const auto one = Made(Clocked(7, true)), other = Made(Clocked(5, true));
    std::array<Player, 2> players;
    for (std::size_t i = 0; i < 2; ++i)
    {
        Player& player = players[i];
        const Id a = player.Add(one), b = player.Add(other);
        player.Start(a);
        player.Step(1024);
        player.CrossFade(a, b, Over(1));
        player.Step(1025);
        player.Step(1025.25);
        player.ShiftClock(std::nan(""));
        const double shift = i == 1 ? -1024 : 0;
        player.ShiftClock(shift);
        player.Step(1025.5 + shift);
    }
    CHECK(Near(players[1].ShareOf(1, ARM), 0.5));
    CHECK_EQ(PlaceOf(players[0], ARM), PlaceOf(players[1], ARM));
    CHECK_EQ(TimeOf(players[1], 0), 1.5);
}

TEST_CASE("player: values other than bones are mixed in the same way")
{
    AnimationData one = Plain(1, 0, 0), other = Plain(1, 0, 0);
    Channel<float> number;
    number.fixed = 1.0f;
    one.tracks.push_back({number, {"face", "", "MORPHER", "", "Smile"}, 20});
    one.tracks.push_back({number, {"face", "", "Morpher", "", "Frown"}, 20});
    number.fixed = 3.0f;
    other.tracks.push_back({number, {"Face", "", "Morpher", "", "Smile"}, 20});
    Player player;
    const Id a = player.Add(Made(one)), b = player.Add(Made(other));
    std::array<Value, 3> values;
    player.Values(values.data(), values.size());
    CHECK(values[0].sort == Value::Sort::Nothing);
    player.Start(a);
    player.Start(b, Over(0, 3));
    player.Step(0);
    player.Values(values.data(), values.size());
    CHECK(values[0].sort == Value::Sort::Number);
    CHECK(Near(values[0].number, 2.5));
    CHECK(values[2].sort == Value::Sort::Nothing); // More than the layout has.
}

TEST_CASE("player: of yes and no the largest share wins, and one that misses nothing tells it once")
{
    AnimationData one = Plain(1, 0, 0), other = Plain(1, 0, 0);
    YesNoTrack track;
    track.keys = {{0, true}, {0.5f, false}, {0.6f, true}, {1, true}};
    track.missesNothing = true;
    one.tracks.push_back({track, LAYOUT.values[0], 20});
    track = YesNoTrack();
    track.fixed = false;
    other.tracks.push_back({track, LAYOUT.values[0], 20});
    Player player;
    const Id a = player.Add(Made(one)), b = player.Add(Made(other));
    player.Start(a);
    Value value;
    const auto ask = [&](double clock)
    {
        player.Step(clock);
        player.Values(&value, 1);
        return value.sort == Value::Sort::YesNo && value.yes;
    };
    CHECK(ask(0));
    CHECK(!ask(0.8)); // It is yes, but no came and went.
    CHECK(ask(0.9));
    CHECK(!ask(2.95)); // Twice round, and later than the last time.
    CHECK(ask(2.96));
    player.Start(b, Over(0, 2));
    CHECK(!ask(3));
    player.Start(b, Over(0, 0.5f));
    CHECK(ask(3.1));
}

TEST_CASE("player: a binding for other bones, and an animation that goes away")
{
    AnimationData data = Plain(1, 0, 5);
    data.tracks.push_back({data.tracks.back().values, {"Bow", "", "", "", ""}, 20});
    data.tracks.push_back({PoseTrack(), {"Arm", "", "", "", ""}, 20}); // Of two for one bone the first counts.
    const auto binding = Made(data);
    CHECK_EQ(binding->trackOfBone[ARM], 1);
    CHECK_EQ(binding->trackOfBone[TAIL], -1);
    Player player;
    const Id a = player.Add(binding);
    player.Start(a);
    player.Step(0);
    Layout withBow = LAYOUT;
    withBow.bones[TAIL] = "BOW";
    CHECK(!PoseOf(player, TAIL).hasPlace);
    CHECK(player.Rebind(a, Bind(binding->animation, withBow)));
    CHECK_EQ(PlaceOf(player, TAIL), 5.0);
    CHECK(!player.Rebind(a, Made(data))); // Another animation, although it looks the same.
    CHECK(!Bind(nullptr, LAYOUT));

    player.Remove(a);
    CHECK(!player.Get(a));
    CHECK(!PoseOf(player, ARM).hasPlace);
    const Id again = player.Add(binding);
    CHECK_EQ(again, a);
    CHECK(player.Get(a)->state == State::Off);
}

TEST_CASE("player: the length of a change by its text keys")
{
    AnimationData data = Plain(1, 0, 0);
    const auto plain = Made(data);
    data.textKeys = {{0, "start"}, {0, "Blend: 9"}};
    const auto nine = Made(data);
    data.textKeys = {{0, "blend:15 "}};
    const auto fifteen = Made(data);
    data.textKeys = {{0, "Blend: x"}, {0, "Blend: " + std::string(400, '9')}, {0, "blend:"}};
    const auto wild = Made(data);
    CHECK(Near(ChangeLength(*plain->animation, *plain->animation), 0.1));
    CHECK(Near(ChangeLength(*plain->animation, *nine->animation), 0.3));
    CHECK(Near(ChangeLength(*fifteen->animation, *nine->animation), 0.5));
    CHECK(ChangeLength(*wild->animation, *nine->animation) <= 100);
}

TEST_CASE("player: the same play at 30, 60 and 144 steps a second")
{
    struct Seen
    {
        std::vector<double> places;
        std::vector<double> root;
        Texts keys;
    };
    const auto walk = Feet(1, 100, {{0, "start"}, {0.2f, "m:R"}, {0.6f, "m:L"}, {1, "end"}});
    const auto run = Feet(0.8f, 300, {{0.3f, "m:R"}, {0.5f, "m:L"}, {0.77f, "x"}});
    const auto hit = Made(Clocked(0.7f, false));
    const auto play = [&](double rate)
    {
        Seen seen;
        Player player;
        const Id a = player.Add(walk), b = player.Add(run), c = player.Add(hit);
        double clock = 0;
        const auto to = [&](double end)
        {
            // A step at the same moment after what was asked, so that it starts there at every rate.
            const int steps = static_cast<int>(std::ceil((end - clock) * rate - 1e-6));
            const double begin = clock;
            for (int i = 0; i <= steps; ++i)
            {
                clock = i == steps ? end : begin + i / rate;
                player.Step(clock);
                for (const Id id : {a, b})
                    for (const std::string& key : KeysOf(player, id, id == a ? *walk : *run))
                        seen.keys.push_back(std::to_string(id) + key);
            }
            for (const std::size_t bone : {ARM, LEG})
                seen.places.push_back(PlaceOf(player, bone));
            seen.root.push_back(player.Root().x);
        };
        player.Start(a);
        to(1.13);
        player.MatchedChange(a, b, Over(0.4));
        to(1.3);
        player.Start(c, Over(0.2));
        to(1.4);
        to(1.75);
        player.Stop(c, 0.2);
        player.CrossFade(b, a, Over(0.3));
        to(1.9);
        std::array<Pose, 5> now;
        player.Poses(now.data(), now.size());
        player.Stop(a);
        player.Stop(b);
        player.ChangeFromPose(b, now.data(), now.size(), Over(0.25));
        to(2.1);
        to(4);
        std::sort(seen.keys.begin(), seen.keys.end());
        return seen;
    };
    const Seen fine = play(3000);
    CHECK(fine.keys.size() > 10);
    CHECK(fine.root.back() > 300);
    for (const double rate : {30.0, 60.0, 144.0, 7.0})
    {
        const Seen seen = play(rate);
        CHECK(seen.keys == fine.keys);
        for (std::size_t i = 0; i < fine.places.size(); ++i)
            CHECK(Near(seen.places[i], fine.places[i], 1e-5));
        for (std::size_t i = 0; i < fine.root.size(); ++i)
            CHECK(Near(seen.root[i], fine.root[i], rate < 30 ? 2 : 0.1));
    }
}

TEST_CASE("player: numbers that make no sense are refused, and change nothing")
{
    const auto binding = Made(Clocked(2, true));
    Player player;
    CHECK_EQ(player.Add(nullptr), NOBODY);
    const Id id = player.Add(binding);
    player.Start(id);
    player.Step(0);
    player.Step(1);
    for (const float bad : {-1.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
    {
        CHECK(!player.Start(id, Over(bad)));
        CHECK(!player.Start(id, Over(0, bad)));
        CHECK(!player.Stop(id, bad));
        CHECK(!player.ChangeFromPose(id, nullptr, 0, Over(bad)));
        Playing playing = *player.Get(id);
        playing.weight = bad;
        CHECK(!player.Set(id, playing));
        playing = *player.Get(id);
        playing.from = bad;
        CHECK(!player.Set(id, playing));
        playing = *player.Get(id);
        playing.length = bad;
        CHECK(!player.Set(id, playing));
    }
    CHECK(!player.SetOffset(id, std::nan("")));
    CHECK(!player.ChangeFromPose(id, nullptr, 3, Over(1)));
    CHECK(!player.Start(id + 1));
    CHECK(!player.Stop(NOBODY));
    CHECK(!player.CrossFade(id, id, Over(1)));
    CHECK(!player.Set(id + 1, {}));
    Playing wrong = *player.Get(id);
    wrong.state = static_cast<State>(77);
    CHECK(!player.Set(id, wrong));
    player.Step(std::nan(""));
    CHECK_EQ(TimeOf(player, id), 1.0);
    CHECK(player.Get(id)->state == State::On);

    for (std::size_t i = 1; i < Player::MOST; ++i)
        CHECK(player.Add(binding) != NOBODY);
    CHECK_EQ(player.Add(binding), NOBODY);
}

TEST_CASE("player: damaged animations are refused")
{
    constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();
    std::string error;
    AnimationData data = Plain(1, 0, 0);
    data.end = -1;
    CHECK(!Animation::Make(data, error));
    data.end = NOT_A_NUMBER;
    CHECK(!Animation::Make(data, error));
    data.end = 1;
    for (const float bad : {0.0f, -1.0f, NOT_A_NUMBER})
    {
        data.speed = bad;
        CHECK(!Animation::Make(data, error));
    }
    data.speed = 1;
    data.textKeys = {{NOT_A_NUMBER, "Hit"}};
    CHECK(!Animation::Make(data, error));
    // A key outside the animation is brought to its end, or it would never be told.
    data.textKeys = {{5, "Hit"}, {-5, "start\r\n\r\n"}};
    const std::optional<Animation> made = Animation::Make(data, error);
    REQUIRE(made.has_value());
    CHECK_EQ(made->TextKeys().size(), std::size_t{2});
    CHECK_EQ(made->TextKeys()[1].time, 1.0f);
}

TEST_CASE("player: many characters at once on several threads")
{
    const auto walk = Feet(1, 100, {{0.2f, "m:R"}, {0.6f, "m:L"}});
    const auto run = Feet(0.8f, 300, {{0.3f, "m:R"}, {0.5f, "m:L"}});
    std::array<double, 4> ways{};
    std::vector<std::thread> threads;
    for (double& way : ways)
        threads.emplace_back(
            [&walk, &run, &way]
            {
                Player player;
                const Id a = player.Add(walk), b = player.Add(run);
                player.Start(a);
                for (int i = 0; i < 2000; ++i)
                {
                    if (i == 700)
                        player.MatchedChange(a, b, Over(0.5));
                    player.Step(i / 60.0);
                    way += PlaceOf(player, LEG);
                }
                way += player.Root().x;
            });
    for (std::thread& thread : threads)
        thread.join();
    for (const double way : ways)
        CHECK_EQ(way, ways[0]);
    CHECK(ways[0] > 1000);
}
