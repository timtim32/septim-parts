// The rules of time, on a made-up movie. The test is the game and the work side by turns, a millisecond at a time.
#include "Check.h"
#include "Fakes.h"
#include "Playback.h"
#include "PossibleFacts.h"

#include <cstdint>
#include <cstdlib>

using namespace septim::movie;
using namespace std::chrono_literals;

namespace
{
struct Shown
{
    int number;
    Time time; // when it was due
    Time clock; // when it was taken: the time of the sound, or of the timer without any
};

constexpr double kPeriodMs = 100000.0 / 2997;
double Ms(Time t) { return static_cast<double>(t.count()) / 1e6; }
int FramesOf(int pictures) { return static_cast<int>(pictures * 100LL * kRate / 2997); }

struct Rig
{
    FakeClock clock;
    FakeSound sound;
    FakeSource* source = nullptr;
    std::unique_ptr<Playback> playback;
    std::vector<Shown> shown;
    std::string error;
    Time start{};
    bool working = true;
    bool looking = true;
    bool spun = false;

    explicit Rig(const FakeMovie& movie, bool loop = false, std::size_t soundRoom = 4096, bool withSound = true)
        : sound(soundRoom)
    {
        auto s = std::make_unique<FakeSource>(movie);
        source = s.get();
        Options options;
        options.loop = loop;
        options.sound = withSound ? &sound : nullptr;
        options.clock = &clock;
        playback = Playback::Open(std::move(s), options, error);
        start = clock.Now();
        if (playback)
        {
            Work();
            Look();
        }
    }

    void Work()
    {
        int steps = 0;
        while (playback->Step() == Playback::Work::Again)
            if (++steps > 20000)
            {
                spun = true;
                return;
            }
    }

    // Slow reading: only the next picture, if there is room for one.
    void ReadOne()
    {
        const std::int64_t decoded = playback->GetNumbers().decoded;
        while (playback->Step() == Playback::Work::Again && playback->GetNumbers().decoded == decoded)
        {
        }
    }

    void Look()
    {
        if (!playback->PictureDue())
            return;
        const Picture p = playback->TakePicture();
        const Time heard(static_cast<std::int64_t>(static_cast<double>(sound.Played()) * 1e9 / kRate));
        shown.push_back({NumberOf(p), p.time, sound.opened ? heard : clock.Now() - start});
    }

    void Run(Time time)
    {
        for (Time t{}; t < time; t += 1ms)
        {
            clock.Advance(1ms);
            sound.Advance(1ms);
            if (working)
                Work();
            if (looking)
                Look();
        }
    }

    // Runs until the end and gives the time it came.
    double RunToEnd(Time limit)
    {
        for (Time t{}; t < limit; t += 1ms)
        {
            if (playback->Finished())
                return Ms(clock.Now() - start);
            Run(1ms);
        }
        return -1;
    }

    // Pictures in order from the first, each at most `ms` after it was due and never before.
    bool OnTime(double ms) const
    {
        for (const Shown& s : shown)
            if (s.clock < s.time || Ms(s.clock - s.time) > ms)
                return false;
        return true;
    }
    bool NoneLeftOut(int pictures) const
    {
        for (std::size_t i = 0; i < shown.size(); ++i)
            if (shown[i].number != static_cast<int>(i) % pictures)
                return false;
        return true;
    }
    bool Balanced() const
    {
        const Numbers n = playback->GetNumbers();
        return n.decoded == n.shown + n.dropped && n.shown == static_cast<std::int64_t>(shown.size());
    }
};

bool Near(double value, double want, double off) { return std::abs(value - want) <= off; }

// Does the sound go on from each sample to the next, and from the last of `length` to the first?
bool WithoutGap(const std::vector<std::int16_t>& heard, std::int64_t length)
{
    for (std::size_t i = 0; i < heard.size(); ++i)
        if (heard[i] != SampleAt(static_cast<std::int64_t>(i) % length))
            return false;
    return true;
}
} // namespace

