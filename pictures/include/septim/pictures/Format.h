// How the points of a picture are stored.
#ifndef SEPTIM_PICTURES_FORMAT_H
#define SEPTIM_PICTURES_FORMAT_H

#include <cstddef>
#include <cstdint>

namespace septim::pictures
{
// The letters say which byte comes first, except in the kinds of 16 bits: there they go from the highest bit to the
// lowest, and the low byte comes first. X is a part that means nothing: such a picture is solid. Behind each its name
// in Vulkan, always the plain one and never SRGB, and where that needs it what red, green, blue and alpha are read
// from.
enum class Format : std::uint8_t
{
    Dxt1,      // BC1_RGBA_UNORM_BLOCK, the kind with one bit of alpha
    Dxt2,      // BC2_UNORM_BLOCK, as Dxt3: the colours are not divided by the alpha
    Dxt3,      // BC2_UNORM_BLOCK
    Dxt4,      // BC3_UNORM_BLOCK, as Dxt5
    Dxt5,      // BC3_UNORM_BLOCK
    Bgra8,     // B8G8R8A8_UNORM
    Bgrx8,     // B8G8R8A8_UNORM, alpha is 1
    Rgba8,     // R8G8B8A8_UNORM
    Rgbx8,     // R8G8B8A8_UNORM, alpha is 1
    Bgr8,      // B8G8R8_UNORM
    Rgb8,      // R8G8B8_UNORM
    R5G6B5,    // R5G6B5_UNORM_PACK16
    A1Rgb5,    // A1R5G5B5_UNORM_PACK16
    X1Rgb5,    // A1R5G5B5_UNORM_PACK16, alpha is 1
    A4Rgb4,    // A4R4G4B4_UNORM_PACK16
    X4Rgb4,    // A4R4G4B4_UNORM_PACK16, alpha is 1
    Grey8,     // R8_UNORM, as red red red 1
    Grey8A8,   // R8G8_UNORM, as red red red green
    A8,        // R8_UNORM, as 0 0 0 red
    Grey16,    // R16_UNORM, as red red red 1
    Signed8x2, // R8G8_SNORM, as red green 1 1
    Half1,     // R16_SFLOAT, as red 1 1 1
    Half2,     // R16G16_SFLOAT, as red green 1 1
    Half4,     // R16G16B16A16_SFLOAT
    Float1,    // R32_SFLOAT, as red 1 1 1
    Float2,    // R32G32_SFLOAT, as red green 1 1
    Float4,    // R32G32B32A32_SFLOAT
};
inline constexpr std::size_t FORMATS = 27;

// "DXT5" and the like, for tools and messages.
const char* NameOf(Format format) noexcept;

// The bytes of one point, or for the DXT kinds of one block of 4 by 4 points.
std::uint32_t UnitBytes(Format format) noexcept;
bool IsDxt(Format format) noexcept;

// Whether the points have an alpha that can say something. Not for DXT1, whose one bit makes holes and no steps.
bool HasAlpha(Format format) noexcept;

// What the names above are for a card: the number of the VkFormat, and for red, green, blue and alpha that of the
// VkComponentSwizzle, so that a program need not type the list over. No header of Vulkan is needed here. A card may not
// have the formats of 16 and 24 bits: then take ToPoints of Points.h.
struct CardFormat
{
    std::uint32_t format;
    std::uint32_t parts[4];
};
CardFormat ForCard(Format format) noexcept;

// The bytes of one level. Rows are not padded, and a block counts whole. Good for sides up to 65536.
std::uint64_t LevelBytes(Format format, std::uint32_t width, std::uint32_t height, std::uint32_t depth = 1) noexcept;
} // namespace septim::pictures

#endif
