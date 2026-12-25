// Softer changes between movements, on made-up ones: chapter 11 of animation/BEHAVIOUR.md. The numbers in the names of
// the tests are those of 11.6.
#include "Check.h"
#include "septim/animation/Player.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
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
constexpr double PI = 3.14159265358979323846, DEGREES = 180 / PI;
constexpr std::size_t BONES = 6;
enum : std::size_t
{
    ROOT,
    BODY,
    ARM,
    HAND,
    LEG,
    TAIL,
};
const Layout LAYOUT{{"Root", "Root NonAccum", "Arm", "Hand", "Leg", "Tail"}, {{"Face", "", "Morpher", "", "Smile"}}};

using Bones = std::array<Pose, BONES>;

// A movement of `length` seconds in which every bone that it moves swings smoothly round a middle of its own.
struct Movement
{
    float length = 1;
    bool loops = true;
    double middle = 0, swing = 20, rounds = 1; // In degrees, and how often it swings in the whole length.
    std::vector<std::size_t> bones{ROOT, BODY, ARM, HAND, LEG};
    std::uint8_t priority = 20;
    float way = 0;
    std::vector<TextKey> keys;
};

std::shared_ptr<const Binding> Made(const Movement& m, const Layout& layout = LAYOUT)
{
    AnimationData data;
    data.name = "swing";
    data.end = m.length;
    data.loops = m.loops;
    data.root = "Root";
    data.textKeys = m.keys;
    const int count = std::max(static_cast<int>(m.length * 60), 2);
    for (const std::size_t bone : m.bones)
    {
        PoseTrack track;
        Channel<Turn> turns;
        if (bone == ROOT)
        {
            track.place.keys.resize(2);
            track.place.keys[1].time = m.length;
            track.place.keys[1].value = {0, m.way, 0};
        }
        else
        {
            const double axis = static_cast<double>(bone), phase = 0.7 * axis;
            for (int i = 0; i <= count; ++i)
            {
                const double share = static_cast<double>(i) / count;
                const double wave = std::sin(2 * PI * m.rounds * share + phase);
                const double half = (m.middle + m.swing * wave) / DEGREES / 2;
                Key<Turn> turn;
                turn.time = static_cast<float>(m.length * share);
                turn.value = {static_cast<float>(std::cos(half)), static_cast<float>(std::sin(half) * std::cos(axis)),
                              static_cast<float>(std::sin(half) * std::sin(axis)), 0};
                turns.keys.push_back(turn);
                Key<Vec3> place;
                place.time = turn.time;
                place.value = {static_cast<float>(axis * 10), static_cast<float>(m.middle / 20 + wave), 0};
                track.place.keys.push_back(place);
            }
            track.turn = turns;
            track.size.fixed = 1.0f;
        }
        data.tracks.push_back({track, {LAYOUT.bones[bone], "", "", "", ""}, m.priority});
    }
    Channel<float> smile;
    smile.keys.resize(2);
    smile.keys[1].time = m.length;
    smile.keys[1].value = static_cast<float>(m.middle);
    data.tracks.push_back({smile, LAYOUT.values[0], m.priority});
    std::string error;
    std::optional<Animation> made = Animation::Make(data, error);
    CHECK_EQ(error, "");
    if (!made)
        return nullptr;
    return Bind(std::make_shared<const Animation>(std::move(*made)), layout);
}

StartSettings Over(double length, bool afresh = true)
{
    StartSettings settings;
    settings.length = length;
    settings.afresh = afresh;
    return settings;
}

Bones Aims(const Player& player)
{
    Bones bones;
    player.Poses(bones.data(), bones.size());
    return bones;
}
Bones Shown(Player& player)
{
    Bones bones;
    player.ShownPoses(bones.data(), bones.size());
    return bones;
}

