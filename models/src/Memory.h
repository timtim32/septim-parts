// The memory of one model: a few large pieces, given back all at once.
#ifndef SEPTIM_MODELS_MEMORY_H
#define SEPTIM_MODELS_MEMORY_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <type_traits>
#include <vector>

namespace septim::models
{

class Memory
{
public:
    // Never gives more than `most` bytes in all. The first piece has `first` bytes.
    Memory(std::size_t first, std::size_t most) : next_(first), left_(most) {}

    // Room for n values that are not made yet. Null if that is too much, or if the computer has no memory left.
    template <class T> T* Take(std::uint64_t n)
    {
        static_assert(std::is_trivially_destructible_v<T>, "nothing in a model is cleaned up one by one");
        static_assert(alignof(T) <= alignof(std::max_align_t));
        if (n > left_ / sizeof(T))
            return nullptr;
        const std::size_t size = static_cast<std::size_t>(n) * sizeof(T);
        std::size_t start = (used_ + alignof(T) - 1) / alignof(T) * alignof(T);
        if (pieces_.empty() || start > pieces_.back().size || size > pieces_.back().size - start)
        {
            const std::size_t piece = std::max({next_, size, std::size_t{4096}});
            std::unique_ptr<std::byte[]> bytes(new (std::nothrow) std::byte[piece]);
            if (!bytes)
                return nullptr;
            pieces_.push_back({std::move(bytes), piece});
            next_ = std::max<std::size_t>(piece / 2, 4096);
            start = 0;
        }
        left_ -= size;
        used_ = start + size;
        return reinterpret_cast<T*>(pieces_.back().bytes.get() + start);
    }

    // To go back to an earlier state, with everything given since then lost.
    struct Mark
    {
        std::size_t pieces, used, left;
    };
    Mark Now() const { return {pieces_.size(), used_, left_}; }
    void Back(const Mark& mark)
    {
        pieces_.resize(mark.pieces);
        used_ = mark.used;
        left_ = mark.left;
    }

    std::size_t Pieces() const { return pieces_.size(); }

private:
    struct Piece
    {
        std::unique_ptr<std::byte[]> bytes;
        std::size_t size = 0;
    };
    std::vector<Piece> pieces_;
    std::size_t used_ = 0; // Of the last piece.
    std::size_t next_;     // The size of the next piece.
    std::size_t left_;
};

} // namespace septim::models

#endif
