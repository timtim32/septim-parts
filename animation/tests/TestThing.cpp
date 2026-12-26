// The named animations of a thing: the cases of chapter 12 of animation/BEHAVIOUR.md, on made-up animations. T is the
// clock at the first step after a call.
#include "Check.h"
#include "septim/animation/Thing.h"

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
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
constexpr double PICTURE = 1.0 / 30;

bool Near(double a, double b, double most = 1e-6) { return std::fabs(a - b) <= most; }

// Limits of time only hold in a build that is made fast, without a checker that slows it down.
#if defined(NDEBUG) && !defined(__SANITIZE_ADDRESS__) && !defined(__SANITIZE_THREAD__)
constexpr double SLOWER = 1;
#else
constexpr double SLOWER = 100;
#endif

// `Lid` is moved by all, `Bolt` by Open and `Chain` by Idle only; `Dust` is a yes or no.
const Layout LAYOUT{{"Lid", "Bolt", "Chain"}, {{"Dust", "", "Emitter", "", ""}, {"Glow", "", "Alpha", "", ""}}};
constexpr std::size_t LID = 0, BOLT = 1, CHAIN = 2, DUST = 0, GLOW = 1;

template <typename V> Key<V> At(float time, V value)
{
    Key<V> key;
    key.time = time;
    key.value = value;
    return key;
}

// A bone that goes from `from` to `to` along x, and turns meanwhile.
TrackData Moves(const char* bone, float length, float from, float to)
{
    PoseTrack track;
    track.place.keys = {At(0.0f, Vec3{from, 0, 0}), At(length, Vec3{to, 0, 0})};
    Channel<Turn> turn;
    turn.keys = {At(0.0f, Turn{1, 0, 0, 0}), At(length, Turn{0.6f, 0, 0, 0.8f})};
    track.turn = turn;
    return {track, {bone, "", "", "", ""}, 20};
}

std::shared_ptr<const Animation> Made(const AnimationData& data)
{
    std::string error;
    std::optional<Animation> made = Animation::Make(data, error);
    CHECK_EQ(error, "");
    return made ? std::make_shared<const Animation>(std::move(*made)) : nullptr;
}

AnimationData Plain(const char* name, float length, bool loops, float from, float to)
{
    AnimationData data;
    data.name = name;
    data.end = length;
    data.loops = loops;
    data.tracks.push_back(Moves("Lid", length, from, to));
    data.textKeys = {{0, "start"}, {length / 2, "Sound: Half"}, {length, "end"}};
    return data;
}

// Open: 2 s, the lid from 0 to 20 and the bolt from 0 to -2. Close: 1.5 s, the lid from 20 to 0. Idle: a loop of 3 s,
// the lid from 100 to 103 and the chain from 0 to 3. Forward: 1 s, the lid from 50 to 60. Blink: one picture.
const std::shared_ptr<const NamedAnimations>& Door()
{
    static const std::shared_ptr<const NamedAnimations> DOOR = []
    {
        AnimationData open = Plain("Open", 2, false, 0, 20);
        open.tracks.push_back(Moves("Bolt", 2, 0, -2));
        YesNoTrack dust; // A puff just before the end.
        dust.keys = {{0, false}, {1.9f, true}, {1.95f, false}};
        dust.missesNothing = true;
        open.tracks.push_back({dust, LAYOUT.values[DUST], 20});
        Channel<float> glow;
        glow.keys = {At(0.0f, 0.0f), At(2.0f, 1.0f)};
        open.tracks.push_back({glow, LAYOUT.values[GLOW], 20});
        AnimationData idle = Plain("Idle", 3, true, 100, 103);
        idle.tracks.push_back(Moves("Chain", 3, 0, 3));
        const AnimationData close = Plain("Close", 1.5f, false, 20, 0);
        const AnimationData forward = Plain("Forward", 1, false, 50, 60);
        const AnimationData blink = Plain("Blink", 1.0f / 30, false, 1, 2);
        return NamedAnimations::Make({Made(open), Made(close), Made(idle), Made(forward), Made(blink)}, LAYOUT);
    }();
    return DOOR;
}