TEST_CASE("playback: normal play with sound")
{
    Rig r({90, FramesOf(90)});
    REQUIRE(r.playback);
    const double end = r.RunToEnd(5s);
    CHECK_EQ(r.shown.size(), std::size_t{90});
    CHECK(r.NoneLeftOut(90));
    CHECK(r.OnTime(2));
    CHECK(Near(end, 90 * kPeriodMs, 3));
    CHECK_EQ(r.sound.missed, std::size_t{0});
    std::vector<std::int16_t> heard = r.sound.Heard();
    heard.resize(static_cast<std::size_t>(FramesOf(90))); // the last part of a frame is filled up with silence
    CHECK(WithoutGap(heard, 1'000'000));
    CHECK(Near(r.playback->GetNumbers().soundSeconds * 1000, 90 * kPeriodMs, 1));
    CHECK(r.Balanced());
    CHECK_EQ(r.playback->GetNumbers().dropped, 0);
    CHECK_EQ(r.playback->Problem(), std::string());
    CHECK(!r.sound.running);
    CHECK(!r.spun);
}

TEST_CASE("playback: no sound")
{
    Rig r({90});
    REQUIRE(r.playback);
    CHECK(r.source->ignoreSound);
    const double end = r.RunToEnd(5s);
    CHECK_EQ(r.shown.size(), std::size_t{90});
    CHECK(r.NoneLeftOut(90));
    CHECK(r.OnTime(2));
    CHECK(Near(end, 90 * kPeriodMs, 2));
    CHECK(r.Balanced());
    CHECK(r.playback->GetNumbers().largestDelay <= 2ms);
    CHECK_EQ(r.sound.opened, 0);
}

TEST_CASE("playback: a sound track without a sound output")
{
    Rig without({60, FramesOf(60)}, false, 4096, false);
    REQUIRE(without.playback);
    CHECK(without.source->ignoreSound);
    CHECK(Near(without.RunToEnd(5s), 60 * kPeriodMs, 2));

    FakeSound sound;
    sound.works = false;
    FakeClock clock;
    std::string error;
    Options options;
    options.sound = &sound;
    options.clock = &clock;
    const auto refused = Playback::Open(std::make_unique<FakeSource>(FakeMovie{60, 1000}), options, error);
    REQUIRE(refused);
    CHECK(!refused->Problem().empty());
    refused->TakePicture();
    CHECK_EQ(sound.starts, 0);
}

TEST_CASE("playback: the first picture is there before the clock starts")
{
    Rig r({30, FramesOf(30)});
    REQUIRE(r.playback);
    CHECK_EQ(r.shown.size(), std::size_t{1});

    FakeClock clock;
    std::string error;
    Options options;
    options.clock = &clock;
    const auto p = Playback::Open(std::make_unique<FakeSource>(FakeMovie{30}), options, error);
    REQUIRE(p);
    clock.Advance(10s); // the game is busy with something else first
    CHECK(p->PictureDue());
    CHECK_EQ(NumberOf(p->TakePicture()), 0);
    CHECK(!p->PictureDue());
    CHECK_EQ(p->GetNumbers().dropped, 0);
    CHECK(p->GetNumbers().largestDelay == 0ms);
    // Without a newer one the current picture stays, also when it is asked for again.
    CHECK_EQ(NumberOf(p->TakePicture()), 0);
    CHECK_EQ(p->GetNumbers().shown, 1);
}

TEST_CASE("playback: the game stalls for a second")
{
    for (const int soundFrames : {FramesOf(120), 0})
    {
        Rig r({120, soundFrames});
        REQUIRE(r.playback);
        r.Run(1s);
        const std::size_t before = r.shown.size();
        r.looking = false;
        r.Run(1s);
        r.looking = true;
        r.Run(1ms);
        REQUIRE(r.shown.size() == before + 1);
        CHECK(Ms(r.shown.back().clock - r.shown.back().time) <= 100);
        CHECK(r.OnTime(100));
        // Not faster to catch up: as many pictures a second as before.
        r.Run(500ms);
        CHECK(r.shown.size() - before <= 17);
        CHECK(Near(r.RunToEnd(5s), 120 * kPeriodMs, 3));
        CHECK_EQ(r.shown.back().number, 119);
        CHECK(r.playback->GetNumbers().dropped >= 28);
        CHECK(r.Balanced());
    }
}

TEST_CASE("playback: decoding stalls for a second while the sound goes on")
{
    Rig r({120, FramesOf(120)}, false, kRate * 3 / 2); // the device holds a second and a half
    REQUIRE(r.playback);
    r.Run(1s);
    const std::size_t before = r.shown.size();
    r.working = false;
    r.Run(1s);
    r.working = true;
    r.Run(1ms);
    CHECK(Ms(r.shown.back().clock - r.shown.back().time) <= 100);
    CHECK(r.OnTime(100));
    CHECK(r.shown.size() - before <= 5);
    CHECK_EQ(r.sound.missed, std::size_t{0});
    CHECK(Near(r.RunToEnd(5s), 120 * kPeriodMs, 3));
    CHECK(r.Balanced());
}

