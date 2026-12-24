// Draws with the shaders of this part on a graphics card, without a window, for tests and tools.
#ifndef SEPTIM_SHADOWS_CARD_H
#define SEPTIM_SHADOWS_CARD_H

#include "septim/shadows/Shadows.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace card
{
enum class Kind
{
    Alpha8, // One byte a point, read as alpha.
    Dxt1,
    Dxt3,
    Dxt5,
    AlphaHalf // A number of 16 bits a point, read as alpha. Also what lies between two whole steps.
};

struct Picture
{
    Kind kind = Kind::Alpha8;
    std::uint32_t width = 0, height = 0, levels = 1;
    std::vector<std::uint8_t> bytes; // All levels behind each other.
    float onEdge = 1;                // Samples for a surface seen on edge.
};

struct Mesh
{
    std::vector<std::uint8_t> rows;
    std::uint32_t rowBytes = 0;
    std::uint32_t at[4] = {}; // Where a value begins in a row, by its location in the shader.
    std::vector<std::uint16_t> triangles;
    bool strip = false;
    std::uint32_t Rows() const { return static_cast<std::uint32_t>(rows.size() / rowBytes); }
};

struct Draw
{
    septim::shadows::Shape shape = septim::shadows::Shape::Solid;
    std::uint32_t test = 0; // From TestNumber.
    const Mesh* mesh = nullptr;
    septim::shadows::Numbers numbers = {};
    std::vector<float> boneRows; // Of the whole frame.
    const Picture* picture = nullptr;
};

struct Rectangle
{
    std::int32_t x = 0, y = 0;
    std::uint32_t width = 0, height = 0;
};

class Card
{
public:
    // Nothing, with a reason, when there is no card.
    static std::unique_ptr<Card> Find(std::string& error);
    virtual ~Card() = default;
    virtual std::string Name() const = 0;

    // Draws into a rectangle of an empty depth picture of width x height, and gives that whole picture back, from the
    // top.
    virtual bool Depth(std::uint32_t width, std::uint32_t height, const Rectangle& to, const std::vector<Draw>& draws,
                       std::vector<float>& depth, std::string& error) = 0;

    // The four numbers that the vertex half hands to the card, for each row of the mesh.
    virtual bool Corners(const Draw& draw, std::vector<std::array<float, 4>>& corners, std::string& error) = 0;
};
} // namespace card

#endif