std::array<Pose, 3> PosesOf(const Thing& thing)
{
    std::array<Pose, 3> poses;
    thing.Poses(poses.data(), poses.size());
    return poses;
}
double PlaceOf(const Thing& thing, std::size_t bone) { return PosesOf(thing)[bone].place.x; }
double TimeOf(const Thing& thing, std::string_view name)
{
    return thing.Get(name).value_or(Playing()).time.value_or(-1);
}
bool Same(const std::array<Pose, 3>& a, const std::array<Pose, 3>& b)
{
    return std::equal(a.begin(), a.end(), b.begin(),
                      [](const Pose& x, const Pose& y)
                      {
                          return x.place.x == y.place.x && x.place.y == y.place.y && x.place.z == y.place.z &&
                                 x.turn.w == y.turn.w && x.turn.x == y.turn.x && x.turn.y == y.turn.y &&
                                 x.turn.z == y.turn.z && x.size == y.size && x.hasPlace == y.hasPlace &&
                                 x.hasTurn == y.hasTurn && x.hasSize == y.hasSize;
                      });
}

// All that is told, in one text: `Open:end` for a key and `Open.` for an end.
struct Heard
{
    std::string all;
    void Step(Thing& thing, double clock)
    {
        thing.Step(clock);
        for (const Thing::PassedKey& key : thing.Passed())
            all += Door()->At(key.animation).Name() + ":" + Door()->At(key.animation).TextKeys()[key.key].text + " ";
        for (const std::uint32_t ended : thing.Ended())
            all += Door()->At(ended).Name() + ". ";
    }
    // Pictures from the one after `from` up to `to`.
    void Run(Thing& thing, double from, double to)
    {
        for (int i = 1; from + i * PICTURE < to + PICTURE / 2; ++i)
            Step(thing, from + i * PICTURE);
    }
    // Whether it was this since the last time that was asked.
    bool Told(const std::string& wanted)
    {
        const std::string told = Take();
        if (told != wanted)
            std::printf("told \"%s\" and not \"%s\"\n", told.c_str(), wanted.c_str());
        return told == wanted;
    }
    std::string Take() { return std::exchange(all, {}); }
};
const std::string ALL_OF_OPEN = "Open:start Open:Sound: Half Open:end Open. ";
constexpr double T = 1234.5;

PlaySettings Over(double length)
{
    PlaySettings settings;
    settings.length = length;
    return settings;
}
PlaySettings Beside(std::string_view stays)
{
    PlaySettings settings;
    settings.stays = stays;
    return settings;
}
std::string LastOf(const Thing& thing)
{
    const std::optional<std::uint32_t> last = thing.Last();
    return last ? Door()->At(*last).Name() : "";
}
} // namespace

TEST_CASE("thing 1: plays once, ends by itself and stays there")
{
    Thing door(Door());
    Heard heard;
    CHECK(door.Play("Open"));
    heard.Step(door, T);
    CHECK_EQ(TimeOf(door, "Open"), 0.0);
    CHECK_EQ(PlaceOf(door, LID), 0.0);
    heard.Run(door, T, T + 1);
    CHECK(Near(TimeOf(door, "Open"), 1));
    CHECK(Near(PlaceOf(door, LID), 10, 1e-4));
    heard.Run(door, T + 1, T + 2 - PICTURE);
    CHECK(door.IsPlaying());
    CHECK_EQ(LastOf(door), "");
    CHECK(heard.Told("Open:start Open:Sound: Half "));
    heard.Step(door, T + 2);
    CHECK_EQ(TimeOf(door, "Open"), 2.0);
    CHECK(heard.Told("Open:end Open. "));
    CHECK_EQ(LastOf(door), "Open");
    CHECK(!door.IsPlaying());
    const std::array<Pose, 3> end = PosesOf(door);
    CHECK_EQ(end[LID].place.x, 20.0f);
    CHECK_EQ(end[BOLT].place.x, -2.0f);
    const Pose direct = Door()->At(0).PoseAt(0, 2);
    CHECK(end[LID].turn.w == direct.turn.w && end[LID].turn.z == direct.turn.z);
    heard.Run(door, T + 2, T + 100);
    CHECK(Same(PosesOf(door), end));
    CHECK(heard.Told(""));
}