TEST_CASE("playback: everything stalls and the device runs dry")
{
    Rig r({120, FramesOf(120)});
    REQUIRE(r.playback);
    r.Run(1s);
    r.working = r.looking = false;
    r.Run(1s);
    r.working = r.looking = true;
    // The sound stood still too, so the movie goes on where it was, a second later.
    const double end = r.RunToEnd(6s);
    CHECK(r.sound.missed > 30000);
    CHECK(r.OnTime(100));
    CHECK(Near(end, 120 * kPeriodMs + static_cast<double>(r.sound.missed) * 1000 / kRate, 3));
    CHECK(r.playback->GetNumbers().dropped <= 3);
}

TEST_CASE("playback: reading that stalls for long is no fault of the sound output")
{
    Rig r({120, FramesOf(120)});
    REQUIRE(r.playback);
    r.Run(1s);
    r.working = false;
    for (int i = 0; i < 4000; ++i) // the device had 93 ms, and then nobody gave it more
    {
        r.Run(1ms);
        r.playback->GetNumbers(); // the game keeps asking, so the movie sees the time pass
    }
    r.working = true;
    CHECK(Near(r.RunToEnd(6s), 120 * kPeriodMs + 3907, 5)); // it goes on where it was
    CHECK_EQ(r.shown.size(), std::size_t{120});
    CHECK_EQ(r.playback->GetNumbers().dropped, 0);
    CHECK_EQ(r.playback->Problem(), std::string());
    std::vector<std::int16_t> heard = r.sound.Heard();
    heard.resize(static_cast<std::size_t>(FramesOf(120)));
    CHECK(WithoutGap(heard, 1'000'000));
}

TEST_CASE("playback: a stall over the end still shows the last picture")
{
    Rig r({60, FramesOf(60)}, false, kRate * 3);
    REQUIRE(r.playback);
    r.Run(500ms);
    r.working = r.looking = false;
    r.Run(3s);
    r.working = r.looking = true;
    CHECK(r.RunToEnd(1s) > 0);
    CHECK_EQ(r.shown.back().number, 59);
    CHECK(r.Balanced());
}

TEST_CASE("playback: decoding that is always too slow still shows two pictures a second")
{
    for (const int soundFrames : {FramesOf(300), 0})
        for (const Time slow : {60ms, 110ms, 199ms, 240ms, 450ms}) // for one picture, of 33 ms
        {
            Rig r({300, soundFrames}, false, kRate * 20);
            REQUIRE(r.playback);
            r.working = false;
            Time last = r.clock.Now();
            Time longest{};
            for (Time t{}; t < 8s; t += slow)
            {
                r.looking = false; // the game looks only once a while, but it must still get the picture
                r.Run(slow - 1ms);
                r.looking = true;
                const std::size_t before = r.shown.size();
                r.Run(1ms);
                if (r.shown.size() > before)
                {
                    longest = std::max(longest, r.clock.Now() - last);
                    last = r.clock.Now();
                }
                r.ReadOne();
            }
            // One wait may be longer: the first late picture could also come from a single stall.
            CHECK(r.shown.size() >= 14);
            CHECK(longest <= 500ms + 2 * slow);
            CHECK(r.playback->GetNumbers().largestDelay > 30ms);
        }
}

TEST_CASE("playback: a late picture that is kept waits until the game looks")
{
    Rig r({300, FramesOf(300)}, false, kRate * 20);
    REQUIRE(r.playback);
    r.working = r.looking = false;
    for (int i = 1; i <= 130; ++i) // a picture is read in 60 ms, and the game looks every 240 ms
    {
        r.Run(60ms);
        r.ReadOne();
        if (i % 4 == 0)
            r.Look();
    }
    CHECK(r.shown.size() >= 14); // in 7.8 seconds
}

TEST_CASE("playback: paused while it is behind, however long")
{
    for (const int soundFrames : {FramesOf(120), 0})
    {
        Rig r({120, soundFrames}, false, kRate * 3 / 2);
        REQUIRE(r.playback);
        r.working = false;
        r.Run(1s);
        r.playback->Pause();
        r.shown.clear();
        // Reading goes on slowly during the pause: a picture in 100 ms, so it takes three seconds to get there.
        for (int i = 0; i < 60; ++i)
        {
            r.Run(50ms);
            r.playback->Step();
        }
        r.working = true;
        r.Run(1s);
        // Only the picture of the moment of the pause was due, and the time did not move.
        REQUIRE(r.shown.size() == 1);
        CHECK_EQ(r.shown[0].number, 29);
        r.playback->Resume();
        r.Run(5ms);
        CHECK_EQ(r.shown.back().number, 30);
        CHECK(Near(r.RunToEnd(8s), 120 * kPeriodMs + 4000, 5));
    }
}