using Vector = std::array<double, 3>;
double Length(const Vector& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// The way from a to b, in degrees round an axis.
Vector Turned(const Turn& a, const Turn& b)
{
    double w = static_cast<double>(b.w) * a.w + static_cast<double>(b.x) * a.x + static_cast<double>(b.y) * a.y +
               static_cast<double>(b.z) * a.z;
    Vector v{-static_cast<double>(b.w) * a.x + b.x * a.w - b.y * a.z + b.z * a.y,
             -static_cast<double>(b.w) * a.y + b.x * a.z + b.y * a.w - b.z * a.x,
             -static_cast<double>(b.w) * a.z - b.x * a.y + b.y * a.x + b.z * a.w};
    const double sign = w < 0 ? -1 : 1, sine = Length(v);
    const double scale = sine > 1e-12 ? 2 * std::atan2(sine, w * sign) / sine * DEGREES * sign : 0;
    for (double& part : v)
        part *= scale;
    return v;
}
double Apart(const Pose& a, const Pose& b) { return Length(Turned(a.turn, b.turn)); }

template <typename V> bool SameBits(const V& a, const V& b) { return std::memcmp(&a, &b, sizeof(V)) == 0; }
bool Same(const Pose& a, const Pose& b)
{
    return SameBits(a.place, b.place) && SameBits(a.turn, b.turn) && SameBits(a.size, b.size) &&
           a.hasPlace == b.hasPlace && a.hasTurn == b.hasTurn && a.hasSize == b.hasSize;
}
bool Same(const Bones& a, const Bones& b)
{
    return std::equal(a.begin(), a.end(), b.begin(), [](const Pose& x, const Pose& y) { return Same(x, y); });
}
bool Same(const Playing& a, const Playing& b)
{
    return a.state == b.state && a.weight == b.weight && a.priority == b.priority && a.offset == b.offset &&
           a.time == b.time && a.afresh == b.afresh && a.fromOffset == b.fromOffset && a.length == b.length &&
           a.passed == b.passed && a.counting == b.counting && a.from == b.from && a.standsAt == b.standsAt &&
           a.follows == b.follows && a.marksAhead == b.marksAhead;
}

// The largest change of the speed of any bone between two steps, in degrees a second.
class Jolts
{
public:
    void Step(const Bones& bones, double passed)
    {
        for (std::size_t i = 0; i < BONES && m_steps > 0; ++i)
        {
            Vector speed = Turned(m_before[i].turn, bones[i].turn);
            for (double& part : speed)
                part /= passed;
            const Vector& old = m_speeds[i];
            if (m_steps > 1)
                m_largest = std::max(m_largest, Length({speed[0] - old[0], speed[1] - old[1], speed[2] - old[2]}));
            m_speeds[i] = speed;
        }
        m_before = bones;
        ++m_steps;
    }
    double Largest() const { return m_largest; }

private:
    Bones m_before;
    std::array<Vector, BONES> m_speeds{};
    int m_steps = 0;
    double m_largest = 0;
};

const std::vector<TextKey> FEET{{0.1f, "m:R"}, {0.6f, "m:L"}};

// Six movements as a game has them: standing, walking, running, a blow of the arms, a block, and one of the whole body.
std::vector<std::shared_ptr<const Binding>> Movements()
{
    std::vector<TextKey> runs = FEET;
    runs.push_back({0.7f, "Sound: step"});
    return {Made({2, true, 0, 2, 1, {ROOT, BODY, ARM, HAND, LEG}, 20, 0, {}}),
            Made({1, true, 15, 25, 1, {ROOT, BODY, ARM, HAND, LEG}, 20, 120, FEET}),
            Made({0.8f, true, 30, 45, 1, {ROOT, BODY, ARM, HAND, LEG}, 20, 300, runs}),
            Made({0.9f, false, 60, 50, 1, {ARM, HAND}, 40, 0, {{0.35f, "Hit"}, {0.5f, "a: next"}}}),
            Made({0.6f, false, -50, 5, 1, {ARM, HAND}, 40, 0, {{0.1f, "Blend: 6"}}}),
            Made({0.7f, false, 80, 30, 1, {ROOT, BODY, ARM, HAND, LEG, TAIL}, 60, 40, {{0.033f, "Hit"}}})};
}

// Does one of the things a game does to a player. The same dice do the same thing.
void DoSomething(Player& player, std::mt19937& dice, const Bones& now)
{
    const auto below = [&dice](unsigned count) { return static_cast<unsigned>(dice() % count); };
    constexpr std::array<double, 5> LENGTHS{0, 0.05, 0.1, 0.2, 0.5};
    const Id a = below(6), b = below(6);
    const StartSettings settings = Over(LENGTHS[below(5)], below(4) > 0);
    switch (below(8))
    {
    case 0:
        player.Start(a, settings);
        break;
    case 1:
        player.Stop(a, settings.length);
        break;
    case 2:
    case 3:
        player.CrossFade(a, b, settings);
        break;
    case 4:
        player.MatchedChange(1, 2, settings);
        break;
    case 5:
        player.MatchedChange(2, 1, settings);
        break;
    case 6:
        player.ChangeFromPose(a, now.data(), now.size(), settings);
        break;
    default:
        if (const std::optional<Playing> playing = player.Get(a))
            player.SetOffset(a, playing->offset + 0.01 * below(5));
        break;
    }
}
} // namespace

