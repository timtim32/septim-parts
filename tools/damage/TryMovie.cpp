// Damaged movies, from those that the ffmpeg program makes for the tests of the movie part.
#include "Playback.h"
#include "PossibleFacts.h"
#include "Reader.h"
#include "septim/movie/OpenFile.h"

extern "C"
{
#include <libavutil/log.h>
}

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace damage
{
namespace
{
using namespace septim::movie;

std::vector<Good> Files()
{
    av_log_set_level(AV_LOG_QUIET);
    std::vector<Good> files;
    for (const char* name : {"stereo.avi", "mono.avi", "ac3.avi", "silent.avi"})
    {
        std::ifstream in(std::filesystem::u8path(SEPTIM_TEST_MEDIA) / name, std::ios::binary);
        files.push_back({name, Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>())});
    }
    return files;
}

void Pictures(Source& source, Answer& answer)
{
    const Facts facts = source.GetFacts();
    const int rowBytes = (facts.width * 4 + 63) / 64 * 64;
    std::vector<std::uint8_t> memory(static_cast<std::size_t>(rowBytes) * static_cast<std::size_t>(facts.height) + 64);
    std::uint8_t* const pixels = memory.data() + (64 - reinterpret_cast<std::uintptr_t>(memory.data()) % 64) % 64;
    Time before(-1);
    // Each step reads something of a file of a few hundred kilobytes, so it never needs more of them than this.
    for (int steps = 0; steps < 100000; ++steps)
    {
        Time time{};
        const Read read = source.ReadPicture(time);
        if (read == Read::Got)
        {
            if (time <= before)
                answer.Wrong("a picture that is not later than the one before");
            if (time - before > std::chrono::minutes(11))
                answer.Wrong("a picture that comes far too late");
            before = time;
            source.CopyPicture(pixels, rowBytes);
        }
        else if (read == Read::Broken && source.Problem().empty())
            return answer.Wrong("broken without a reason");
        else if (read != Read::Again)
            return;
    }
    answer.Wrong("no end of pictures");
}

void Sound(Source& source, Answer& answer)
{
    const Facts facts = source.GetFacts();
    std::vector<std::int16_t> samples(4096 * static_cast<std::size_t>(facts.soundChannels));
    std::size_t all = 0;
    const std::size_t most = static_cast<std::size_t>(facts.soundRate) * 3600;
    while (all <= most)
    {
        std::size_t frames = 0;
        const Read read = source.ReadSound(samples.data(), 4096, frames);
        if (read == Read::Got)
            all += frames;
        else if (read != Read::Again)
            return;
    }
    answer.Wrong("more than an hour of sound in a file of two seconds");
}

class HandClock : public Clock
{
public:
    Time Now() const override { return now; }
    Time now = std::chrono::seconds(100);
};

// Hears what it took at the pace of the clock.
class HandSound : public SoundOutput
{
public:
    bool Open(int rate, int) override
    {
        rate_ = rate;
        return true;
    }
    std::size_t Take(const std::int16_t*, std::size_t frames) override
    {
        const std::size_t room = static_cast<std::size_t>(rate_ / 10 + 1);
        const std::size_t taken = std::min(frames, room - std::min(room, waiting_));
        waiting_ += taken;
        return taken;
    }
    std::int64_t Played() override { return played_; }
    void Start() override { runs_ = true; }
    void Stop() override { runs_ = false; }
    void Go(Time by)
    {
        if (!runs_)
            return;
        const std::size_t heard = std::min(waiting_, static_cast<std::size_t>(by.count() * rate_ / 1'000'000'000));
        waiting_ -= heard;
        played_ += static_cast<std::int64_t>(heard);
    }

private:
    int rate_ = 0;
    bool runs_ = false;
    std::size_t waiting_ = 0;
    std::int64_t played_ = 0;
};

// As the game plays it, but without waiting.
void Play(std::unique_ptr<Source> source, bool loop, Answer& answer)
{
    HandClock clock;
    HandSound sound;
    Options options;
    options.clock = &clock;
    options.sound = &sound;
    options.loop = loop;
    std::string error;
    const std::unique_ptr<Playback> playback = Playback::Open(std::move(source), options, error);
    if (!playback)
    {
        if (error.empty())
            answer.Wrong("it cannot be played, without a reason");
        return;
    }
    for (int looks = 0; looks < 3000 && !playback->Finished(); ++looks)
    {
        int steps = 0;
        while (playback->Step() == Playback::Work::Again)
            if (++steps > 200000)
                return answer.Wrong("the reading never rests");
        if (playback->PictureDue() && !playback->TakePicture().pixels)
            answer.Wrong("a picture without pixels");
        const Time by = std::chrono::milliseconds(33);
        clock.now += by;
        sound.Go(by);
    }
}

void Try(const std::string&, const std::uint8_t* bytes, std::size_t size, Chance& chance, Answer& answer)
{
    const std::filesystem::path path = std::filesystem::u8path(SEPTIM_TEST_MEDIA) / "damaged.avi";
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes), static_cast<std::streamsize>(size));
    answer.Begin();
    std::string error;
    std::unique_ptr<Source> source = OpenFile(path, error);
    answer.Said(source != nullptr, error);
    if (!source)
        return;
    const Facts facts = source->GetFacts();
    if (!PossibleFacts(facts) ||
        (facts.sound && (facts.soundRate < 1 || facts.soundChannels < 1 || facts.soundChannels > 2)))
        return answer.Wrong("facts that make no sense");
    if (chance.OneIn(2))
        return Play(std::move(source), chance.OneIn(2), answer);
    // Twice, as a loop does.
    for (int round = 0; round < 2; ++round)
    {
        if (facts.sound && chance.OneIn(2))
            Sound(*source, answer);
        Pictures(*source, answer);
        if (facts.sound)
            Sound(*source, answer);
    }
}
} // namespace

// What FFmpeg asks for itself is not counted, only what the part asks for.
const Reader MOVIE{"movie", 100000, 4, Files, Try};
} // namespace damage
