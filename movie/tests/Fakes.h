// A made-up movie, sound output and clock. Nothing here waits.
#ifndef SEPTIM_MOVIE_FAKES_H
#define SEPTIM_MOVIE_FAKES_H

#include "septim/movie/Movie.h"
#include "septim/movie/Source.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <vector>

namespace septim::movie
{
constexpr int kRate = 44100;

class FakeClock : public Clock
{
public:
    Time Now() const override { return Time(now_.load()); }
    void Advance(Time t) { now_ += t.count(); }

private:
    std::atomic<std::int64_t> now_{123'456'789'000};
};

// Each picture holds its number in its first pixel. Each sample holds its place in the file, never 0: silence is.
struct FakeMovie
{
    int pictures = 90;
    int soundFrames = 0; // 0: no sound track
    int breakAt = -1;    // the picture that cannot be read any more
    int soundLead = 0;   // frames of sound that a broken file still has after its last good picture
};

inline std::int16_t SampleAt(std::int64_t frame) { return static_cast<std::int16_t>(frame % 30000 + 1); }

class FakeSource : public Source
{
public:
    explicit FakeSource(const FakeMovie& movie, std::atomic<bool>* alive = nullptr) : movie_(movie), alive_(alive)
    {
        facts_.width = 18;
        facts_.height = 4;
        facts_.frames = movie.pictures;
        facts_.rateNum = 2997;
        facts_.rateDen = 100;
        facts_.sound = movie.soundFrames > 0;
        facts_.soundRate = facts_.sound ? kRate : 0;
        facts_.soundChannels = facts_.sound ? 2 : 0;
        soundEnd_ = movie.soundFrames;
        if (movie.breakAt >= 0)
            soundEnd_ = std::min(soundEnd_, static_cast<int>(movie.breakAt * 100LL * kRate / 2997) + movie.soundLead);
        if (alive_)
            *alive_ = true;
    }
    ~FakeSource() override
    {
        if (alive_)
            *alive_ = false;
    }

    const Facts& GetFacts() const override { return facts_; }
    void IgnoreSound() override { ignoreSound = true; }

    Read ReadPicture(Time& time) override
    {
        again_ = !again_;
        if (again_)
            return Read::Again;
        if (next_ == movie_.breakAt || next_ == movie_.pictures)
        {
            const bool broken = next_ == movie_.breakAt;
            next_ = 0;
            return broken ? Read::Broken : Read::End;
        }
        time = Time(next_ * 100'000'000'000LL / 2997);
        last_ = next_++;
        return Read::Got;
    }

    void CopyPicture(std::uint8_t* pixels, int rowBytes) override
    {
        for (int y = 0; y < facts_.height; ++y)
            std::memset(pixels + y * rowBytes, 0xff, static_cast<std::size_t>(facts_.width) * 4);
        std::memcpy(pixels, &last_, sizeof last_);
        ++copied;
    }

    Read ReadSound(std::int16_t* samples, std::size_t room, std::size_t& frames) override
    {
        if (soundNext_ >= soundEnd_)
        {
            soundNext_ = 0;
            return movie_.breakAt >= 0 ? Read::Broken : Read::End;
        }
        frames = std::min({room, std::size_t{960}, static_cast<std::size_t>(soundEnd_ - soundNext_)});
        for (std::size_t i = 0; i < frames; ++i, ++soundNext_)
        {
            samples[2 * i] = SampleAt(soundNext_);
            samples[2 * i + 1] = static_cast<std::int16_t>(-samples[2 * i]);
        }
        return Read::Got;
    }

    std::string Problem() const override { return movie_.breakAt >= 0 ? "breaks off" : ""; }

    bool ignoreSound = false;
    int copied = 0;

private:
    const FakeMovie movie_;
    std::atomic<bool>* alive_;
    Facts facts_;
    int next_ = 0;
    int last_ = -1;
    int soundNext_ = 0;
    int soundEnd_ = 0;
    bool again_ = false;
};

inline int NumberOf(const Picture& picture)
{
    int n = -1;
    if (picture.pixels)
        std::memcpy(&n, picture.pixels, sizeof n);
    return n;
}

class FakeSound : public SoundOutput
{
public:
    explicit FakeSound(std::size_t room = 4096) : room_(room) {}

    bool Open(int rate, int channels) override
    {
        std::lock_guard lock(mutex_);
        ++opened;
        rate_ = rate;
        channels_ = static_cast<std::size_t>(channels);
        return works;
    }
    std::size_t Take(const std::int16_t* samples, std::size_t frames) override
    {
        std::lock_guard lock(mutex_);
        if (!taking)
            return 0;
        const std::size_t n = std::min(frames, room_ - (taken_ - played_));
        for (std::size_t i = 0; i < n; ++i)
            all_.push_back(samples[i * channels_]);
        taken_ += n;
        return n;
    }
    std::int64_t Played() override
    {
        std::lock_guard lock(mutex_);
        return static_cast<std::int64_t>(played_);
    }
    void Start() override
    {
        std::lock_guard lock(mutex_);
        running = true;
        ++starts;
    }
    void Stop() override
    {
        std::lock_guard lock(mutex_);
        running = false;
        ++stops;
    }

    void Advance(Time t)
    {
        std::lock_guard lock(mutex_);
        if (!running || stuck)
            return;
        rest_ += t.count() * rate_;
        const std::size_t want = static_cast<std::size_t>(rest_ / 1'000'000'000);
        rest_ %= 1'000'000'000;
        const std::size_t n = std::min(want, taken_ - played_);
        played_ += n;
        missed += want - n;
    }

    // The samples heard so far, of the first channel.
    std::vector<std::int16_t> Heard()
    {
        std::lock_guard lock(mutex_);
        return {all_.begin(), all_.begin() + static_cast<std::ptrdiff_t>(played_)};
    }

    bool works = true;
    bool taking = true;
    bool running = false;
    bool stuck = false; // plays nothing, whatever it has
    int opened = 0;
    int starts = 0;
    int stops = 0;
    std::size_t missed = 0; // frames the device ran dry

private:
    std::mutex mutex_;
    const std::size_t room_;
    int rate_ = kRate;
    std::size_t channels_ = 2;
    std::size_t taken_ = 0;
    std::size_t played_ = 0;
    std::int64_t rest_ = 0;
    std::vector<std::int16_t> all_;
};
} // namespace septim::movie

#endif
