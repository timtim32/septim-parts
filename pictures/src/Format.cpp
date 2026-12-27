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

// The numbers are those of the specification of Vulkan. [doc]
constexpr std::uint32_t SAME = 0, NONE = 1, FULL = 2, RED = 3, GREEN = 4;
constexpr CardFormat SOLID(std::uint32_t format) { return {format, {SAME, SAME, SAME, FULL}}; }
constexpr CardFormat PLAIN(std::uint32_t format) { return {format, {SAME, SAME, SAME, SAME}}; }
constexpr CardFormat CARD[] = {
    PLAIN(133),                      // BC1_RGBA_UNORM_BLOCK
    PLAIN(135),                      // BC2_UNORM_BLOCK
    PLAIN(135),                      //
    PLAIN(137),                      // BC3_UNORM_BLOCK
    PLAIN(137),                      //
    PLAIN(44),                       // B8G8R8A8_UNORM
    SOLID(44),                       //
    PLAIN(37),                       // R8G8B8A8_UNORM
    SOLID(37),                       //
    PLAIN(30),                       // B8G8R8_UNORM
    PLAIN(23),                       // R8G8B8_UNORM
    PLAIN(4),                        // R5G6B5_UNORM_PACK16
    PLAIN(8),                        // A1R5G5B5_UNORM_PACK16
    SOLID(8),                        //
    PLAIN(1000340000),               // A4R4G4B4_UNORM_PACK16
    SOLID(1000340000),               //
    {9, {RED, RED, RED, FULL}},      // R8_UNORM
    {16, {RED, RED, RED, GREEN}},    // R8G8_UNORM
    {9, {NONE, NONE, NONE, RED}},    // R8_UNORM
    {70, {RED, RED, RED, FULL}},     // R16_UNORM
    {17, {RED, GREEN, FULL, FULL}},  // R8G8_SNORM
    {76, {RED, FULL, FULL, FULL}},   // R16_SFLOAT
    {83, {RED, GREEN, FULL, FULL}},  // R16G16_SFLOAT
    PLAIN(97),                       // R16G16B16A16_SFLOAT
    {100, {RED, FULL, FULL, FULL}},  // R32_SFLOAT
    {103, {RED, GREEN, FULL, FULL}}, // R32G32_SFLOAT
    PLAIN(109),                      // R32G32B32A32_SFLOAT
};
static_assert(sizeof(CARD) / sizeof(CARD[0]) == FORMATS);
} // namespace

const char* NameOf(Format format) noexcept { return INFO[static_cast<std::size_t>(format)].name; }
std::uint32_t UnitBytes(Format format) noexcept { return INFO[static_cast<std::size_t>(format)].bytes; }
bool IsDxt(Format format) noexcept { return format <= Format::Dxt5; }
CardFormat ForCard(Format format) noexcept { return CARD[static_cast<std::size_t>(format)]; }
bool HasAlpha(Format format) noexcept
{
    switch (format)
    {
    case Format::Dxt2:
    case Format::Dxt3:
    case Format::Dxt4:
    case Format::Dxt5:
    case Format::Bgra8:
    case Format::Rgba8:
    case Format::A1Rgb5:
    case Format::A4Rgb4:
    case Format::Grey8A8:
    case Format::A8:
    case Format::Half4:
    case Format::Float4:
        return true;
    default:
        return false;
    }
}

std::uint64_t LevelBytes(Format format, std::uint32_t width, std::uint32_t height, std::uint32_t depth) noexcept
{
    const std::uint64_t side = IsDxt(format) ? 4 : 1;
    return (width + side - 1) / side * ((height + side - 1) / side) * depth * UnitBytes(format);
}
} // namespace septim::pictures
