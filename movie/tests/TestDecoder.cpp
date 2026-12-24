// The decoder on small files that FFmpeg's own program made just before (movie/CMakeLists.txt). Each is 64x48, two
// seconds of 29.97 pictures: red above and blue below, with a tone of 441 Hz.
#include "Check.h"
#include "septim/movie/OpenFile.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

using namespace septim::movie;

namespace
{
const std::filesystem::path kMedia = std::filesystem::u8path(SEPTIM_TEST_MEDIA);
constexpr int kPictures = 60;

std::unique_ptr<Source> OpenGood(const std::filesystem::path& file)
{
    std::string error;
    std::unique_ptr<Source> source = OpenFile(file, error);
    CHECK_EQ(error, std::string());
    return source;
}

struct Pass
{
    int pictures = 0;
    bool inOrder = true;
    Read end = Read::Again;
};

Pass ReadPictures(Source& source)
{
    Pass pass;
    Time before(-1);
    for (;;)
    {
        Time time{};
        const Read r = source.ReadPicture(time);
        if (r == Read::Again)
            continue;
        if (r != Read::Got)
        {
            pass.end = r;
            return pass;
        }
        pass.inOrder = pass.inOrder && time > before && (pass.pictures > 0 || time == Time(0));
        before = time;
        ++pass.pictures;
    }
}

std::vector<std::int16_t> ReadSounds(Source& source)
{
    std::vector<std::int16_t> all;
    std::vector<std::int16_t> some(1000 * 2);
    for (;;)
    {
        std::size_t frames = 0;
        const Read r = source.ReadSound(some.data(), 1000, frames);
        if (r == Read::Got)
            all.insert(all.end(), some.begin(),
                       some.begin() + static_cast<std::ptrdiff_t>(frames) * source.GetFacts().soundChannels);
        else if (r != Read::Again)
            return all;
    }
}

bool Near(int value, int want, int off) { return std::abs(value - want) <= off; }

// The first part of a file, in a new one beside it.
std::filesystem::path Cut(const char* name, const char* to, double part)
{
    std::ifstream in(kMedia / name, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::filesystem::path file = kMedia / to;
    std::ofstream out(file, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(static_cast<double>(bytes.size()) * part));
    return file;
}
} // namespace

TEST_CASE("decoder: facts, pictures and colours")
{
    const auto source = OpenGood(kMedia / "stereo.avi");
    REQUIRE(source);
    const Facts& f = source->GetFacts();
    CHECK_EQ(f.width, 64);
    CHECK_EQ(f.height, 48);
    CHECK_EQ(f.frames, kPictures);
    CHECK_EQ(f.rateNum, 2997);
    CHECK_EQ(f.rateDen, 100);
    CHECK(f.sound);
    CHECK_EQ(f.soundRate, 44100);
    CHECK_EQ(f.soundChannels, 2);

    source->IgnoreSound();
    const Pass pass = ReadPictures(*source);
    CHECK(pass.end == Read::End);
    CHECK_EQ(pass.pictures, kPictures);
    CHECK(pass.inOrder);

    std::vector<std::uint8_t> memory(256 * 48 + 128);
    std::uint8_t* pixels = memory.data() + (64 - reinterpret_cast<std::uintptr_t>(memory.data()) % 64);
    source->CopyPicture(pixels, 256);
    const std::uint8_t* red = pixels + 256 * 4 + 4 * 4;
    const std::uint8_t* blue = pixels + 256 * 44 + 4 * 60;
    CHECK(Near(red[0], 0, 6) && Near(red[1], 0, 6) && Near(red[2], 255, 6) && red[3] == 255);
    CHECK(Near(blue[0], 255, 6) && Near(blue[1], 0, 6) && Near(blue[2], 0, 6) && blue[3] == 255);
}

TEST_CASE("decoder: sound, read apart from the pictures and twice")
{
    for (const char* name : {"stereo.avi", "mono.avi"})
    {
        const auto source = OpenGood(kMedia / name);
        REQUIRE(source);
        const int channels = source->GetFacts().soundChannels;
        CHECK_EQ(channels, name[0] == 's' ? 2 : 1);
        const std::size_t step = static_cast<std::size_t>(channels);
        const std::vector<std::int16_t> first = ReadSounds(*source);
        const Pass pictures = ReadPictures(*source);
        const std::vector<std::int16_t> second = ReadSounds(*source);
        const Pass again = ReadPictures(*source);
        CHECK_EQ(first.size() / step, std::size_t{88200});
        CHECK(first == second);
        CHECK_EQ(pictures.pictures, kPictures);
        CHECK_EQ(again.pictures, kPictures);
        CHECK(again.inOrder && again.end == Read::End);

        int loudest = 0;
        int rises = 0; // through zero, once in each wave
        bool same = true;
        for (std::size_t i = step; i < first.size(); i += step)
        {
            loudest = std::max(loudest, std::abs(int{first[i]}));
            rises += first[i - step] < 0 && first[i] >= 0;
            same = same && first[i] == first[i + step - 1];
        }
        CHECK(loudest > 1000);
        CHECK(Near(rises, 882, 3));
        CHECK(same);
    }
}

TEST_CASE("decoder: a bad sound packet gives silence for that moment")
{
    // Sound chunks in an AVI file are called 01wb. Half of them further on, one loses what is in it.
    std::ifstream in(kMedia / "ac3.avi", std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<std::size_t> chunks;
    for (std::size_t at = bytes.find("01wb"); at != std::string::npos; at = bytes.find("01wb", at + 4))
        chunks.push_back(at);
    REQUIRE(chunks.size() > 20);
    const std::size_t at = chunks[chunks.size() / 4]; // the index at the end names each chunk once more
    const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(bytes[i]); };
    const std::size_t size = byte(at + 4) + 256u * byte(at + 5);
    std::fill_n(bytes.begin() + static_cast<std::ptrdiff_t>(at) + 8, size, '\0');
    std::ofstream(kMedia / "badsound.avi", std::ios::binary) << bytes;

    const auto good = OpenGood(kMedia / "ac3.avi");
    const auto bad = OpenGood(kMedia / "badsound.avi");
    REQUIRE(good && bad);
    CHECK_EQ(ReadPictures(*bad).pictures, kPictures);
    ReadPictures(*good);
    const std::vector<std::int16_t> want = ReadSounds(*good);
    const std::vector<std::int16_t> got = ReadSounds(*bad);
    CHECK_EQ(got.size(), want.size());
    REQUIRE(got.size() == want.size());
    // One hole, of the wiped packet of 1536 frames and at most the one after it, which builds on it.
    std::size_t hole = 0;
    std::size_t silent = 0;
    int off = 0; // of the rest, the last 20000 frames
    for (std::size_t i = 20000; i < got.size(); i += 2)
    {
        silent = got[i] == 0 && got[i + 1] == 0 ? silent + 1 : 0;
        hole = std::max(hole, silent);
        if (i + 40000 >= got.size())
            off = std::max(off, std::abs(got[i] - want[i]));
    }
    CHECK(hole >= 1300 && hole <= 3072);
    CHECK(off < 20); // at its own time; this decoder adds a little noise. The tone goes up to 4096.
}

TEST_CASE("decoder: a time that is far too late does not stop the movie")
{
    const auto source = OpenGood(kMedia / "late.mkv");
    REQUIRE(source);
    for (int round = 0; round < 2; ++round)
    {
        Time last(0);
        int pictures = 0;
        for (Read r = Read::Again; r == Read::Again || r == Read::Got;)
        {
            Time time{};
            r = source->ReadPicture(time);
            if (r != Read::Got)
                continue;
            CHECK(pictures == 0 || (time > last && time - last < std::chrono::milliseconds(40)));
            last = time;
            ++pictures;
        }
        CHECK_EQ(pictures, kPictures);
        const std::size_t samples = ReadSounds(*source).size();
        CHECK(samples > 88200 - 2000 && samples < 88200 + 2000);
    }
}

TEST_CASE("decoder: a picture that is too large is refused at once")
{
    std::string error;
    CHECK(!OpenFile(kMedia / "wide.avi", error));
    CHECK_EQ(error, std::string("impossible size or frame rate"));
}

TEST_CASE("decoder: a file without sound")
{
    const auto source = OpenGood(kMedia / "silent.avi");
    REQUIRE(source);
    CHECK(!source->GetFacts().sound);
    CHECK_EQ(ReadPictures(*source).pictures, kPictures);
}

TEST_CASE("decoder: a file cut off halfway")
{
    const auto source = OpenGood(Cut("stereo.avi", "half.avi", 0.5));
    REQUIRE(source);
    CHECK_EQ(source->GetFacts().frames, kPictures);
    const Pass pass = ReadPictures(*source);
    CHECK(pass.end == Read::Broken);
    CHECK(pass.pictures > 20 && pass.pictures < 40);
    CHECK(!source->Problem().empty());
    // And once more from the start.
    const Pass again = ReadPictures(*source);
    CHECK_EQ(again.pictures, pass.pictures);
    CHECK(again.end == Read::Broken);
}

TEST_CASE("decoder: what is no movie")
{
    std::string error;
    CHECK(!OpenFile(kMedia / "missing.bik", error));
    CHECK(!error.empty());
    CHECK(!OpenFile(Cut("stereo.avi", "empty.bik", 0), error));
    CHECK(!error.empty());
    CHECK(!OpenFile(kMedia, error)); // a folder
    CHECK(!error.empty());
    std::ofstream(kMedia / "text.bik") << "BIKi, but the rest is only text. " << std::string(5000, 'x');
    CHECK(!OpenFile(kMedia / "text.bik", error));
    CHECK(!error.empty());
}

TEST_CASE("decoder: a name with other letters")
{
    const std::filesystem::path file = kMedia / std::filesystem::u8path("intr\xc3\xb3 \xd0\xb8 100%.avi");
    std::filesystem::copy_file(kMedia / "silent.avi", file, std::filesystem::copy_options::overwrite_existing);
    CHECK(OpenGood(file) != nullptr);
}

TEST_CASE("decoder: a file as a movie, on its thread")
{
    std::string error;
    Options options;
    options.loop = true;
    const auto movie = Movie::Open(OpenGood(kMedia / "stereo.avi"), options, error);
    REQUIRE(movie);
    CHECK(movie->PictureDue());
    const Picture p = movie->TakePicture();
    CHECK(p.pixels != nullptr);
    CHECK_EQ(p.rowBytes, 256);
    CHECK_EQ(reinterpret_cast<std::uintptr_t>(p.pixels) % 64, std::uintptr_t{0});
}