TEST_CASE("soft: off unless asked for, and only for a factor that makes sense")
{
    Player player;
    CHECK_EQ(player.SoftChanges(), 0.0);
    CHECK(player.SetSoftChanges(Player::SOFTER));
    for (const double bad : {-1.0, 0.5, 3.1, std::nan(""), std::numeric_limits<double>::infinity()})
    {
        CHECK(!player.SetSoftChanges(bad));
        CHECK_EQ(player.SoftChanges(), 1.5);
    }
    CHECK(player.SetSoftChanges(1));
    CHECK(player.SetSoftChanges(3));
    CHECK(player.SetSoftChanges(0));
    CHECK_EQ(player.SoftChanges(), 0.0);
}

TEST_CASE("soft (1 and 2): off, both poses are the same; on, everything but the pose is as it was")
{
    const auto movements = Movements();
    bool offSame = true, onSame = true;
    int apart = 0, keysSeen = 0;
    for (unsigned round = 0; round < 300; ++round)
    {
        Player off, on;
        for (const auto& movement : movements)
        {
            off.Add(movement);
            on.Add(movement);
        }
        on.SetSoftChanges(1 + round % 3);
        std::mt19937 dice(round);
        off.Start(0);
        on.Start(0);
        double clock = 0;
        for (int step = 0; step < 200; ++step)
        {
            if (dice() % 12 == 0)
            {
                // The pose that is given goes to both, or the answer would not be about the same thing.
                const Bones now = Aims(off);
                std::mt19937 same = dice;
                DoSomething(off, dice, now);
                DoSomething(on, same, now);
            }
            if (dice() % 97 == 0)
            {
                clock -= 1000;
                off.ShiftClock(-1000);
                on.ShiftClock(-1000);
            }
            clock += dice() % 5 == 0 ? 0.05 : 1.0 / 60;
            off.Step(clock);
            on.Step(clock);
            offSame = offSame && Same(Aims(off), Shown(off));
            if (dice() % 10 > 0)
                apart += Same(Aims(on), Shown(on)) ? 0 : 1;
            for (Id id = 0; id < movements.size(); ++id)
            {
                onSame = onSame && Same(*off.Get(id), *on.Get(id));
                std::array<std::uint32_t, 8> a{}, b{};
                const std::size_t count = off.Passed(id, a.data(), a.size());
                onSame = onSame && count == on.Passed(id, b.data(), b.size()) && a == b;
                keysSeen += static_cast<int>(count);
                for (std::size_t bone = 0; bone < BONES; ++bone)
                    onSame = onSame && off.ShareOf(id, bone) == on.ShareOf(id, bone);
            }
            const RootMotion one = off.Root(), other = on.Root();
            onSame =
                onSame && one.x == other.x && one.y == other.y && one.z == other.z && SameBits(one.turn, other.turn);
            Value a, b;
            off.Values(&a, 1);
            on.Values(&b, 1);
            onSame = onSame && a.sort == b.sort && a.number == b.number;
        }
    }
    CHECK(offSame);
    CHECK(onSame);
    CHECK(apart > 5000);
    CHECK(keysSeen > 1000);
}

TEST_CASE("soft (3): no change jolts more than it does now or than the movements themselves")
{
    const auto movements = Movements();
    int better = 0, changes = 0;
    for (Id from = 0; from < 3; ++from)
        for (Id to = 0; to < 6; ++to)
            for (int phase = 0; phase < 8 && from != to; ++phase)
            {
                std::array<Jolts, 3> jolts;
                std::array<Player, 2> players;
                for (Player& player : players)
                    for (const auto& movement : movements)
                        player.Add(movement);
                players[1].SetSoftChanges(Player::SOFTER);
                for (int step = 0; step < 130; ++step)
                {
                    const int changesAt = 40 + phase * 5;
                    for (std::size_t i = 0; i < 2; ++i)
                    {
                        Player& player = players[i];
                        if (step == 0)
                            player.Start(from);
                        if (step == changesAt && to < 3 && from > 0 && to > 0)
                            CHECK(player.MatchedChange(from, to, Over(0.1)));
                        else if (step == changesAt && to < 3)
                            CHECK(player.CrossFade(from, to, Over(0.1)));
                        else if (step == changesAt)
                            CHECK(player.Start(to, Over(0.1)));
                        player.Step(step / 60.0);
                        jolts[i].Step(Shown(player), 1 / 60.0);
                    }
                    if (step == changesAt)
                        jolts[2] = Jolts(); // A jump, and that is not of the movement itself.
                    jolts[2].Step(Aims(players[1]), 1 / 60.0);
                }
                const double now = jolts[0].Largest(), softer = jolts[1].Largest(), alone = jolts[2].Largest();
                CHECK(softer <= 1.05 * std::max(now, alone));
                better += softer < 0.7 * now ? 1 : 0;
                ++changes;
            }
    CHECK(better * 2 > changes);
}

