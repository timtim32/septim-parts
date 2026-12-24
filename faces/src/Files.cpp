#include "septim/faces/Files.h"

#include "Bytes.h"

#include <algorithm>
#include <exception>
#include <utility>

namespace septim::faces
{
namespace
{
constexpr const char* TOO_SHORT = "the file ends too early";

// Nothing when the letters are right.
const char* Letters(Bytes& bytes, const char* kind)
{
    const std::uint8_t* letters = bytes.Here(8);
    if (!letters)
        return TOO_SHORT;
    if (std::memcmp(letters, kind, 5) != 0)
        return "not a file of this kind";
    return std::memcmp(letters + 5, kind + 5, 3) == 0 ? nullptr : "not the version that can be read";
}

// Each Take gives nothing when it went well, and else what is wrong.

const char* Take(Bytes& bytes, ShapeFile& file)
{
    if (const char* wrong = Letters(bytes, "FREGM002"))
        return wrong;
    file.points = bytes.Whole();
    file.even = bytes.Whole();
    file.uneven = bytes.Whole();
    file.key = bytes.Whole();
    bytes.Skip(40);
    const std::uint64_t directions = std::uint64_t{file.even} + file.uneven;
    const std::uint64_t numbers = std::uint64_t{file.points} * 3;
    if (!bytes.Has(directions, 4 + numbers * 2))
        return TOO_SHORT;
    file.scales.reserve(static_cast<std::size_t>(directions));
    file.steps.reserve(static_cast<std::size_t>(directions * numbers));
    for (std::uint64_t i = 0; i < directions; ++i)
    {
        file.scales.push_back(bytes.Float());
        bytes.Many(file.steps, numbers);
    }
    return nullptr;
}

const char* Take(Bytes& bytes, ColourFile& file, std::uint32_t keep)
{
    if (const char* wrong = Letters(bytes, "FREGT003"))
        return wrong;
    file.rows = bytes.Whole();
    file.columns = bytes.Whole();
    file.even = bytes.Whole();
    file.uneven = bytes.Whole();
    file.key = bytes.Whole();
    bytes.Skip(36);
    const std::uint64_t directions = std::uint64_t{file.even} + file.uneven;
    if (directions != 0 && !bytes.Has(file.rows, file.columns, 3))
        return TOO_SHORT;
    const std::uint64_t places = std::uint64_t{file.rows} * file.columns; // Without directions this may be anything.
    if (directions != 0 && !bytes.Has(directions, 4 + places * 3))
        return TOO_SHORT;
    const std::size_t kept = static_cast<std::size_t>(std::min<std::uint64_t>(directions, keep));
    if (kept == 0)
        return nullptr;
    const std::size_t columns = file.columns, picture = static_cast<std::size_t>(places);
    file.scales.reserve(kept);
    file.colours.reserve(kept * picture * 3);
    for (std::size_t i = 0; i < kept; ++i)
    {
        file.scales.push_back(bytes.Float());
        for (int colour = 0; colour < 3 && picture != 0; ++colour)
        {
            // The file has the bottom row first.
            const auto* from = reinterpret_cast<const std::int8_t*>(bytes.Here(picture));
            for (std::size_t row = file.rows; row-- > 0;)
                file.colours.insert(file.colours.end(), from + row * columns, from + (row + 1) * columns);
        }
    }
    return nullptr;
}

const char* Take(Bytes& bytes, MovementFile& file)
{
    if (const char* wrong = Letters(bytes, "FRTRI003"))
        return wrong;
    const std::uint32_t points = file.points = bytes.Whole();
    const std::uint32_t triangles = bytes.Whole();
    const std::uint32_t fourSided = bytes.Whole();
    const std::uint32_t namedPoints = bytes.Whole();
    const std::uint32_t namedPlaces = bytes.Whole();
    const std::uint32_t picturePlaces = bytes.Whole();
    const std::uint32_t flags = bytes.Whole();
    const std::uint32_t differences = bytes.Whole();
    const std::uint32_t positions = bytes.Whole();
    const std::uint32_t extra = bytes.Whole();
    bytes.Skip(16);

    bytes.Many(file.places, (std::uint64_t{points} + extra) * 3);
    bytes.Skip(triangles, 12);
    bytes.Skip(fourSided, 16);
    for (std::uint32_t i = 0; i < namedPoints && bytes.Good(); ++i)
    {
        bytes.Skip(4);
        bytes.Skip(bytes.Whole());
    }
    for (std::uint32_t i = 0; i < namedPlaces && bytes.Good(); ++i)
    {
        bytes.Skip(16);
        bytes.Skip(bytes.Whole());
    }
    if (flags & 1)
    {
        bytes.Skip(picturePlaces ? picturePlaces : points, 8);
        if (picturePlaces)
        {
            bytes.Skip(triangles, 12);
            bytes.Skip(fourSided, 16);
        }
    }

    const std::uint64_t numbers = std::uint64_t{points} * 3;
    if (!bytes.Has(differences, 8 + numbers * 2))
        return TOO_SHORT;
    file.differences.reserve(differences);
    file.steps.reserve(static_cast<std::size_t>(differences * numbers));
    for (std::uint32_t i = 0; i < differences && bytes.Good(); ++i)
    {
        Difference move;
        move.name = bytes.Text();
        move.scale = bytes.Float();
        bytes.Many(file.steps, numbers);
        file.differences.push_back(std::move(move));
    }

    if (!bytes.Has(positions, 8))
        return TOO_SHORT;
    file.positions.reserve(positions);
    file.which.reserve(extra); // There are as many extra points in the file.
    std::uint64_t used = 0;
    for (std::uint32_t i = 0; i < positions && bytes.Good(); ++i)
    {
        Position move;
        move.name = bytes.Text();
        move.count = bytes.Whole();
        if (move.count > extra - used)
            return "the movements name more points than there are extra points";
        move.first = static_cast<std::uint32_t>(points + used);
        used += move.count;
        bytes.Many(file.which, move.count);
        file.positions.push_back(std::move(move));
    }
    if (!bytes.Good())
        return TOO_SHORT;
    return used == extra ? nullptr : "the movements name fewer points than there are extra points";
}

void TakeSliders(Bytes& bytes, std::uint32_t numbers, Sliders& sliders)
{
    const std::uint32_t count = bytes.Whole();
    if (!bytes.Has(count, 4 + std::uint64_t{numbers} * 4))
        return;
    sliders.numbers = numbers;
    sliders.names.reserve(count);
    sliders.directions.reserve(std::size_t{count} * numbers);
    for (std::uint32_t i = 0; i < count && bytes.Good(); ++i)
    {
        bytes.Many(sliders.directions, numbers);
        sliders.names.push_back(bytes.Text());
    }
}

std::uint32_t SkipSliders(Bytes& bytes, std::uint32_t numbers)
{
    const std::uint32_t count = bytes.Whole();
    for (std::uint32_t i = 0; i < count && bytes.Good(); ++i)
    {
        bytes.Skip(numbers, 4);
        bytes.Skip(bytes.Whole());
    }
    return count;
}

void TakeTrait(Bytes& bytes, std::uint32_t numbers, Trait& trait)
{
    bytes.Many(trait.direction, numbers);
    trait.base = bytes.Float();
}

const char* Take(Bytes& bytes, ControlFile& file)
{
    if (const char* wrong = Letters(bytes, "FRCTL001"))
        return wrong;
    file.shapeKey = bytes.Whole();
    file.colourKey = bytes.Whole();
    const std::uint32_t shape = bytes.Whole();
    const std::uint32_t unevenShape = bytes.Whole();
    const std::uint32_t colour = bytes.Whole();
    const std::uint32_t unevenColour = bytes.Whole();

    TakeSliders(bytes, shape, file.shape);
    file.unevenSliders = SkipSliders(bytes, unevenShape);
    TakeSliders(bytes, colour, file.colour);
    SkipSliders(bytes, unevenColour);

    TakeTrait(bytes, shape, file.shapeTraits.age);
    TakeTrait(bytes, colour, file.colourTraits.age);
    TakeTrait(bytes, shape, file.shapeTraits.gender);
    TakeTrait(bytes, colour, file.colourTraits.gender);

    // The rest is not used, but it has to be there: four separate peoples, from one people to another, and the spread
    // of faces.
    const std::uint64_t both = std::uint64_t{shape} + colour;
    bytes.Skip(4 * 2, both + 2, 4);
    bytes.Skip(20, both + 1, 4);
    for (int people = 0; people < 5; ++people)
    {
        bytes.Skip(both, 4);
        bytes.Skip(both, both, 4);
        bytes.Skip(shape, shape, 4);
        bytes.Skip(colour, colour, 4);
    }
    return bytes.Good() ? nullptr : TOO_SHORT;
}

template <class File, class... More>
bool ReadAny(const std::uint8_t* bytes, std::size_t size, File& file, std::string& error, More... more) noexcept
{
    try
    {
        file = File();
        error.clear();
        Bytes from(bytes, size);
        const char* wrong = Take(from, file, more...);
        if (!wrong)
            return true;
        file = File();
        error = wrong;
    }
    catch (const std::exception&)
    {
        file = File();
        error = "no memory"; // Short enough to need none itself.
    }
    return false;
}
} // namespace

bool Read(const std::uint8_t* bytes, std::size_t size, ShapeFile& file, std::string& error) noexcept
{
    return ReadAny(bytes, size, file, error);
}

bool Read(const std::uint8_t* bytes, std::size_t size, ColourFile& file, std::string& error,
          std::uint32_t keep) noexcept
{
    return ReadAny(bytes, size, file, error, keep);
}

bool Read(const std::uint8_t* bytes, std::size_t size, MovementFile& file, std::string& error) noexcept
{
    return ReadAny(bytes, size, file, error);
}

bool Read(const std::uint8_t* bytes, std::size_t size, ControlFile& file, std::string& error) noexcept
{
    return ReadAny(bytes, size, file, error);
}
} // namespace septim::faces