TEST_CASE("playback: pause and resume")
{
    for (const int soundFrames : {FramesOf(60), 0})
    {
        Rig r({60, soundFrames});
        REQUIRE(r.playback);
        r.Run(700ms);
        const std::size_t before = r.shown.size();
        r.playback->Pause();
        r.playback->Pause();
        CHECK(!r.sound.running);
        CHECK(!r.playback->PictureDue());
        r.Run(5s);
        CHECK_EQ(r.shown.size(), before);
        r.playback->Resume();
        r.playback->Resume();
        CHECK_EQ(r.sound.running, soundFrames > 0);
        CHECK(Near(r.RunToEnd(5s), 60 * kPeriodMs + 5000, 3));
        CHECK_EQ(r.shown.size(), std::size_t{60});
        CHECK(r.NoneLeftOut(60));
        CHECK_EQ(r.playback->GetNumbers().dropped, 0);
        CHECK_EQ(r.sound.missed, std::size_t{0});
    }
}

TEST_CASE("playback: paused before its first picture")
{
    FakeClock clock;
    FakeSound sound;
    std::string error;
    Options options;
    options.clock = &clock;
    options.sound = &sound;
    const auto p = Playback::Open(std::make_unique<FakeSource>(FakeMovie{30, FramesOf(30)}), options, error);
    REQUIRE(p);
    p->Pause();
    CHECK(p->PictureDue()); // something to show meanwhile
    CHECK_EQ(NumberOf(p->TakePicture()), 0);
    CHECK_EQ(sound.starts, 0);
    p->Resume();
    CHECK_EQ(sound.starts, 1);
}

TEST_CASE("playback: loop without sound")
{
    Rig r({30}, true);
    REQUIRE(r.playback);
    r.Run(3500ms);
    CHECK_EQ(r.shown.size(), std::size_t{105});
    CHECK(r.NoneLeftOut(30));
    CHECK(r.OnTime(2));
    CHECK(!r.playback->Finished());
    CHECK_EQ(r.playback->GetNumbers().dropped, 0);
    CHECK(!r.spun);
}

TEST_CASE("playback: loop with sound")
{
    // As long as the pictures, and a little shorter and longer: the sound has no gap.
    for (const int off : {0, -700, 700})
    {
        const int length = FramesOf(45) + off;
        Rig r({45, length}, true);
        REQUIRE(r.playback);
        r.Run(6s);
        CHECK(WithoutGap(r.sound.Heard(), length));
        CHECK_EQ(r.sound.missed, std::size_t{0});
        CHECK(r.OnTime(2));
        CHECK(r.playback->GetNumbers().dropped <= 4);
        CHECK(r.shown.size() >= 175);
        CHECK(!r.playback->Finished());
        CHECK(!r.spun);
    }
}

TEST_CASE("playback: a loop whose sound has another length keeps to the pictures")
{
    for (const int length : {FramesOf(45) / 2, FramesOf(45) * 2})
    {
        Rig r({45, length}, true);
        REQUIRE(r.playback);
        r.Run(6s);
        CHECK(r.NoneLeftOut(45));
        CHECK(r.OnTime(2));
        CHECK_EQ(r.sound.missed, std::size_t{0});
        // The second pass starts with the first sample again.
        const std::vector<std::int16_t> heard = r.sound.Heard();
        const std::size_t second = static_cast<std::size_t>(FramesOf(45)) + 1;
        REQUIRE(heard.size() > second + 100);
        CHECK_EQ(heard[second], SampleAt(0));
        CHECK_EQ(heard[second + 99], SampleAt(99));
        CHECK_EQ(heard[second - 2], length > FramesOf(45) ? SampleAt(static_cast<std::int64_t>(second) - 2) : 0);
        CHECK(!r.spun);
    }
}

TEST_CASE("playback: a very short loop")
{
    for (const int soundFrames : {FramesOf(1), 0})
    {
        Rig r({1, soundFrames}, true);
        REQUIRE(r.playback);
        r.Run(1s);
        CHECK(r.shown.size() >= 29);
        CHECK(!r.spun);
    }
}