TEST_CASE("soft: it begins where the bone was, at the speed it had, and is gone after 1.5 times the change")
{
    const auto movements = Movements();
    Player player;
    const Id walk = player.Add(movements[1]), run = player.Add(movements[2]);
    player.SetSoftChanges(1.5);
    player.Start(walk);
    Bones before, last;
    for (int i = 0; i <= 30; ++i)
    {
        player.Step(i / 60.0);
        before = last;
        last = Shown(player);
        CHECK(Same(last, Aims(player)));
    }
    player.CrossFade(walk, run, Over(0.2));
    player.Step(0.5); // The same moment again, so that it begins here.
    const Bones begins = Shown(player);
    CHECK(Apart(begins[ARM], last[ARM]) < 0.001);
    CHECK(Apart(begins[ARM], Aims(player)[ARM]) > 10);
    player.Step(0.5 + 1 / 60.0);
    const Bones next = Shown(player);
    for (const std::size_t bone : {BODY, ARM, HAND, LEG})
    {
        const Vector was = Turned(before[bone].turn, last[bone].turn), is = Turned(last[bone].turn, next[bone].turn);
        CHECK(Length({was[0] - is[0], was[1] - is[1], was[2] - is[2]}) < 0.8);
    }
    for (const double clock : {0.6, 0.7, 0.79})
    {
        player.Step(clock);
        CHECK(!Same(Shown(player), Aims(player)));
    }
    CHECK(Apart(Shown(player)[ARM], Aims(player)[ARM]) < 0.1);
    player.Step(0.8001);
    CHECK(Same(Shown(player), Aims(player))); // To the last digit.
}

TEST_CASE("soft: a blow with the arms does nothing to the legs")
{
    const auto movements = Movements();
    Player player;
    const Id walk = player.Add(movements[1]), blow = player.Add(movements[3]);
    player.SetSoftChanges(2);
    player.Start(walk);
    int armsApart = 0;
    for (int i = 0; i < 120; ++i)
    {
        if (i == 20)
            player.Start(blow, Over(0.1));
        if (i == 60)
            player.Stop(blow, 0.1);
        player.Step(i / 60.0);
        const Bones shown = Shown(player), aims = Aims(player);
        CHECK(Same(shown[LEG], aims[LEG]));
        CHECK(Same(shown[BODY], aims[BODY]));
        armsApart += Same(shown[ARM], aims[ARM]) ? 0 : 1;
    }
    CHECK(armsApart > 20);
    CHECK(armsApart < 30);
}

TEST_CASE("soft (4): at a Hit nothing is left of the change, also when the blow goes faster or waits at its begin")
{
    const auto movements = Movements();
    int hits = 0;
    for (const double factor : {1.0, 1.5, 3.0})
        for (const Id blow : {Id{3}, Id{5}})
            for (const double faster : {0.0, 0.6, 2.0})
                for (const bool frozen : {false, true})
                    for (const double rate : {30.0, 60.0, 144.0})
                    {
                        Player player;
                        for (const auto& movement : movements)
                            player.Add(movement);
                        player.SetSoftChanges(factor);
                        player.Start(1);
                        Bones shown;
                        for (int i = 0; i < 2 * static_cast<int>(rate); ++i)
                        {
                            const int starts = static_cast<int>(rate) / 2;
                            if (i == starts && frozen)
                                player.ChangeFromPose(blow, shown.data(), shown.size(), Over(0.25));
                            else if (i == starts)
                                player.Start(blow, Over(0.25));
                            if (i > starts && !player.Get(blow)->standsAt)
                                player.SetOffset(blow, player.Get(blow)->offset + faster / rate);
                            player.Step(i / rate);
                            const Bones aims = Aims(player);
                            shown = Shown(player);
                            std::array<std::uint32_t, 4> keys{};
                            const std::size_t count = player.Passed(blow, keys.data(), keys.size());
                            for (std::size_t key = 0; key < count; ++key)
                                if (movements[blow]->animation->TextKeys()[keys[key]].text == "Hit")
                                {
                                    CHECK(Same(shown[ARM], aims[ARM]));
                                    CHECK(Same(shown[HAND], aims[HAND]));
                                    ++hits;
                                }
                        }
                    }
    CHECK_EQ(hits, 3 * 2 * 3 * 2 * 3);
}

