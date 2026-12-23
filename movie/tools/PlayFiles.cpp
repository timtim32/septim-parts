// septim_play_movie [--loop N] <file>...
// Plays movies without a window, as fast as they decode, and says for each what is in it and what came out. The result
// is 1 if one of them cannot be played or breaks off.
#include "Playback.h"
#include "septim/movie/OpenFile.h"

extern "C"
{
#include <libavutil/log.h>
}

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace septim::movie;

namespace
{
class StepClock : public Clock
{
public:
    Time Now() const override { return now; }
    Time now{};
};

// Plays by the same clock, and hears nothing.
class StepSound : public SoundOutput
{
public:
    bool Open(int rate, int) override
    {
        rate_ = rate;
        return true;
    }
    std::size_t Take(const std::int16_t*, std::size_t frames) override
    {
        const std::size_t n = std::min(frames, static_cast<std::size_t>(rate_ / 5 - (taken_ - played_)));
        taken_ += static_cast<std::int64_t>(n);
        return n;
    }
    std::int64_t Played() override { return played_; }
    void Start() override { running_ = true; }
    void Stop() override { running_ = false; }

    void Advance(Time t)
    {
        if (!running_)
            return;
        rest_ += t.count() * rate_;
        played_ = std::min(taken_, played_ + rest_ / 1'000'000'000);
        rest_ %= 1'000'000'000;
    }

private:
    bool running_ = false;
    std::int64_t rate_ = 1;
    std::int64_t taken_ = 0;
    std::int64_t played_ = 0;
    std::int64_t rest_ = 0;
};

double Seconds(Time t) { return static_cast<double>(t.count()) / 1e9; }

bool Play(const char* name, int passes)
{
    const Time begin = std::chrono::steady_clock::now().time_since_epoch();
    StepClock clock;
    StepSound sound;
    Options options;
    options.loop = passes > 1;
    options.sound = &sound;
    options.clock = &clock;

    std::string error;
    std::unique_ptr<Playback> movie;
    std::unique_ptr<Source> source = OpenFile(std::filesystem::path(name), error);
    if (source)
        movie = Playback::Open(std::move(source), options, error);
    if (!movie)
    {
        std::printf("%s: cannot play this: %s\n", name, error.c_str());
        return false;
    }

    const Facts& f = movie->GetFacts();
    const Time step(std::int64_t{250'000'000} * f.rateDen / f.rateNum);
    while (!movie->Finished() && (passes == 1 || movie->GetNumbers().shown < f.frames * passes))
    {
        while (movie->Step() == Playback::Work::Again)
        {
        }
        if (movie->PictureDue())
            movie->TakePicture();
        clock.now += step;
        sound.Advance(step);
    }

    const Numbers n = movie->GetNumbers();
    const std::string problem = movie->Problem();
    std::printf("%s: %dx%d, %.2f a second, ", name, f.width, f.height, static_cast<double>(f.rateNum) / f.rateDen);
    if (f.sound)
        std::printf("sound %d Hz %s, ", f.soundRate, f.soundChannels == 1 ? "mono" : "stereo");
    else
        std::printf("no sound, ");
    std::printf("%lld frames in the file, %lld decoded, %lld shown, %lld dropped, %.2f s of sound, %s (%.2f s)\n",
                static_cast<long long>(f.frames), static_cast<long long>(n.decoded), static_cast<long long>(n.shown),
                static_cast<long long>(n.dropped), n.soundSeconds,
                problem.empty() ? "no error" : ("error: " + problem).c_str(),
                Seconds(std::chrono::steady_clock::now().time_since_epoch() - begin));
    return problem.empty();
}
} // namespace

int main(int argc, char** argv)
{
    int first = 1;
    int passes = 1;
    if (argc > 2 && std::strcmp(argv[1], "--loop") == 0)
    {
        passes = std::atoi(argv[2]);
        first = 3;
    }
    if (first >= argc || passes < 1)
    {
        std::printf("septim_play_movie [--loop N] <file>...\n");
        return 2;
    }
    av_log_set_level(AV_LOG_QUIET);
    bool good = true;
    for (int i = first; i < argc; ++i)
        good = Play(argv[i], passes) && good;
    return good ? 0 : 1;
}