TEST_CASE("thing 2: steps of 0.7 s")
{
    Thing door(Door());
    door.Play("Open");
    const std::array<double, 4> wanted{0, 0.7, 1.4, 2};
    for (std::size_t i = 0; i < wanted.size(); ++i)
    {
        door.Step(T + 0.7 * static_cast<double>(i));
        CHECK(Near(TimeOf(door, "Open"), wanted[i]));
        CHECK_EQ(door.Ended().size(), i == 3 ? 1u : 0u);
    }
    CHECK_EQ(TimeOf(door, "Open"), 2.0);
}

TEST_CASE("thing 3: one step of 50 s")
{
    Thing door(Door());
    Heard heard;
    door.Play("Open");
    heard.Step(door, T);
    heard.Step(door, T + 50);
    CHECK(heard.Told(ALL_OF_OPEN));
    CHECK_EQ(PlaceOf(door, LID), 20.0);
    CHECK(!door.IsPlaying());
}

TEST_CASE("thing 4: another one takes over, and what only the first moved stays")
{
    Thing door(Door());
    Heard heard;
    door.Play("Open");
    heard.Step(door, T);
    heard.Run(door, T, T + 1);
    const std::array<Pose, 3> before = PosesOf(door);
    CHECK(door.Play("Close"));
    CHECK(Same(PosesOf(door), before)); // Nothing moves before the next step.
    heard.Step(door, T + 1 + PICTURE);
    CHECK_EQ(PlaceOf(door, LID), 20.0); // The begin of Close.
    CHECK_EQ(PosesOf(door)[BOLT].place.x, before[BOLT].place.x);
    CHECK(Near(PlaceOf(door, BOLT), -1, 1e-4));
    heard.Run(door, T + 1 + PICTURE, T + 5);
    CHECK_EQ(LastOf(door), "Close");
    CHECK(heard.Told("Open:start Open:Sound: Half Close:start Close:Sound: Half Close:end Close. "));
    CHECK_EQ(PosesOf(door)[BOLT].place.x, before[BOLT].place.x);
    CHECK_EQ(PlaceOf(door, LID), 0.0);
}

TEST_CASE("thing 5: the same one again starts again")
{
    Thing door(Door());
    Heard heard;
    door.Play("Open");
    heard.Step(door, T);
    heard.Run(door, T, T + 1);
    heard.Take();
    door.Play("Open");
    const double again = T + 1 + PICTURE;
    heard.Step(door, again);
    CHECK_EQ(TimeOf(door, "Open"), 0.0);
    heard.Run(door, again, again + 2 - PICTURE);
    CHECK(door.IsPlaying());
    heard.Step(door, again + 2);
    CHECK(!door.IsPlaying());
    heard.Run(door, again + 2, again + 5);
    CHECK(heard.Told(ALL_OF_OPEN));
}

TEST_CASE("thing 6: a loop never ends")
{
    Thing door(Door());
    door.Play("idle");
    door.Step(T);
    CHECK(door.Step(T + 3000000));
    const double time = TimeOf(door, "Idle");
    CHECK(time <= 0.001 || time >= 2.999);
    CHECK_EQ(door.Ended().size(), 0u);
    CHECK_EQ(door.Passed().size(), 3u); // Each at most once in one step.
    CHECK(door.IsPlaying("IDLE"));
    CHECK(!door.Last());
}