TEST_CASE("soft (5): 30, 60 and 144 steps a second show the same, also when changes cut each other off")
{
    const auto movements = Movements();
    // What is shown at every sixth of a second, where all of them have a step.
    const auto play = [&](int rate)
    {
        std::vector<Bones> seen;
        Player player;
        for (const auto& movement : movements)
            player.Add(movement);
        player.SetSoftChanges(Player::SOFTER);
        player.Start(1);
        for (int i = 0; i <= rate * 4; ++i)
        {
            const double clock = static_cast<double>(i) / rate;
            player.Step(clock);
            Shown(player);
            if (i % (rate / 6) != 0)
                continue;
            switch (i / (rate / 6))
            {
            case 3:
                player.MatchedChange(1, 2, Over(0.4));
                break;
            case 5:
                player.Start(3, Over(0.3));
                break;
            case 6: // In the middle of both.
                player.CrossFade(2, 0, Over(0.4));
                break;
            case 9:
                player.CrossFade(3, 4, Over(0.3));
                break;
            case 11:
                player.Stop(4, 0.3);
                break;
            case 12:
                player.ChangeFromPose(5, seen.back().data(), BONES, Over(0.3));
                break;
            case 17:
                player.Stop(5, 0.3);
                break;
            default:
                break;
            }
            player.Step(clock); // So that it begins at this moment at each rate.
            seen.push_back(Shown(player));
        }
        return seen;
    };
    const std::vector<Bones> fine = play(960);
    double most = 0;
    for (const int rate : {30, 60, 144})
    {
        const std::vector<Bones> seen = play(rate);
        REQUIRE(seen.size() == fine.size());
        for (std::size_t i = 0; i < seen.size(); ++i)
            for (std::size_t bone = 0; bone < BONES; ++bone)
                most = std::max(most, Apart(seen[i][bone], fine[i][bone]));
    }
    CHECK(most < 0.1);
}

TEST_CASE("soft: a new change goes on from what was shown, with what was left")
{
    const auto movements = Movements();
    Player player;
    for (const auto& movement : movements)
        player.Add(movement);
    player.SetSoftChanges(3);
    player.Start(0);
    Bones last;
    std::mt19937 dice(5);
    double most = 0;
    for (int i = 0; i < 3000; ++i)
    {
        if (i > 0 && dice() % 4 == 0)
            player.CrossFade(static_cast<Id>(dice() % 3), static_cast<Id>(dice() % 3), Over(0.1));
        player.Step(i / 240.0);
        const Bones shown = Shown(player);
        for (const std::size_t bone : {BODY, ARM, HAND, LEG})
            most = i > 0 && shown[bone].hasTurn ? std::max(most, Apart(shown[bone], last[bone])) : most;
        last = shown;
    }
    CHECK(most * 240 < 1500); // The movements by themselves go up to 350 degrees a second.
}

TEST_CASE("soft: what is left grows at most 15 degrees and 5 units")
{
    const auto fast = Made({0.5f, true, 0, 170, 2, {ROOT, BODY, ARM, HAND, LEG}, 20, 0, {}}),
               still = Made({1, true, 0, 0, 1, {ROOT, BODY, ARM, HAND, LEG}, 20, 0, {}});
    double grown = 0;
    for (int phase = 0; phase < 30; ++phase)
    {
        Player player;
        const Id a = player.Add(fast), b = player.Add(still);
        player.SetSoftChanges(3);
        player.Start(a);
        Bones last;
        for (int i = 0; i <= 10 + phase; ++i)
        {
            player.Step(i / 60.0);
            last = Shown(player);
        }
        player.CrossFade(a, b, Over(0.3));
        for (int i = 11 + phase; i < 80 + phase; ++i)
        {
            player.Step(i / 60.0);
            const Bones shown = Shown(player), aims = Aims(player);
            for (const std::size_t bone : {BODY, ARM, HAND, LEG})
            {
                const double begins = Apart(last[bone], aims[bone]);
                grown = begins < 150 ? std::max(grown, Apart(shown[bone], aims[bone]) - begins) : grown;
            }
        }
    }
    CHECK(grown < 15.05);
    CHECK(grown > 14);
}