TEST_CASE("playback: sound that is longer or shorter than the pictures")
{
    Rig longer({30, FramesOf(45)});
    REQUIRE(longer.playback);
    CHECK(Near(longer.RunToEnd(5s), 45 * kPeriodMs, 3));
    CHECK_EQ(longer.shown.size(), std::size_t{30});
    CHECK_EQ(longer.sound.Heard().size(), static_cast<std::size_t>(FramesOf(45)));

    Rig shorter({45, FramesOf(15)});
    REQUIRE(shorter.playback);
    CHECK(Near(shorter.RunToEnd(5s), 45 * kPeriodMs, 3));
    CHECK_EQ(shorter.shown.size(), std::size_t{45});
    CHECK(shorter.OnTime(2));
}

TEST_CASE("playback: the last picture stays for its full time")
{
    Rig r({30});
    REQUIRE(r.playback);
    r.Run(970ms); // the last one is due at 967.6 ms and ends at 1001.0 ms
    CHECK_EQ(r.shown.back().number, 29);
    CHECK(!r.playback->Finished());
    r.Run(30ms);
    CHECK(!r.playback->Finished());
    r.Run(2ms);
    CHECK(r.playback->Finished());
}

TEST_CASE("playback: a file that breaks off halfway")
{
    for (const int soundFrames : {FramesOf(90), 0})
    {
        Rig r({90, soundFrames, 45, 20000});
        REQUIRE(r.playback);
        CHECK(Near(r.RunToEnd(5s), 45 * kPeriodMs, 3));
        CHECK_EQ(r.shown.size(), std::size_t{45});
        CHECK(r.NoneLeftOut(90));
        CHECK_EQ(r.playback->Problem(), std::string("breaks off"));
        CHECK(!r.sound.running);
        CHECK(r.Balanced());
    }
}

TEST_CASE("playback: a loop that breaks off starts again")
{
    for (const int soundFrames : {FramesOf(90), 0})
    {
        Rig r({90, soundFrames, 45, 20000}, true);
        REQUIRE(r.playback);
        r.Run(5s);
        CHECK(r.NoneLeftOut(45));
        CHECK(r.OnTime(2));
        CHECK(r.shown.size() >= 145);
        CHECK(!r.playback->Finished());
        CHECK_EQ(r.playback->Problem(), std::string("breaks off")); // said once
        CHECK(!r.spun);
    }
}

TEST_CASE("playback: how long the movie takes by what the file says")
{
    Facts facts;
    facts.width = 64;
    facts.height = 48;
    facts.rateNum = 2997;
    facts.rateDen = 100;
    CHECK(PossibleFacts(facts) && LengthByFacts(facts) == Time(0));
    facts.frames = 2997;
    CHECK(LengthByFacts(facts) == 100s);
    // The largest number a file can hold, with the slowest pictures: more than a Time can.
    facts.frames = INT64_MAX;
    facts.rateNum = 1;
    facts.rateDen = 10;
    CHECK(PossibleFacts(facts) && LengthByFacts(facts) == Time(1'000'000'000'000'000'000));
}

TEST_CASE("playback: a file without a good picture")
{
    Rig r({90, 0, 0});
    CHECK(!r.playback);
    CHECK_EQ(r.error, std::string("no picture in it: breaks off"));
}

TEST_CASE("playback: a sound output that takes nothing for a while")
{
    Rig r({60, FramesOf(60)});
    REQUIRE(r.playback);
    r.Run(500ms);
    r.sound.taking = false;
    r.Run(200ms); // it still had 93 ms
    const std::size_t before = r.shown.size();
    r.Run(800ms);
    CHECK_EQ(r.shown.size(), before); // the picture waits with the sound
    CHECK(!r.playback->Finished());
    r.sound.taking = true;
    CHECK(r.RunToEnd(5s) > 0);
    CHECK_EQ(r.shown.size(), std::size_t{60});
    CHECK(r.OnTime(2));
    CHECK_EQ(r.playback->Problem(), std::string());
    CHECK(!r.spun);
}

