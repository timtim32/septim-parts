// How one row of a vertex buffer looks: which values a vertex holds, in which order, and how each is stored.
#ifndef SEPTIM_GEOMETRY_LAYOUT_H
#define SEPTIM_GEOMETRY_LAYOUT_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace septim::geometry
{

enum class Value : std::uint8_t
{
    Place,
    Normal,
    Tangent,
    Bitangent, // The second tangent.
    Colour,    // Red, green, blue, alpha.
    Picture0,  // Places in the picture. Set n is Picture0 + n.
    Picture1,
    Picture2,
    Picture3,
    Picture4,
    Picture5,
    Picture6,
    Picture7,
    Extra0, // The extra lists. List n is Extra0 + n.
    Extra1,
    Extra2,
    Extra3,
    Weights, // How much each bone pulls,
    Bones,   // and which bones those are.
    Count
};
inline constexpr int PICTURE_SETS = 8, EXTRA_LISTS = 4;
constexpr Value Picture(int set) { return static_cast<Value>(static_cast<int>(Value::Picture0) + set); }
constexpr Value Extra(int list) { return static_cast<Value>(static_cast<int>(Value::Extra0) + list); }

enum class Form : std::uint8_t
{
    Float1,
    Float2,
    Float3,
    Float4,
    Numbers4, // Four whole numbers of one byte: only for Bones, and the only form for them.
    Colour4,  // Blue, green, red, alpha, one byte each: only for Colour. 255 is 1.
    // Smaller than the game has them. They change the picture in the last bits.
    Direction4, // x, y, z and 0, one byte each with a sign: 127 is 1 and -127 is -1.
    Weights4,   // Only for Weights: 255 is 1. The fourth byte is 0, as the fourth weight is never passed on.
    Count
};
constexpr std::uint32_t SizeOf(Form form)
{
    return form <= Form::Float4 ? 4 * (static_cast<std::uint32_t>(form) + 1) : 4;
}

struct Element
{
    Value value;
    Form form;
};

class Layout
{
public:
    // More than there are values.
    static constexpr std::size_t MOST = 24;

    struct Placed : Element
    {
        std::uint16_t offset; // In bytes, from the beginning of the row.
    };

    // The elements stand in this order, without gaps. Nothing comes back when a value cannot have its form, stands there
    // twice, or when there are none.
    static std::optional<Layout> Make(const Element* elements, std::size_t count, std::string& error);

    std::uint32_t RowSize() const { return size_; }
    const Placed* begin() const { return elements_; }
    const Placed* end() const { return elements_ + count_; }
    const Placed* Find(Value value) const;

    // Whether rows of this layout can also be drawn with the other one: all its values stand here too, at the same place
    // and in the same form. (Three floats where this one has four are fine.) If not, the mesh needs a second set of rows.
    bool Serves(const Layout& other) const;

    // The same values in fewer bytes: colours, normals, tangents, weights, and the extra lists that hold directions, of
    // which bit n stands for list n.
    Layout Smaller(std::uint32_t directions) const;

    bool operator==(const Layout& other) const;
    bool operator!=(const Layout& other) const { return !(*this == other); }

private:
    Placed elements_[MOST] = {};
    std::uint32_t count_ = 0, size_ = 0;
};

// The layouts of the game's shaders. tests/layouts.csv says what they are for.
enum class GameLayout : std::uint8_t
{
    Plain,
    Decal,
    Rain,
    RainExtra, // Rain has rows in two buffers. These are those of the second.
    Sky,
    DecalOnBody,
    FarTrees,
    OwnNormals,
    Leaves,
    Grouped,
    Fronds,
    Common,
    Branches,
    CommonOnBody,
    Land,
    Count
};
Layout LayoutOf(GameLayout layout);

} // namespace septim::geometry

#endif