TEST_CASE("soft: at once when nobody saw it, over no time, and after a save")
{
    const auto movements = Movements();
    const auto begin = [&](Player& player)
    {
        for (const auto& movement : movements)
            player.Add(movement);
        player.SetSoftChanges(1.5);
        player.Start(0);
        player.Step(0);
        Shown(player);
        player.Step(0.05);
        Shown(player);
    };
    {
        Player player; // Never shown.
        for (const auto& movement : movements)
            player.Add(movement);
        player.SetSoftChanges(1.5);
        player.Start(0);
        player.Step(0);
        player.CrossFade(0, 2, Over(0.1));
        player.Step(0.01);
        CHECK(Same(Shown(player), Aims(player)));
    }
    {
        Player player; // Out of view, before the change and in the middle of one.
        begin(player);
        player.CrossFade(0, 2, Over(0.4));
        player.Step(0.1);
        CHECK(!Same(Shown(player), Aims(player)));
        player.Step(0.15);
        player.Step(0.21);
        CHECK(Same(Shown(player), Aims(player)));
        player.Step(0.3);
        player.CrossFade(2, 0, Over(0.4));
        player.Step(0.35);
        CHECK(Same(Shown(player), Aims(player)));
    }
    {
        Player player; // Over no time.
        begin(player);
        player.CrossFade(0, 2, Over(0));
        player.Step(0.06);
        CHECK(Same(Shown(player), Aims(player)));
    }
    {
        Player player; // A save.
        begin(player);
        player.CrossFade(0, 2, Over(0.1));
        player.Step(0.06);
        CHECK(!Same(Shown(player), Aims(player)));
        Playing playing = *player.Get(2);
        playing.time = 0.5;
        CHECK(player.Set(2, playing));
        player.Step(0.07);
        CHECK(Same(Shown(player), Aims(player)));
        // One that is on its way out has no say in where the bones go.
        player.CrossFade(2, 0, Over(0.1));
        playing = *player.Get(2);
        playing.from = 1;
        player.Set(2, playing);
        player.Step(0.08);
        CHECK(!Same(Shown(player), Aims(player)));
    }
}

TEST_CASE("soft: with other equipment a new bone is there at once, and the others go on under their new numbers")
{
    const auto still = Made({1, true, 0, 0, 1, {ROOT, BODY, ARM, HAND, LEG, TAIL}, 20, 0, {}}),
               other = Made({1, true, 60, 0, 1, {ROOT, BODY, ARM, HAND, LEG, TAIL}, 20, 0, {}});
    const Layout small{{"Root", "Root NonAccum", "Arm", "Hand", "Leg"}, {}};
    const Layout moved{{"Tail", "Leg", "Hand", "Arm", "Root NonAccum", "Root"}, {}};
    for (const Layout& after : {LAYOUT, moved})
    {
        Player player;
        const Id a = player.Add(Bind(still->animation, small)), b = player.Add(Bind(other->animation, small));
        player.SetSoftChanges(1.5);
        player.Start(a);
        player.Step(0);
        Shown(player);
        player.CrossFade(a, b, Over(0.4));
        player.Step(0.05);
        Shown(player);
        player.Step(0.1);
        const double left = Apart(Shown(player)[ARM], Aims(player)[ARM]);
        CHECK(left > 30);
        CHECK(player.Rebind(a, Bind(still->animation, after)));
        CHECK(player.Rebind(b, Bind(other->animation, after)));
        player.Step(0.1);
        const Bones shown = Shown(player), aims = Aims(player);
        const std::size_t arm = after.bones[2] == "Arm" ? 2 : 3, tail = after.bones[0] == "Tail" ? 0 : 5;
        CHECK(std::fabs(Apart(shown[arm], aims[arm]) - left) < 0.001);
        CHECK(Same(shown[tail], aims[tail]));
        CHECK(aims[tail].hasTurn);
    }
}

TEST_CASE("soft: no time passes when the clock stands still or is set, and asking twice changes nothing")
{
    const auto movements = Movements();
    std::array<Player, 2> players;
    for (Player& player : players)
    {
        for (const auto& movement : movements)
            player.Add(movement);
        player.SetSoftChanges(1.5);
        player.Start(0);
        player.Step(0);
        Shown(player);
        player.CrossFade(0, 2, Over(0.2));
        player.Step(0.05);
        Shown(player);
    }
    double shifted = 0;
    for (int i = 0; i < 20; ++i)
    {
        const double clock = 0.05 + i * 0.015625;
        players[0].Step(clock);
        const Bones plain = Shown(players[0]);
        players[1].Step(clock + shifted);
        const Bones once = Shown(players[1]);
        CHECK(Same(once, Shown(players[1])));
        players[1].Step(clock + shifted);
        CHECK(Same(once, Shown(players[1])));
        players[1].ShiftClock(-64);
        shifted -= 64;
        for (std::size_t bone = 1; bone < BONES; ++bone)
            CHECK(Apart(once[bone], plain[bone]) < 0.001);
    }
}