TEST_CASE("thing 7: over a length, from the pose that it has")
{
    const auto check = [](Thing& door, double from)
    {
        Heard heard;
        for (int i = 0; i < 15; ++i)
        {
            heard.Step(door, T + i * PICTURE);
            CHECK_EQ(TimeOf(door, "Forward"), 0.0);
            CHECK(Near(PlaceOf(door, LID), from + (50 - from) * i / 15, 1e-3));
        }
        CHECK(heard.Told("Forward:start "));
        heard.Step(door, T + 0.5);
        CHECK_EQ(TimeOf(door, "Forward"), 0.0);
        CHECK_EQ(PlaceOf(door, LID), 50.0);
        heard.Run(door, T + 0.5, T + 1);
        CHECK(Near(TimeOf(door, "Forward"), 0.5));
        heard.Run(door, T + 1, T + 1.5);
        CHECK_EQ(TimeOf(door, "Forward"), 1.0);
        CHECK(heard.Told("Forward:Sound: Half Forward:end Forward. "));
    };
    Thing door(Door());
    door.StandAtEnd("Open");
    CHECK(door.Play("Forward", Over(0.5)));
    check(door, 20);

    // From a pose that the caller gives.
    Thing other(Door());
    std::array<Pose, 3> now;
    now[LID].hasPlace = now[LID].hasTurn = true;
    now[LID].place.x = 40;
    PlaySettings settings = Over(0.5);
    settings.now = now.data();
    settings.bones = now.size();
    CHECK(other.Play("Forward", settings));
    check(other, 40);

    // It runs from the step in which the change ends, also when that is late.
    Thing late(Door());
    late.StandAtEnd("Open");
    late.Play("Forward", Over(0.5));
    Heard heard;
    heard.Step(late, T);
    heard.Step(late, T + 0.4);
    heard.Step(late, T + 1.2);
    CHECK_EQ(TimeOf(late, "Forward"), 0.0);
    CHECK(heard.Told("Forward:start "));
    heard.Step(late, T + 1.8);
    CHECK(Near(TimeOf(late, "Forward"), 0.6));
    CHECK(heard.Told("Forward:Sound: Half "));
}

TEST_CASE("thing 8: stands at an end without a step")
{
    Thing door(Door());
    Heard heard;
    CHECK(door.StandAtEnd("Open"));
    CHECK_EQ(PlaceOf(door, LID), 20.0);
    CHECK_EQ(PlaceOf(door, BOLT), -2.0);
    CHECK(!PosesOf(door)[CHAIN].hasPlace); // Nothing has ever said anything about it.
    CHECK_EQ(LastOf(door), "Open");
    CHECK(!door.IsPlaying());
    heard.Step(door, T);
    CHECK(heard.Told(""));
    CHECK_EQ(PlaceOf(door, LID), 20.0);
    std::array<Value, 2> values;
    door.Values(values.data(), values.size());
    CHECK(values[GLOW].sort == Value::Sort::Number && values[GLOW].number == 1);
    CHECK(values[DUST].sort == Value::Sort::YesNo && !values[DUST].yes);

    // At the begin; what else played stops, and the last to finish stays the same.
    door.Play("Idle");
    heard.Step(door, T + 1);
    CHECK(door.StandAtBegin("Close"));
    CHECK(!door.IsPlaying());
    CHECK_EQ(PlaceOf(door, LID), 20.0);
    CHECK_EQ(LastOf(door), "Open");
}

TEST_CASE("thing 9: goes on where it was stopped")
{
    Thing door(Door());
    Heard heard;
    door.Play("Open");
    heard.Step(door, T);
    heard.Step(door, T + 0.8);
    const std::array<Pose, 3> there = PosesOf(door);
    door.Stop();
    CHECK(!door.IsPlaying());
    CHECK(Same(PosesOf(door), there));
    heard.Step(door, T + 5);
    CHECK(Same(PosesOf(door), there));
    CHECK_EQ(LastOf(door), "");
    CHECK(door.GoOn("Open"));
    heard.Step(door, T + 10.8);
    CHECK(Near(TimeOf(door, "Open"), 0.8));
    CHECK(Near(PlaceOf(door, LID), there[LID].place.x, 1e-4));
    heard.Step(door, T + 11.8);
    CHECK(Near(TimeOf(door, "Open"), 1.8));
    heard.Step(door, T + 12);
    CHECK(heard.Told(ALL_OF_OPEN));

    // One that plays goes on as it is, and one that never played starts.
    door.Play("Close");
    heard.Step(door, T + 20);
    heard.Step(door, T + 20.5);
    door.GoOn("Close");
    heard.Step(door, T + 21);
    CHECK(Near(TimeOf(door, "Close"), 1));
    door.GoOn("Forward");
    heard.Step(door, T + 22);
    CHECK_EQ(TimeOf(door, "Forward"), 0.0);
}

