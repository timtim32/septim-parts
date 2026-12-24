// The numbers that shaders read: kept by name, put in the registers of each shader half, with what changed. Nothing
// here talks to a graphics card.
#ifndef SEPTIM_NUMBERS_NUMBERS_H
#define SEPTIM_NUMBERS_NUMBERS_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace septim::numbers
{
constexpr std::uint32_t REGISTERS = 256; // Of a shader half.
constexpr std::uint32_t REGISTER_BYTES = 16;
constexpr std::uint32_t NONE = 0xFFFFFFFF;

// Each has its own registers, and its own names: "ambient light" of the one is not that of the other.
enum class Stage : std::uint8_t
{
    Vertex,
    Pixel
};

// Registers beside each other that a shader half reads. A number of which it skips a row, or that it reads in two
// places, has more than one of these.
struct Read
{
    std::string name; // Empty when the shader does not say what stands there.
    std::uint32_t first = 0;
    std::uint32_t count = 1;
    std::uint32_t row = 0; // Of the number, that stands in the first of these registers.
};

enum class Packing : std::uint8_t
{
    Close,     // Only the registers that are read, without gaps.
    ByRegister // Register r at byte 16 r. What is not read stays 0.
};

// All shader halves and names. It may grow at any moment when no thread uses it; what it gave out stays right.
class Shaders
{
public:
    // The number of a name, the same each time. NONE without a name or memory.
    std::uint32_t Name(Stage stage, const std::string& name) noexcept;

    // The number of a new half. NONE with a message when it reads a register twice, or one that is not there.
    std::uint32_t Add(Stage stage, const std::vector<Read>& reads, Packing packing, std::string& error) noexcept;

    // How many bytes a draw gives for a half, and at which of them a register stands. NONE when it is not read.
    std::uint32_t Bytes(std::uint32_t half) const noexcept;
    std::uint32_t PlaceOf(std::uint32_t half, std::uint32_t registerNumber) const noexcept;

private:
    friend class Numbers;
    struct Piece
    {
        std::uint32_t number, first, count, row, at; // `at` in bytes.
    };
    struct Half
    {
        Stage stage;
        std::uint32_t bytes;
        std::vector<Piece> pieces;
    };
    std::vector<std::string> names[2];
    std::vector<Half> halves;
};

struct Range
{
    std::uint32_t at, bytes;
};

// Of one half in one draw. It stays until the next draw with that half.
struct Block
{
    const std::uint8_t* data = nullptr; // Nothing when there is no such half.
    std::uint32_t bytes = 0;
    // What differs from the draw before with the same half; the first time all that is read. In rising order, whole
    // registers.
    const Range* changed = nullptr;
    std::uint32_t changes = 0;
};

// The values, as the draws come by. For one thread at a time. A copy goes on by itself, for a pass on another thread.
class Numbers
{
public:
    // The shaders must stay as long as this.
    explicit Numbers(const Shaders& all) noexcept : shaders(&all) {}

    // `values` holds four floats for each row. They stay until they are set again, for all shaders. Rows that are not
    // given stay as they were. False, and nothing changed, for a wrong name, more than 256 rows, or a gap below `row`.
    bool Set(Stage stage, std::uint32_t name, const void* values, std::uint32_t rows, std::uint32_t row = 0) noexcept;

    // For registers without a name. They stay until a draw puts a number there.
    bool SetRegisters(Stage stage, std::uint32_t first, const void* values, std::uint32_t count) noexcept;

    // Puts the numbers of a half in its registers. A row that was never set, or has no name, gets what the register
    // held.
    Block Draw(std::uint32_t half) noexcept;

    // The next draw with this half, or with any, gives everything as changed: for a new buffer.
    void Forget(std::uint32_t half) noexcept;
    void ForgetAll() noexcept;

private:
    struct Register
    {
        std::uint64_t bits[2];
    };
    struct Value
    {
        std::vector<Register> rows;
        std::uint64_t version = 0;
    };
    struct Last
    {
        std::vector<Register> data;
        std::vector<std::uint64_t> versions; // Per piece: which version of the number stands in `data`. 0 for none.
        std::vector<Range> changed;
        bool known = false;
    };
    const Shaders* shaders;
    std::vector<Value> values[2];
    std::vector<Last> lasts;
    Register registers[2][REGISTERS] = {};
};
} // namespace septim::numbers

#endif
