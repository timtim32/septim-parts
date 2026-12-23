#include "septim/pictures/Points.h"

#include "Levels.h"
#include "Others.h"
#include "Rows.h"

#include <algorithm>
#include <cstring>
#include <exception>
#include <type_traits>
#include <utility>

namespace septim::pictures
{
namespace
{
using namespace detail;

Format FormatOf(Order order) { return order == Order::RedFirst ? Format::Rgba8 : Format::Bgra8; }

template <class T>
void Convert(Format from, const std::uint8_t* bytes, std::uint32_t width, std::uint32_t height, Format format,
             std::uint8_t* to)
{
    RowReader<T> reader(from, bytes, width, height);
    const float half = std::is_same_v<T, float> ? 0.5f : (FULL + 1) / 2;
    PackLevel<T>(format, width, height, [&](std::uint32_t y) { return reader.Row(y); }, half, to);
}

void Change(Format from, const Level& level, Format format, std::uint8_t* to)
{
    const std::uint64_t slice = LevelBytes(from, level.width, level.height),
                        made = LevelBytes(format, level.width, level.height);
    if (from == format)
    {
        std::memcpy(to, level.bytes, static_cast<std::size_t>(slice * level.depth));
        return;
    }
    for (std::uint32_t z = 0; z < level.depth; ++z)
    {
        const std::uint8_t* bytes = level.bytes + static_cast<std::size_t>(slice * z);
        std::uint8_t* there = to + static_cast<std::size_t>(made * z);
        if (NeedsFloat(from) || NeedsFloat(format))
            Convert<float>(from, bytes, level.width, level.height, format, there);
        else
            Convert<std::uint16_t>(from, bytes, level.width, level.height, format, there);
    }
}

bool IsWhole(Format format, const Level& level)
{
    const auto good = [](std::uint32_t side) { return side > 0 && side <= MOST_SIDE; };
    return static_cast<std::size_t>(format) < FORMATS && level.bytes && good(level.width) && good(level.height) &&
           good(level.depth) && level.size >= LevelBytes(format, level.width, level.height, level.depth);
}
} // namespace

bool ToPoints(Format format, const Level& level, Order order, std::uint8_t* to, std::size_t room) noexcept
{
    if (!to || !IsWhole(format, level) || room < LevelBytes(Format::Rgba8, level.width, level.height, level.depth))
        return false;
    try
    {
        Change(format, level, FormatOf(order), to);
        return true;
    }
    catch (const std::exception&) // No memory for a few rows.
    {
        return false;
    }
}

std::optional<Picture> ToPoints(const Picture& picture, Order order, std::string& error) noexcept
{
    try
    {
        error.clear();
        std::uint64_t bytes = 0;
        bool good = !picture.all.empty() && picture.all.size() == std::uint64_t{picture.faces} * picture.levels;
        for (const Level& l : picture.all)
        {
            good = good && IsWhole(picture.format, l);
            bytes += good ? LevelBytes(Format::Rgba8, l.width, l.height, l.depth) : 0;
        }
        if (!good)
        {
            error = "not a whole picture";
            return std::nullopt;
        }
        auto own = std::make_shared<std::vector<std::uint8_t>>(static_cast<std::size_t>(bytes));
        Picture p = picture;
        p.format = FormatOf(order);
        std::uint8_t* to = own->data();
        for (Level& l : p.all)
        {
            Change(picture.format, l, p.format, to);
            l.bytes = to;
            l.size = static_cast<std::size_t>(LevelBytes(p.format, l.width, l.height, l.depth));
            to += l.size;
        }
        p.own.clear();
        p.own.push_back(std::move(own));
        return p;
    }
    catch (const std::exception&)
    {
        error.assign("out of memory");
        return std::nullopt;
    }
}

std::optional<Picture> FromPoints(const Loose& points, Format to, bool makeLevels, std::string& error) noexcept
{
    try
    {
        error.clear();
        const Level level{points.bytes, points.size, points.width, points.height, 1};
        if (!IsWhole(points.format, level) || static_cast<std::size_t>(to) >= FORMATS)
        {
            error = "not enough points for this size, or a side of 0 or that is too large";
            return std::nullopt;
        }
        const bool more = makeLevels && std::max(points.width, points.height) > 1;
        const std::uint64_t first = LevelBytes(to, points.width, points.height);
        const std::uint64_t others = more ? BytesOfMade(to, points.width, points.height) : 0;
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(first + others));
        Change(points.format, level, to, bytes.data());
        if (more) // From the points themselves, and not from what is packed already.
            MakeLevels(points.format, points.bytes, points.width, points.height, to,
                       &bytes[static_cast<std::size_t>(first)]);

        Picture p = Alone(to, points.width, points.height, std::move(bytes));
        p.all[0].size = static_cast<std::size_t>(first);
        const std::uint32_t levels = more ? LevelsOf(std::max(points.width, points.height)) : 1;
        for (std::uint32_t l = 1; l < levels; ++l)
        {
            const Level before = p.all.back();
            const std::uint32_t width = Smaller(points.width, l), height = Smaller(points.height, l);
            p.all.push_back({before.bytes + before.size, static_cast<std::size_t>(LevelBytes(to, width, height)), width,
                             height, 1});
        }
        p.levels = levels;
        p.made = levels - 1;
        return p;
    }
    catch (const std::exception&)
    {
        error.assign("out of memory");
        return std::nullopt;
    }
}
} // namespace septim::pictures