TEST_CASE("thing 10: many steps at one clock")
{
    Thing door(Door());
    Heard heard;
    door.Play("Open");
    heard.Step(door, T);
    CHECK(door.Step(T + 1.2));
    CHECK_EQ(door.Passed().size(), 1u);
    const std::array<Pose, 3> pose = PosesOf(door);
    for (int i = 0; i < 100; ++i)
    {
        CHECK(!door.Step(T + 1.2));
        CHECK_EQ(door.Passed().size(), 0u);
        CHECK(Same(PosesOf(door), pose));
    }
    // One that starts at the clock of the last step does begin.
    door.Play("Close");
    CHECK(door.Step(T + 1.2));
    CHECK_EQ(TimeOf(door, "Close"), 0.0);
}

TEST_CASE("thing 11: not stepped for a while")
{
    Thing door(Door());
    Heard heard;
    door.Play("Open");
    heard.Step(door, T);
    heard.Step(door, T + 5);
    CHECK(heard.Told(ALL_OF_OPEN));
    heard.Step(door, T + 6);
    CHECK(heard.Told(""));
    CHECK_EQ(PlaceOf(door, LID), 20.0);
}

TEST_CASE("thing 12: a save")
{
    Thing door(Door());
    Heard heard;
    door.StandAtEnd("Close");
    door.Play("Open");
    heard.Step(door, T);
    heard.Run(door, T, T + 1.2);
    heard.Take();
    const std::array<Pose, 3> pose = PosesOf(door);
    SavedThing saved;
    REQUIRE(door.Save(saved, T + 1.2));
    CHECK_EQ(saved.last, "Close");
    REQUIRE(saved.playing.size() == 1);
    CHECK_EQ(saved.playing[0].name, "Open");
    CHECK(Near(saved.playing[0].playing.offset, 1.2));
    for (const double clock : {0.0, 9000.0, T + 1.2})
    {
        Thing fresh(Door());
        CHECK(fresh.Load(saved, clock));
        CHECK_EQ(LastOf(fresh), "Close");
        heard.Step(fresh, clock);
        CHECK(heard.Told(""));
        for (std::size_t i = 0; i < pose.size(); ++i)
        {
            CHECK(Near(PosesOf(fresh)[i].place.x, pose[i].place.x, 0.0001));
            CHECK(Near(PosesOf(fresh)[i].turn.z, pose[i].turn.z, 1e-6));
        }
        heard.Step(fresh, clock + 0.8 - PICTURE);
        CHECK(fresh.IsPlaying());
        heard.Step(fresh, clock + 0.8);
        CHECK(heard.Told("Open:end Open. "));
        CHECK_EQ(LastOf(fresh), "Open");
    }
}

TEST_CASE("thing 13: the clock is set back")
{
    Thing door(Door());
    Heard heard;
    door.Play("Open");
    heard.Step(door, 16383.41);
    heard.Step(door, 16384.01);
    heard.Take();
    door.ShiftClock(512.01 - 16384.01);
    heard.Step(door, 512.01);
    CHECK(Near(TimeOf(door, "Open"), 0.6, 1e-9));
    CHECK(heard.Told(""));
    heard.Step(door, 513.38);
    CHECK(door.IsPlaying());
    heard.Step(door, 513.41);
    CHECK(heard.Told("Open:Sound: Half Open:end Open. "));
}

TEST_CASE("thing 14: names")
{
    Thing door(Door());
    CHECK(door.Play("oPEN"));
    door.Step(T);
    door.Step(T + 1);
    const std::array<Pose, 3> pose = PosesOf(door);
    CHECK(!door.Play("Explode"));
    CHECK(!door.GoOn("Explode"));
    CHECK(!door.StandAtEnd("Explode"));
    CHECK(!door.StandAtBegin(""));
    CHECK(!door.SetLast("Explode"));
    CHECK(!door.Get("Explode"));
    CHECK(Same(PosesOf(door), pose));
    CHECK(door.IsPlaying("open"));
    door.Step(T + 1.5);
    CHECK(Near(TimeOf(door, "Open"), 1.5));
    CHECK(door.SetLast("cLOSE"));
    CHECK_EQ(LastOf(door), "Close");
}

