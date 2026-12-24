// Pictures, meshes and numbers that a test or a tool makes by hand, in the form that the test card takes.
#ifndef SEPTIM_MADE_H
#define SEPTIM_MADE_H

#include "Card.h"

#include <array>
#include <cstring>
#include <utility>

namespace made
{
using Three = std::array<float, 3>;
using Four = std::array<float, 4>;

inline void Set(float (&to)[3], const Three& from) { std::memcpy(to, from.data(), sizeof(to)); }

// The numbers of a draw, or the rows of a mesh, as bytes.
template <class T> std::vector<std::uint8_t> BytesOf(const T& numbers)
{
    std::vector<std::uint8_t> bytes(sizeof(numbers));
    std::memcpy(bytes.data(), &numbers, sizeof(numbers));
    return bytes;
}
template <class T> std::vector<std::uint8_t> BytesOf(const std::vector<T>& rows)
{
    std::vector<std::uint8_t> bytes(rows.size() * sizeof(T));
    if (!rows.empty())
        std::memcpy(bytes.data(), rows.data(), bytes.size());
    return bytes;
}

template <class T> card::Mesh MeshOf(const std::vector<T>& rows, std::vector<card::Value> values)
{
    card::Mesh mesh;
    mesh.rows = BytesOf(rows);
    mesh.rowBytes = sizeof(T);
    mesh.values = std::move(values);
    return mesh;
}
// Four corners: two at the lower or upper edge, and then the two across from them.
template <class T> card::Mesh SquareOf(const T (&corners)[4], std::vector<card::Value> values)
{
    card::Mesh mesh = MeshOf(std::vector<T>(corners, corners + 4), std::move(values));
    mesh.triangles = {0, 1, 2, 3};
    mesh.strip = true;
    return mesh;
}

// Red, green, blue and alpha as floats for each dot, from the top.
template <class T>
card::Picture PictureOf(std::uint32_t width, std::uint32_t height, const std::vector<T>& dots, bool smooth = false)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.smooth = smooth;
    p.width = width;
    p.height = height;
    p.bytes = BytesOf(dots);
    return p;
}
inline card::Picture OneDot(const Four& four) { return PictureOf(1, 1, std::vector<Four>{four}); }

// A picture that tells its own place: red grows to the right and green down. Of floats, because a card may smooth a
// picture of bytes in whole steps of a byte.
inline card::Picture Places(float alpha = 1, std::uint32_t side = 64)
{
    std::vector<Four> dots;
    for (std::uint32_t y = 0; y < side; ++y)
        for (std::uint32_t x = 0; x < side; ++x)
            dots.push_back({static_cast<float>(x) / static_cast<float>(side),
                            static_cast<float>(y) / static_cast<float>(side), 0, alpha});
    return PictureOf(side, side, dots, true);
}
} // namespace made

#endif
