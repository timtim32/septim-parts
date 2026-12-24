// Damaged movies, from those that the ffmpeg program makes for the tests of the movie part.
#include "Reader.h"
#include "septim/movie/OpenFile.h"

extern "C"
{
#include <libavutil/log.h>
}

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
    const int rowBytes = (facts.width * 4 + 63) & ~63;
    std::vector<std::uint8_t> memory(static_cast<std::size_t>(rowBytes) * static_cast<std::size_t>(facts.height) + 64);
    std::uint8_t* const pixels = memory.data() + (64 - reinterpret_cast<std::uintptr_t>(memory.data()) % 64) % 64;
    Time before(-1);
    // A step of the file gives at most one picture, and a file of a few hundred kilobytes has no more steps than this.
    for (int steps = 0; steps < 100000; ++steps)
    {
        Time time{};
        const Read read = source.ReadPicture(time);
        if (read == Read::Got)
        {
            if (time <= before)
                answer.Wrong("a picture that is not later than the one before");
            if (time - before > std::chrono::minutes(1))
                answer.Wrong("a picture that comes " +
                             std::to_string(std::chrono::duration<double>(time - before).count()) + " s later");
            before = time;
            source.CopyPicture(pixels, rowBytes);
        }
        else if (read == Read::Broken)
        {
            if (source.Problem().empty())
                answer.Wrong("broken without a reason");
            return;
        }
        else if (read == Read::End)
            return;
    }
    answer.Wrong("no end of pictures");
}

void Sound(Source& source, Answer& answer)
{
    const Facts facts = source.GetFacts();
    std::vector<std::int16_t> samples(4096 * static_cast<std::size_t>(facts.soundChannels));
    std::size_t all = 0;
    for (int steps = 0; steps < 200000; ++steps)
    {
        std::size_t frames = 0;
        const Read read = source.ReadSound(samples.data(), 4096, frames);
        if (read == Read::Got)
        {
            all += frames;
            // The files take two seconds. What is damaged may take longer, but not without end.
            if (all / static_cast<std::size_t>(facts.soundRate) > 3600)
                return answer.Wrong("more than an hour of sound");
        }
        else if (read != Read::Again)
            return;
    }
    answer.Wrong("no end of sound");
}

void Try(const std::string&, const std::uint8_t* bytes, std::size_t size, Chance& chance, Answer& answer)
{
    const std::filesystem::path path = std::filesystem::u8path(SEPTIM_TEST_MEDIA) / "damaged.avi";
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes), static_cast<std::streamsize>(size));
    answer.Begin();
    std::string error;
    const std::unique_ptr<Source> source = OpenFile(path, error);
    answer.Said(source != nullptr, error);
    if (!source)
        return;
    const Facts facts = source->GetFacts();
    if (facts.width < 1 || facts.height < 1 || facts.rateNum < 1 || facts.rateDen < 1 ||
        (facts.sound && (facts.soundRate < 1 || facts.soundChannels < 1 || facts.soundChannels > 2)))
        return answer.Wrong("facts that make no sense");
    if (std::int64_t{facts.width} * facts.height > 8192 * 8192)
        return answer.Wrong("a picture of " + std::to_string(facts.width) + " by " + std::to_string(facts.height));
    if (!facts.sound)
        source->IgnoreSound();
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