TEST_CASE("thing 15: an animation of one picture")
{
    for (const double begin : {0.0, 0.1, T, 16383.9})
    {
        Thing door(Door());
        door.Play("Blink");
        door.Step(begin);
        CHECK(door.IsPlaying());
        int more = 0;
        while (door.IsPlaying() && more < 5)
            door.Step(begin + ++more * PICTURE);
        CHECK(more == 1 || more == 2);
        CHECK_EQ(PlaceOf(door, LID), 2.0);
    }
}

TEST_CASE("thing 16: thousands at rest cost nothing")
{
    std::vector<Thing> things;
    for (int i = 0; i < 10000; ++i)
        things.emplace_back(Door());
    double best = 1;
    bool any = false;
    // The fastest of many: the other times say how busy the computer was.
    for (int round = 0; round < 200; ++round)
    {
        const auto begin = std::chrono::steady_clock::now();
        for (Thing& thing : things)
            any = thing.Step(T + round) || any;
        best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
    }
    CHECK(!any);
    std::printf("10,000 things at rest: %.4f ms a step\n", best * 1000);
    CHECK(best < 0.00005 * SLOWER);
}

TEST_CASE("thing: Idle may stay when another one plays")
{
    Thing door(Door());
    Heard heard;
    door.Play("Idle");
    heard.Step(door, T);
    heard.Step(door, T + 1.5);
    CHECK(door.Play("Open", Beside("idle")));
    CHECK(Near(PlaceOf(door, LID), 101.5, 1e-4));
    heard.Step(door, T + 2);
    CHECK(door.IsPlaying("Idle") && door.IsPlaying("Open"));
    CHECK(Near(TimeOf(door, "Idle"), 2));
    CHECK(Near(PlaceOf(door, LID), (102 + 0) / 2.0, 1e-4)); // Each for half.
    CHECK(Near(PlaceOf(door, CHAIN), 2, 1e-4));
    heard.Step(door, T + 4);
    CHECK_EQ(door.Ended().size(), 1u);
    CHECK(door.IsPlaying("Idle") && !door.IsPlaying("Open"));
    CHECK(Near(PlaceOf(door, LID), 101, 1e-4)); // Idle alone again.
    CHECK_EQ(PlaceOf(door, BOLT), -2.0);
    heard.Step(door, T + 5);
    CHECK_EQ(door.Ended().size(), 0u);
    // Without that it stops.
    door.Play("Close");
    CHECK(!door.IsPlaying("Idle"));
    heard.Step(door, T + 6);
    CHECK_EQ(PlaceOf(door, LID), 20.0);
}

TEST_CASE("thing: what came and went before the end is told")
{
    Thing door(Door());
    std::array<Value, 2> values;
    door.Play("Open");
    door.Step(T);
    door.Values(values.data(), values.size());
    CHECK(values[DUST].sort == Value::Sort::YesNo && !values[DUST].yes);
    door.Step(T + 1.5);
    door.Values(values.data(), values.size());
    CHECK(!values[DUST].yes);
    CHECK(Near(values[GLOW].number, 0.75));
    door.Step(T + 2);
    CHECK(!door.IsPlaying());
    door.Values(values.data(), values.size());
    CHECK(values[DUST].yes); // The puff.
    CHECK_EQ(values[GLOW].number, 1.0f);
    for (int i = 0; i < 3; ++i)
    {
        door.Step(T + 3 + i);
        door.Values(values.data(), values.size());
        CHECK(values[DUST].sort == Value::Sort::YesNo && !values[DUST].yes);
        CHECK_EQ(values[GLOW].number, 1.0f);
    }
}

