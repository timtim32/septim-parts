// The thread around the rules. The clock is made up; the tests only yield until the other thread got there.
#include "Check.h"
#include "Fakes.h"

#include <memory>
#include <thread>

using namespace septim::movie;
using namespace std::chrono_literals;

namespace
{
struct Opened
{
    FakeClock clock;
    FakeSound sound;
    std::atomic<bool> alive{false};
    std::unique_ptr<Movie> movie;
    std::string error;

    explicit Opened(const FakeMovie& what, bool loop = false)
    {
        Options options;
        options.loop = loop;
        options.sound = &sound;
        options.clock = &clock;
        movie = Movie::Open(std::make_unique<FakeSource>(what, &alive), options, error);
    }

    void Play(Time time)
    {
        for (Time t{}; t < time; t += 4ms)
        {
            clock.Advance(4ms);
            sound.Advance(4ms);
            if (movie->PictureDue())
                movie->TakePicture();
            std::this_thread::yield();
        }
    }

    // Lets the other thread go on until something is true; gives up after ten seconds of a hanging program.
    template <typename F> bool Until(F&& done)
    {
        const auto limit = std::chrono::steady_clock::now() + 10s;
        while (!done())
        {
            if (std::chrono::steady_clock::now() > limit)
                return false;
            Play(4ms);
        }
        return true;
    }
};

const FakeMovie kWithSound{60, 60 * 100 * kRate / 2997};
const FakeMovie kSilent{60};
} // namespace

TEST_CASE("movie: plays to the end")
{
    for (const FakeMovie& what : {kWithSound, kSilent})
    {
        Opened o(what);
        REQUIRE(o.movie);
        CHECK_EQ(o.movie->GetFacts().frames, 60);
        CHECK(o.Until([&] { return o.movie->Finished(); }));
        const Numbers n = o.movie->GetNumbers();
        CHECK_EQ(n.decoded, 60);
        CHECK_EQ(n.shown + n.dropped, 60);
        CHECK_EQ(o.movie->Problem(), std::string());
    }
}

TEST_CASE("movie: close at every stage")
{
    for (const FakeMovie& what : {kWithSound, kSilent})
        for (const bool loop : {false, true})
        {
            {
                Opened o(what, loop); // right after opening
                REQUIRE(o.movie);
                o.movie.reset();
                CHECK(!o.alive);
                CHECK_EQ(o.sound.starts, 0);
            }
            {
                Opened o(what, loop); // with the first picture
                o.movie->TakePicture();
                o.movie.reset();
                CHECK(!o.alive);
                CHECK(!o.sound.running);
            }
            for (int i = 0; i < 50; ++i) // while it decodes, now here and now there
            {
                Opened o(what, loop);
                o.Play(i * 7ms);
                o.movie.reset();
                CHECK(!o.alive);
                CHECK(!o.sound.running);
            }
            {
                Opened o(what, loop); // paused, and resumed
                o.Play(200ms);
                o.movie->Pause();
                o.movie.reset();
                CHECK(!o.alive);
                Opened o2(what, loop);
                o2.movie->Pause();
                o2.movie->TakePicture();
                o2.movie->Resume();
                o2.movie.reset();
                CHECK(!o2.alive);
                CHECK(!o2.sound.running);
            }
        }
    Opened o(kWithSound); // after the end
    CHECK(o.Until([&] { return o.movie->Finished(); }));
    o.movie.reset();
    CHECK(!o.alive);
}

TEST_CASE("movie: a second one, open and paused, is left alone")
{
    Opened background(kSilent, true);
    REQUIRE(background.movie);
    background.Play(300ms);
    background.movie->Pause();
    {
        Opened front(kWithSound);
        front.Play(500ms);
        background.clock.Advance(500ms);
    }
    // The first picture was taken after 4 ms, so 296 ms have passed: pictures 0 to 8 were due, the last one at 267 ms.
    // The other thread may still have some of them to read. It stops with three more ahead, whatever the clock does.
    CHECK(background.Until([&] { return background.movie->GetNumbers().decoded >= 12; }));
    background.Play(1s);
    const std::int64_t shown = background.movie->GetNumbers().shown;
    CHECK_EQ(background.movie->GetNumbers().decoded, 12);
    CHECK_EQ(shown + background.movie->GetNumbers().dropped, 9);
    CHECK(!background.movie->PictureDue());
    CHECK_EQ(NumberOf(background.movie->TakePicture()), 8);
    background.movie->Resume();
    CHECK(background.Until([&] { return background.movie->GetNumbers().shown > shown + 100; }));
}

TEST_CASE("movie: what cannot be opened")
{
    Opened empty({0});
    CHECK(!empty.movie);
    CHECK(!empty.error.empty());
    CHECK(!empty.alive);
    std::string error;
    CHECK(!Movie::Open(nullptr, {}, error));
    CHECK(!error.empty());
    error = "why the file did not open";
    CHECK(!Movie::Open(nullptr, {}, error));
    CHECK_EQ(error, std::string("why the file did not open"));
}
