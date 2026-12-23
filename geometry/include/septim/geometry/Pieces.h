// Hands out pieces of large shared buffers and takes them back. It knows only numbers, not the graphics card: the caller
// makes the buffers. One thread at a time.
#ifndef SEPTIM_GEOMETRY_PIECES_H
#define SEPTIM_GEOMETRY_PIECES_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace septim::geometry
{

// Counted in rows, or in triangle numbers: use one Pieces for each size of a row, and one for the triangle numbers.
struct Piece
{
    std::uint32_t buffer = 0, first = 0, count = 0;
    std::uint32_t id = 0; // For GiveBack.
};

class Pieces
{
public:
    // So many rows go in one buffer. A piece that is larger gets a buffer of its own.
    explicit Pieces(std::uint32_t perBuffer);

    // owner: whatever the caller wants to know the mesh by. Nothing comes back for a count of 0 or above 2^31 - 1. When
    // Buffers() is larger afterwards, the caller has a new buffer to make.
    std::optional<Piece> Take(std::uint32_t count, std::uint64_t owner);

    // The piece is free again after Done with this moment or a later one. A moment can be the number of the last frame that
    // used the piece. False when it is not a piece that is handed out.
    bool GiveBack(const Piece& piece, std::uint64_t moment);

    // The card is done with everything up to this moment.
    void Done(std::uint64_t moment);

    std::uint32_t Buffers() const { return static_cast<std::uint32_t>(buffers_.size()); }
    // How many rows a buffer has. 0: it was dropped, and its number can be used again for a new one.
    std::uint32_t SizeOf(std::uint32_t buffer) const { return buffers_[buffer].size; }
    // How many rows of a buffer are not free.
    std::uint32_t UsedOf(std::uint32_t buffer) const { return buffers_[buffer].used; }

    // Forgets a buffer in which everything is free, so that the caller can drop it too. False if it is not so.
    bool Drop(std::uint32_t buffer);

    // Calls f(piece, owner) for each piece of a buffer that is handed out, from its beginning on.
    template <class F> void ForEach(std::uint32_t buffer, F f) const
    {
        for (std::uint32_t i = buffers_[buffer].head; i != NONE; i = spans_[i].next)
        {
            const Span& s = spans_[i];
            if (s.state == State::Taken)
                f(Piece{s.buffer, s.first, s.count, i}, s.owner);
        }
    }

private:
    static constexpr std::uint32_t NONE = 0xFFFFFFFF;
    enum class State : std::uint8_t
    {
        Unused, // Not part of any buffer.
        Free,
        Taken,
        Waiting // Given back, but the card may still use it.
    };
    // The spans of a buffer follow each other without gaps, and two free ones never stand side by side.
    struct Span
    {
        std::uint32_t buffer = 0, first = 0, count = 0;
        std::uint32_t previous = NONE, next = NONE;
        State state = State::Unused;
        std::uint64_t owner = 0;
    };
    struct Buffer
    {
        std::uint32_t size = 0, used = 0, head = NONE;
    };

    std::uint32_t NewSpan();
    void NewBuffer(std::uint32_t size);
    void Free(std::uint32_t span);
    std::pair<std::uint32_t, std::uint32_t> KeyOf(std::uint32_t span) const { return {spans_[span].count, span}; }

    std::uint32_t perBuffer_;
    std::vector<Buffer> buffers_;
    std::vector<Span> spans_;
    std::vector<std::uint32_t> unused_;                      // Spans that can be used again.
    std::set<std::pair<std::uint32_t, std::uint32_t>> free_; // Count and span, so the smallest that fits is found fast.
    std::vector<std::pair<std::uint64_t, std::uint32_t>> waiting_; // Moment and span; a heap with the earliest on top.
};

} // namespace septim::geometry

#endif