TEST_CASE("thing: a save of a loop that ran for hours, and its past")
{
    Thing door(Door());
    door.Play("Idle");
    door.Step(T);
    const double now = T + 30000 + 1.25; // 10,000 rounds and a bit.
    door.Step(now);
    SavedThing saved;
    REQUIRE(door.Save(saved, now));
    CHECK(Near(saved.playing[0].playing.offset, 30001.25));
    Thing fresh(Door());
    CHECK(fresh.Load(saved, 700));
    std::array<double, Thing::MOST_PAST> moments{};
    REQUIRE(fresh.Past(700, moments.data(), moments.size()) == 20);
    CHECK(Near(moments[0], 400));
    CHECK(Near(moments[1], 415));
    CHECK(Near(moments[19], 685));
    for (const double moment : moments)
    {
        fresh.Step(moment);
        CHECK(Near(std::fmod(TimeOf(fresh, "Idle") + 300 - (moment - 400), 3), 1.25, 1e-6));
    }
    CHECK(fresh.Load(saved, 700));
    CHECK(fresh.Step(700));
    CHECK_EQ(fresh.Passed().size(), 0u);
    CHECK(Near(TimeOf(fresh, "Idle"), 1.25));
    CHECK(fresh.Get("Idle")->offset + 700 < 304);

    // A short past goes in steps of a sixtieth, up to but not with the clock.
    Thing open(Door());
    open.Play("Open");
    open.Step(T);
    CHECK_EQ(open.Past(T, moments.data(), moments.size()), 0u);
    open.Step(T + 0.05);
    REQUIRE(open.Past(T + 0.05, moments.data(), moments.size()) == 3);
    CHECK(Near(moments[0], T));
    CHECK(Near(moments[2], T + 2.0 / 60));
    CHECK_EQ(open.Past(T + 0.05, moments.data(), 1), 3u);
}

TEST_CASE("thing: a save in the middle of a change")
{
    Thing door(Door());
    door.StandAtEnd("Open");
    door.Play("Forward", Over(0.5));
    door.Step(T);
    door.Step(T + 0.2);
    const double there = PlaceOf(door, LID);
    CHECK(Near(there, 20 + 30 * 0.4, 1e-4));
    SavedThing saved;
    REQUIRE(door.Save(saved, T + 0.2));
    Thing fresh(Door());
    CHECK(fresh.Load(saved, 50));
    fresh.Step(50);
    CHECK(Near(PlaceOf(fresh, LID), there, 0.001));
    CHECK_EQ(fresh.Passed().size(), 0u);
    fresh.Step(50.3);
    CHECK_EQ(TimeOf(fresh, "Forward"), 0.0);
    fresh.Step(50.8);
    CHECK(Near(TimeOf(fresh, "Forward"), 0.5));
}

TEST_CASE("thing: a save with names and numbers that make no sense")
{
    SavedThing saved;
    saved.last = "Explode";
    SavedThing::One one;
    one.name = "Burn";
    one.playing.state = State::On;
    saved.playing.push_back(one);
    one.name = "Open";
    one.playing.offset = std::nan("");
    saved.playing.push_back(one);
    one.playing.offset = 0.5;
    one.playing.time = 0.5;
    one.name = "close";
    saved.playing.push_back(one);
    Thing door(Door());
    CHECK(door.Load(saved, 10));
    CHECK(!door.Last());
    door.Step(10);
    CHECK(door.IsPlaying("Close") && !door.IsPlaying("Open"));
    CHECK(Near(TimeOf(door, "Close"), 0.5));
    CHECK(!door.Load(saved, std::nan("")));

    for (const double wild : {1e300, -1e300, 1e-300, -5.0})
    {
        saved.playing[2].name = "Idle";
        saved.playing[2].playing.offset = wild;
        CHECK(door.Load(saved, 10));
        door.Step(10);
        CHECK(std::isfinite(TimeOf(door, "Idle")));
        std::array<double, Thing::MOST_PAST> moments{};
        CHECK(door.Past(10, moments.data(), moments.size()) <= moments.size());
    }
}