TEST_CASE("soft: between a start and its first step a bone stays, and one that nobody moves stays as well")
{
    const auto movements = Movements();
    Player player;
    for (const auto& movement : movements)
        player.Add(movement);
    player.SetSoftChanges(1.5);
    player.Start(1);
    player.Step(0);
    Shown(player);
    player.Step(0.02);
    const Bones last = Shown(player);
    player.Start(3, Over(0.1));
    const Bones between = Shown(player);
    CHECK(Same(between[ARM], last[ARM]));
    CHECK(Same(between[LEG], last[LEG]));
    player.Step(0.04);
    CHECK(Apart(Shown(player)[ARM], last[ARM]) < 5);
    CHECK(Apart(Aims(player)[ARM], last[ARM]) > 20);

    // Only the arms have anything that moves them, and then nothing has.
    player.Stop(1);
    player.Step(0.05);
    Shown(player);
    player.Stop(3, 0);
    player.Step(0.06);
    CHECK(!Shown(player)[ARM].hasTurn);
}

TEST_CASE("soft: a bone that only the old movement had comes to rest where it was, and does not halt")
{
    const auto fast = Made({2, true, 0, 60, 1, {ROOT, BODY, ARM, HAND, LEG}, 20, 0, {}}),
               legs = Made({1, true, 0, 5, 1, {ROOT, BODY, LEG}, 20, 0, {}}),
               other = Made({1, true, 40, 5, 1, {ROOT, BODY, ARM, HAND, LEG}, 20, 0, {}});
    std::vector<double> farthest;
    for (const int rate : {30, 60, 144})
    {
        Player player;
        const Id a = player.Add(fast), b = player.Add(legs), c = player.Add(other);
        player.SetSoftChanges(1.5);
        player.Start(a);
        Bones before, last;
        const int stops = rate * 3 / 2; // There the arm goes fast.
        for (int i = 0; i <= stops; ++i)
        {
            player.Step(static_cast<double>(i) / rate);
            before = last;
            last = Shown(player);
        }
        const Pose begins = last[ARM];
        Vector speed = Turned(before[ARM].turn, last[ARM].turn);
        CHECK(Length(speed) * rate > 150);
        player.CrossFade(a, b, Over(0.2));
        player.Step(1.5); // The same moment again, so that it begins here.
        CHECK(Apart(Shown(player)[ARM], begins) < 0.001);
        double far = 0;
        int steps = 0;
        for (int i = stops + 1; i <= stops + rate; ++i)
        {
            player.Step(static_cast<double>(i) / rate);
            const Bones shown = Shown(player);
            CHECK(!Aims(player)[ARM].hasTurn); // The animations say nothing about it.
            if (!shown[ARM].hasTurn)
                break; // And then the bone stays as it is.
            const Vector now = Turned(last[ARM].turn, shown[ARM].turn);
            CHECK(Length({now[0] - speed[0], now[1] - speed[1], now[2] - speed[2]}) * rate * rate < 4500);
            speed = now;
            far = std::max(far, Apart(shown[ARM], begins));
            last = shown;
            ++steps;
        }
        CHECK(std::abs(steps - 0.3 * rate) <= 1);
        CHECK(Apart(last[ARM], begins) < 0.001);
        CHECK(far > 3);
        CHECK(far < 15.01);
        farthest.push_back(far);

        // Something moves it again while it still comes to rest: it goes on from there, at the speed it had.
        player.Start(a, Over(0));
        for (int i = 0; i <= stops; ++i)
        {
            player.Step(3 + static_cast<double>(i) / rate);
            Shown(player);
        }
        player.CrossFade(a, b, Over(0.2));
        player.Step(4.5);
        Shown(player);
        player.Step(4.51);
        const Pose one = Shown(player)[ARM];
        player.Step(4.52);
        const Pose two = Shown(player)[ARM];
        player.Start(c, Over(0.2));
        player.Step(4.53);
        const Pose three = Shown(player)[ARM];
        const Vector was = Turned(one.turn, two.turn), is = Turned(two.turn, three.turn);
        CHECK(Length(was) > 0.7);
        CHECK(Length({was[0] - is[0], was[1] - is[1], was[2] - is[2]}) < 0.4);
    }
    CHECK(std::fabs(farthest[0] - farthest[2]) < 0.5);
    CHECK(std::fabs(farthest[1] - farthest[2]) < 0.5);
}

