#include "septim/pictures/Format.h"

namespace septim::pictures
{
namespace
{
struct Info
{
    const char* name;
    std::uint8_t bytes;
};
constexpr Info INFO[] = {
    {"DXT1", 8},     {"DXT2", 16},     {"DXT3", 16},        {"DXT4", 16},    {"DXT5", 16},    {"BGRA8", 4},
    {"BGRX8", 4},    {"RGBA8", 4},     {"RGBX8", 4},        {"BGR8", 3},     {"RGB8", 3},     {"R5G6B5", 2},
    {"A1R5G5B5", 2}, {"X1R5G5B5", 2},  {"A4R4G4B4", 2},     {"X4R4G4B4", 2}, {"grey 8", 1},   {"grey 8, alpha 8", 2},
    {"alpha 8", 1},  {"grey 16", 2},   {"signed 8 x 2", 2}, {"half", 2},     {"half x 2", 4}, {"half x 4", 8},
    {"float", 4},    {"float x 2", 8}, {"float x 4", 16},
};
static_assert(sizeof(INFO) / sizeof(INFO[0]) == FORMATS);
} // namespace

const char* NameOf(Format format) noexcept { return INFO[static_cast<std::size_t>(format)].name; }
std::uint32_t UnitBytes(Format format) noexcept { return INFO[static_cast<std::size_t>(format)].bytes; }
bool IsDxt(Format format) noexcept { return format <= Format::Dxt5; }

std::uint64_t LevelBytes(Format format, std::uint32_t width, std::uint32_t height, std::uint32_t depth) noexcept
{
    const std::uint64_t side = IsDxt(format) ? 4 : 1;
    return (width + side - 1) / side * ((height + side - 1) / side) * depth * UnitBytes(format);
}
} // namespace septim::pictures