TEST_CASE("thing: calls that make no sense")
{
    Thing nothing(nullptr);
    CHECK(!nothing.Play("Open"));
    CHECK(!nothing.Step(1));
    nothing.Stop();
    nothing.ShiftClock(1);
    nothing.Poses(nullptr, 0);
    CHECK(!NamedAnimations::Make({nullptr}, LAYOUT));

    Thing door(Door());
    CHECK(!PosesOf(door)[LID].hasPlace);
    CHECK(!door.Play("Open", Over(-1)));
    CHECK(!door.Play("Open", Over(std::nan(""))));
    CHECK(!door.Step(1));
    door.Play("Open");
    door.Step(T);
    CHECK(!door.Step(std::numeric_limits<double>::infinity()));
    door.ShiftClock(std::nan(""));
    door.Step(T + 1);
    CHECK(Near(TimeOf(door, "Open"), 1));
    std::array<Pose, 5> more; // More bones than the model has.
    more[4].hasPlace = true;
    door.Poses(more.data(), more.size());
    CHECK(!more[4].hasPlace);
}

TEST_CASE("thing: more names than a Player has room for")
{
    std::vector<std::shared_ptr<const Animation>> many;
    for (int i = 0; i < 40; ++i)
        many.push_back(Made(Plain(("A" + std::to_string(i)).c_str(), 1, false, 0, static_cast<float>(i))));
    Thing thing(NamedAnimations::Make(many, LAYOUT));
    for (int i = 0; i < 40; ++i)
    {
        CHECK(thing.Play("a" + std::to_string(i)));
        thing.Step(T + 10 * i);
        thing.Step(T + 10 * i + 5);
        CHECK_EQ(thing.Ended().size(), 1u);
        CHECK_EQ(PlaceOf(thing, LID), static_cast<double>(i));
    }
}

TEST_CASE("two players on one body: the animations are put together before the shares")
{
    // Three with priorities 20, 20 and 10, of which the first counts for a quarter.
    const auto binding = [](float place, std::uint8_t priority, const Layout& layout)
    {
        AnimationData data;
        data.name = "one";
        data.end = 10;
        PoseTrack track;
        track.place.fixed = Vec3{place, 0, 0};
        data.tracks.push_back({track, {"Lid", "", "", "", ""}, priority});
        return Bind(Made(data), layout);
    };
    const Layout reversed{{"Chain", "Bolt", "Lid"}, {}};
    const std::array<std::int32_t, 3> inOther{2, 1, 0};
    StartSettings quarter, late;
    quarter.weight = 1.0f / 3;
    late.length = 1; // Half in at the moment of asking.
    Player horse, rider, together;
    const Id a = horse.Add(binding(8, 20, reversed)), b = rider.Add(binding(16, 20, LAYOUT)),
             c = rider.Add(binding(100, 10, LAYOUT));
    horse.Start(a, quarter);
    rider.Start(b);
    rider.Start(c);
    for (const auto& [place, priority, settings] :
         {std::tuple(8.0f, 20, quarter), std::tuple(16.0f, 20, StartSettings()),
          std::tuple(100.0f, 10, StartSettings())})
        together.Start(together.Add(binding(place, static_cast<std::uint8_t>(priority), LAYOUT)), settings);
    std::array<Pose, 3> mixed, wanted;
    rider.PosesWith(horse, inOther.data(), mixed.data(), mixed.size());
    CHECK(!mixed[LID].hasPlace); // Neither has had a step.
    horse.Step(5);               // Each has a clock of its own.
    rider.Step(5000);
    together.Step(1);
    rider.PosesWith(horse, inOther.data(), mixed.data(), mixed.size());
    together.Poses(wanted.data(), wanted.size());
    CHECK(Near(mixed[LID].place.x, 14, 1e-5));
    CHECK_EQ(mixed[LID].place.x, wanted[LID].place.x);
    CHECK(!mixed[BOLT].hasPlace);

    // The highest one fades in over one of the other Player: that is one matter for both.
    Player low, high;
    low.Start(low.Add(binding(10, 5, reversed)));
    high.Start(high.Add(binding(20, 30, LAYOUT)), late);
    low.Step(0);
    high.Step(0);
    high.Step(0.5);
    high.PosesWith(low, inOther.data(), mixed.data(), mixed.size());
    CHECK(Near(mixed[LID].place.x, 10 + 10 * (0.25 / 0.75), 1e-5)); // e² / (e² + 1 - e).
    // One alone is as ever.
    high.PosesWith(Player(), nullptr, mixed.data(), mixed.size());
    CHECK_EQ(mixed[LID].place.x, 20.0f);
}