// A block fades out while a blow starts with a much shorter change. Today the block lies over the blow on this arm.
TEST_CASE("soft (6): a change takes as long as anything still fades, in whatever order a block ends and a blow starts")
{
    const auto stands = Made({2, true, 0, 2, 1, {ROOT, BODY, ARM, HAND, LEG}, 20, 0, {}}),
               block = Made({1, true, -60, 2, 1, {ARM, HAND}, 40, 0, {}}),
               blockHit = Made({0.6f, false, -58, 4, 1, {ARM, HAND}, 45, 0, {}}),
               blow = Made({0.9f, false, 50, 20, 1, {ARM, HAND}, 30, 0, {{0.6f, "Hit"}}});
    enum Order
    {
        TOGETHER,
        HIT_SHOWN_FIRST,
        BLOCK_ENDS_FIRST,
        NO_FADE,
    };
    std::array<double, 4> now{}, softer{};
    std::array<int, 4> steps{};
    for (const Order order : {TOGETHER, HIT_SHOWN_FIRST, BLOCK_ENDS_FIRST, NO_FADE})
        for (const double factor : {0.0, 1.5})
        {
            Player player;
            player.Add(stands);
            for (const auto& movement : {block, blockHit, blow})
                player.Add(movement);
            player.SetSoftChanges(factor);
            player.Start(0);
            player.Start(1);
            Bones last;
            double most = 0;
            for (int i = 0; i < 90; ++i)
            {
                if (i == 59 && order == HIT_SHOWN_FIRST)
                    player.ChangeFromPose(2, last.data(), last.size(), Over(0.1));
                if (i == 59 && order == BLOCK_ENDS_FIRST)
                    player.Stop(1, 0.2);
                if (i == 60)
                {
                    if (order != BLOCK_ENDS_FIRST)
                        player.Stop(1, order == NO_FADE ? 0 : 0.2);
                    player.Stop(2, 0);
                    player.ChangeFromPose(3, last.data(), last.size(), Over(0.023));
                }
                player.Step(i / 60.0);
                const Bones shown = Shown(player);
                most = i > 0 ? std::max(most, Apart(shown[ARM], last[ARM])) : 0;
                if (factor > 0 && i >= 60)
                    steps[order] += Same(shown[ARM], Aims(player)[ARM]) ? 0 : 1;
                last = shown;
            }
            (factor > 0 ? softer : now)[order] = most;
        }
    for (const Order order : {TOGETHER, HIT_SHOWN_FIRST, BLOCK_ENDS_FIRST})
    {
        CHECK(softer[order] <= now[order]);
        CHECK(std::fabs(softer[order] - softer[TOGETHER]) < 1);
        CHECK(std::abs(steps[order] - 18) <= 1); // 1.5 times 0.2 seconds.
    }
    CHECK(steps[NO_FADE] <= 3);
    CHECK(softer[NO_FADE] > 2 * softer[TOGETHER]);
}

TEST_CASE("soft: a fade that ends sooner does not make a change longer, and none at all leaves it at once")
{
    const auto movements = Movements();
    const auto stepsApart = [&](double fadeOfLegs, int stepsBefore, double length)
    {
        Player player;
        for (const auto& movement : movements)
            player.Add(movement);
        player.SetSoftChanges(1.5);
        player.Start(0);
        int apart = 0;
        for (int i = 0; i < 160; ++i)
        {
            if (i == 60 - stepsBefore)
                player.CrossFade(0, 1, Over(fadeOfLegs)); // Of the whole body, so of the arms as well.
            if (i == 60)
                player.Start(4, Over(length));
            player.Step(i / 60.0);
            const Bones shown = Shown(player);
            apart += i >= 60 && !Same(shown[ARM], Aims(player)[ARM]) ? 1 : 0;
        }
        return apart;
    };
    const auto near = [](int steps, double seconds) { return std::abs(steps - seconds * 60) <= 1.5; };
    CHECK(near(stepsApart(0.1, 3, 0.2), 0.3));
    CHECK(near(stepsApart(0.4, 6, 0.1), 0.475)); // 0.317 seconds of it were left at the last pose before.
    CHECK(near(stepsApart(0.4, 6, 0), 0.475));
    CHECK_EQ(stepsApart(0.1, 20, 0), 0);
}

TEST_CASE("soft: from a pose that nobody made, a bone comes from where the caller says it is")
{
    const auto movements = Movements();
    Player player;
    const Id legs = player.Add(Made({1, true, 0, 5, 1, {ROOT, BODY, LEG}, 20, 0, {}})), blow = player.Add(movements[3]);
    player.SetSoftChanges(1.5);
    player.Start(legs);
    player.Step(0);
    Shown(player);
    Bones now;
    now[ARM].turn = {0.8f, 0, 0, 0.6f};
    now[ARM].hasTurn = true;
    CHECK(player.ChangeFromPose(blow, now.data(), now.size(), Over(0.1)));
    player.Step(0.01);
    const Bones shown = Shown(player);
    CHECK(Apart(shown[ARM], now[ARM]) < 0.001);
    CHECK(Apart(Aims(player)[ARM], now[ARM]) > 20);
    CHECK(Same(shown[HAND], Aims(player)[HAND])); // Nobody said where that was.
}