TEST_CASE("playback: a sound output that stops for good")
{
    for (const bool taking : {true, false}) // it still takes samples, or not even that
        for (const bool loop : {false, true})
        {
            Rig r({90, FramesOf(90)}, loop);
            REQUIRE(r.playback);
            r.Run(1s);
            r.sound.stuck = true;
            r.sound.taking = taking;
            const std::size_t before = r.shown.size();
            r.Run(990ms);
            CHECK(r.shown.size() <= before + 1);
            r.Run(1s); // a second later it goes on where it was, at its own speed
            CHECK(r.shown.size() >= before + 28);
            CHECK(r.shown.size() <= before + 31);
            CHECK(r.NoneLeftOut(90));
            CHECK(!r.playback->Problem().empty());
            if (loop)
            {
                r.Run(6s);
                CHECK(r.NoneLeftOut(90));
                CHECK(r.shown.size() >= 230);
                CHECK(!r.playback->Finished());
            }
            else
            {
                CHECK(Near(r.RunToEnd(5s), 90 * kPeriodMs + 1000, 5));
                CHECK_EQ(r.shown.size(), std::size_t{90});
            }
            CHECK_EQ(r.playback->GetNumbers().dropped, 0);
            CHECK(!r.spun);
        }
}

TEST_CASE("playback: a sound output that never starts")
{
    Rig r({60, FramesOf(60)});
    REQUIRE(r.playback);
    r.sound.stuck = true;
    CHECK(Near(r.RunToEnd(5s), 60 * kPeriodMs + 1000, 5));
    CHECK_EQ(r.shown.size(), std::size_t{60});
    CHECK(r.playback->GetNumbers().soundSeconds == 0);
}

TEST_CASE("playback: the sound leads again when a stopped output moves")
{
    for (const bool taking : {true, false})
    {
        Rig r({300, FramesOf(300)});
        REQUIRE(r.playback);
        r.Run(1s);
        for (int round = 0; round < 2; ++round) // also a second time
        {
            r.sound.stuck = true;
            r.sound.taking = taking;
            r.Run(3s);
            r.sound.stuck = false;
            r.sound.taking = true;
            const std::size_t before = r.shown.size();
            // At most what the output still had, 93 ms, before the picture goes on.
            r.Run(200ms);
            CHECK(r.shown.size() >= before + 2);
            CHECK(r.shown.size() <= before + 7);
        }
        // What is heard now belongs to the picture that is seen now.
        r.Run(300ms);
        const std::vector<std::int16_t> heard = r.sound.Heard();
        REQUIRE(!heard.empty());
        std::int64_t at = heard.back() - 1;
        while (at + 15000 < r.shown.back().time.count() * kRate / 1'000'000'000)
            at += 30000; // the numbers of the samples start again after that many
        const double off = static_cast<double>(at) * 1000 / kRate - Ms(r.shown.back().time);
        CHECK(off >= -2 && off <= kPeriodMs + 2);
        CHECK_EQ(r.playback->GetNumbers().dropped, 0);
        CHECK(r.NoneLeftOut(300));
        // Each stop of three seconds held the movie up for one.
        CHECK(Near(r.RunToEnd(10s), 300 * kPeriodMs + 2000, 200));
        CHECK(!r.spun);
    }
}

TEST_CASE("playback: a pause does not count for a sound output that stands still")
{
    Rig r({90, FramesOf(90)});
    REQUIRE(r.playback);
    r.Run(500ms);
    r.sound.stuck = true;
    r.Run(600ms);
    r.playback->Pause();
    const std::size_t before = r.shown.size();
    r.Run(5s);
    CHECK_EQ(r.shown.size(), before);
    r.playback->Resume();
    r.Run(390ms);
    CHECK_EQ(r.shown.size(), before);
    r.Run(100ms); // now it stood still for a second
    CHECK(r.shown.size() >= before + 2);
    r.playback->Pause();
    const std::size_t later = r.shown.size();
    r.Run(5s);
    CHECK_EQ(r.shown.size(), later);
    r.playback->Resume();
    CHECK(Near(r.RunToEnd(5s), 90 * kPeriodMs + 11000, 5));
    CHECK(r.NoneLeftOut(90));
}

TEST_CASE("playback: a sound output that takes nothing at first")
{
    FakeClock clock;
    FakeSound sound;
    sound.taking = false;
    std::string error;
    Options options;
    options.sound = &sound;
    options.clock = &clock;
    const auto p = Playback::Open(std::make_unique<FakeSource>(FakeMovie{30, FramesOf(30)}), options, error);
    REQUIRE(p);
    CHECK(p->PictureDue());
    p->TakePicture();
    int steps = 0;
    while (p->Step() == Playback::Work::Again && steps < 1000)
        ++steps;
    CHECK(steps < 1000);
    clock.Advance(1s);
    CHECK(!p->PictureDue());
    clock.Advance(40ms); // and then the timer takes over
    CHECK(p->PictureDue());
}
