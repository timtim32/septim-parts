// Files that are damaged on purpose. Reading says yes or no, never asks for much more memory than the file is long, and
// whatever it says yes to can be used without going out of bounds.
#include "CaseFiles.h"
#include "Check.h"
#include "CountMemory.h"

#include <random>

using namespace septim::faces;

namespace
{
const char* const FILES[] = {
    "shape-small.egm",
    "shape-one-point.egm",
    "shape-no-points.egm",
    "shape-as-the-game.egm",
    "colour-small.egt",
    "colour-odd.egt",
    "colour-eight-wide.egt",
    "colour-as-the-game.egt",
    "moves-hair.tri",
    "moves-eye.tri",
    "moves-both.tri",
    "moves-everything.tri",
    "moves-place-per-point.tri",
    "moves-no-places.tri",
    "control-small.ctl",
    "longer-moves-both.tri",
};

// A name takes 24 to 40 bytes in memory and as few as 4 in the file.
constexpr std::size_t MOST_TIMES = 12, MOST_MORE = 1000;

template <class T> bool Try(const File& bytes, T& file)
{
    std::string error;
    MemoryAsked();
    const bool ok = Read(bytes.data(), bytes.size(), file, error);
    const Asked asked = MemoryAsked();
    CHECK_EQ(ok, error.empty());
    CHECK(asked.bytes <= bytes.size() * MOST_TIMES + MOST_MORE);
    return ok;
}

const std::vector<float> face(200, 0.5f);

void Use(const File& bytes, const ShapeFile&)
{
    ShapeFile file;
    if (!Try(bytes, file) || file.points > 100000)
        return;
    std::vector<float> points(std::size_t{file.points} * 3);
    MoveToShape(&file, RowOf(face), RowOf(face), points.data(), file.points);
}

void Use(const File& bytes, const ColourFile&)
{
    ColourFile file;
    if (!Try(bytes, file) || file.scales.empty())
        return;
    std::vector<std::uint8_t> picture(std::size_t{file.rows} * file.columns * 4);
    MakeColours(&file, RowOf(face), 0, picture.data(), picture.size());
    MakeColours(&file, RowOf(face), 5, picture.data(), picture.size());
}

void Use(const File& bytes, const MovementFile&)
{
    MovementFile file;
    if (!Try(bytes, file))
        return;
    std::vector<float> points(file.places.begin(), file.places.begin() + file.points * std::ptrdiff_t{3});
    for (std::size_t i = 0; i <= file.differences.size(); ++i)
        AddDifference(file, i, 0.5f, points.data(), file.points);
    for (std::size_t i = 0; i <= file.positions.size(); ++i)
        AddPosition(file, i, 0.5f, file.places.data(), file.places.size() / 3, points.data(), file.points);
}

void Use(const File& bytes, const ControlFile&)
{
    ControlFile file;
    if (!Try(bytes, file))
        return;
    std::vector<float> person = face;
    for (const Sliders* sliders : {&file.shape, &file.colour})
        for (std::size_t i = 0; i <= sliders->names.size(); ++i)
            SetSlider(*sliders, i, 1, person.data(), person.size());
    for (const Traits* traits : {&file.shapeTraits, &file.colourTraits})
        SetTraits(*traits, 40, 1, person.data(), person.size());
}

void UseAs(const std::string& name, const File& bytes)
{
    if (EndsWith(name, ".egm"))
        Use(bytes, ShapeFile());
    else if (EndsWith(name, ".egt"))
        Use(bytes, ColourFile());
    else if (EndsWith(name, ".tri"))
        Use(bytes, MovementFile());
    else
        Use(bytes, ControlFile());
}

void Put(File& bytes, std::size_t at, std::uint32_t value)
{
    if (at + 4 <= bytes.size())
        std::memcpy(bytes.data() + at, &value, 4);
}

constexpr std::uint32_t BAD[] = {0,          1,          0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFFFC,
                                 0x55555556, 0x40000000, 0x10000,    0x10001,    0x2AAAAAAB, 0xAAAAAAAB};
} // namespace

TEST_CASE("damage: every place where a file can be cut")
{
    for (const char* name : FILES)
    {
        const File whole = Load(std::string("files/") + name);
        REQUIRE(!whole.empty());
        const std::size_t step = whole.size() > 5000 ? 7 : 1;
        for (std::size_t size = 0; size < whole.size(); size += step)
            UseAs(name, File(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size)));
    }
}

TEST_CASE("damage: nonsense for a size")
{
    for (const char* name : FILES)
    {
        const File whole = Load(std::string("files/") + name);
        for (std::size_t at = 8; at < 60; at += 4)
            for (const std::uint32_t bad : BAD)
            {
                File bytes = whole;
                Put(bytes, at, bad);
                UseAs(name, bytes);
                for (std::size_t other = at + 4; other < 48; other += 4) // Two that make a small number together.
                {
                    File both = bytes;
                    Put(both, other, bad);
                    UseAs(name, both);
                }
            }
    }
}

TEST_CASE("damage: bytes changed by chance")
{
    std::mt19937 chance(20261224);
    for (const char* name : FILES)
    {
        const File whole = Load(std::string("files/") + name);
        const int tries = whole.size() > 5000 ? 1000 : 10000;
        for (int i = 0; i < tries; ++i)
        {
            File bytes = whole;
            for (std::uint32_t changes = 1 + chance() % 4; changes > 0; --changes)
            {
                const std::size_t at = chance() % bytes.size();
                if (chance() % 2)
                    bytes[at] = static_cast<std::uint8_t>(chance());
                else
                    Put(bytes, at & ~std::size_t{3}, BAD[chance() % std::size(BAD)]);
            }
            if (chance() % 4 == 0)
                bytes.resize(chance() % (bytes.size() + 1));
            UseAs(name, bytes);
        }
    }
}
