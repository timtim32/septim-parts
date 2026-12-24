// Damaged .dds, .bmp and .tga files.
#include "../../pictures/tests/Made.h"
#include "Reader.h"
#include "septim/pictures/Points.h"

#include <algorithm>
#include <iterator>
#include <optional>

namespace damage
{
namespace
{
using namespace septim::pictures;

std::vector<Good> Files()
{
    std::vector<Good> files;
    for (const made::Kind& kind : made::KINDS)
    {
        const std::string name = "format " + std::to_string(static_cast<int>(kind.format));
        std::size_t all = 0;
        for (std::uint32_t side = 16; side > 0; side /= 2)
            all += static_cast<std::size_t>(LevelBytes(kind.format, side, std::max(side / 2, 1u)));
        files.push_back({name + ".dds", made::Dds(kind, 16, 8, 5, all)});
        files.push_back({name + ", one level.dds", made::Dds(kind, 16, 8, 0, all)});
        Bytes cube = made::Dds(kind, 8, 8, 1, 6 * static_cast<std::size_t>(LevelBytes(kind.format, 8, 8)));
        made::Put(cube, 112, 0xFE00);
        files.push_back({name + ", cube.dds", cube});
        Bytes deep = made::Dds(kind, 8, 8, 1, static_cast<std::size_t>(LevelBytes(kind.format, 8, 8, 4)));
        made::Put(deep, 112, 0x200000);
        made::Put(deep, 24, 4);
        files.push_back({name + ", deep.dds", deep});
    }
    Bytes points(12 * 6 * 4), palette(16 * 3), four(16 * 4);
    for (Bytes* bytes : {&points, &palette, &four})
        for (std::size_t i = 0; i < bytes->size(); ++i)
            (*bytes)[i] = static_cast<std::uint8_t>(i * 7 + 1);
    for (const std::uint32_t bits : {4u, 8u, 24u, 32u})
        files.push_back(
            {std::to_string(bits) + " bits.bmp", made::Bmp(12, 6, bits, bits < 24 ? four : Bytes(), points)});
    files.push_back({"top first.bmp", made::Bmp(12, 0u - 6u, 32, {}, points)});
    // Runs of two points, with the head of each packet before it.
    Bytes runs;
    for (std::size_t i = 0; i < 12 * 6 / 2; ++i)
    {
        runs.push_back(0x81);
        for (std::size_t k = 0; k < 4; ++k)
            runs.push_back(static_cast<std::uint8_t>(i + k));
    }
    for (const std::uint32_t bits : {16u, 24u, 32u})
        files.push_back({std::to_string(bits) + " bits.tga", made::Tga(2, 12, 6, bits, 0x20, points)});
    files.push_back({"packed.tga", made::Tga(10, 12, 6, 32, 0, runs)});
    files.push_back({"grey.tga", made::Tga(3, 12, 6, 8, 0, points)});
    files.push_back({"grey, packed.tga", made::Tga(11, 12, 6, 8, 0x10, points)});
    for (const std::uint32_t bits : {4u, 8u, 16u})
        files.push_back(
            {std::to_string(bits) + " bits with a palette.tga", made::Tga(1, 12, 6, bits, 0, points, palette, 24, 0)});
    return files;
}

void Try(const std::string& name, const std::uint8_t* bytes, std::size_t size, Chance& chance, Answer& answer)
{
    Setting setting;
    setting.leaveOut = static_cast<std::uint32_t>(chance.Below(4));
    setting.keepAtLeast = static_cast<std::uint32_t>(chance.Below(4));
    setting.makeLevels = !chance.OneIn(4);
    std::string error;
    const std::optional<Picture> picture = Read(bytes, size, name, setting, error);
    answer.Said(picture.has_value(), error);
    if (!picture)
        return;
    std::uint64_t all = 0;
    std::uint32_t sum = 0;
    for (const Level& level : picture->all)
    {
        if (level.size != LevelBytes(picture->format, level.width, level.height, level.depth))
            answer.Wrong("a level of another size than it should have");
        for (std::size_t i = 0; i < level.size; ++i)
            sum += level.bytes[i];
        all += std::uint64_t{level.width} * level.height * level.depth;
    }
    if (picture->all.empty() || sum == 1)
        answer.Wrong(picture->all.empty() ? "a picture without a level" : "");
    // A larger one takes long and shows nothing new.
    if (all > 1000000)
        return;
    std::string why;
    const std::optional<Picture> plain = ToPoints(*picture, chance.OneIn(2) ? Order::RedFirst : Order::BlueFirst, why);
    if (!plain || !why.empty())
        answer.Wrong("no plain points: " + why);
}
} // namespace

// A packed .tga gives 128 points of 4 bytes for as little as 2 bytes, and the smaller levels take a third more.
const Reader PICTURES{"pictures", 100000, 700, Files, Try};
} // namespace damage
