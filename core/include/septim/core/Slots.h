// Memory for many small things of one type that never move. Each list has its own, so two lists never wait for each
// other.
#ifndef SEPTIM_CORE_SLOTS_H
#define SEPTIM_CORE_SLOTS_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace septim
{
namespace core
{
// It gives memory only: whoever takes it makes the thing and ends it.
template <typename T> class Slots
{
public:
    Slots() = default;
    Slots(const Slots&) = delete;
    Slots& operator=(const Slots&) = delete;
    ~Slots() { FreeAll(nullptr); }
    void Swap(Slots& other) noexcept
    {
        std::swap(chunks, other.chunks);
        std::swap(back, other.back);
        std::swap(fresh, other.fresh);
        std::swap(freshEnd, other.freshEnd);
    }

    void* Take() noexcept
    {
        if (back != nullptr)
        {
            Slot* const slot = back;
            back = slot->link.next;
            return slot;
        }
        if (fresh == freshEnd)
            More(chunks == nullptr ? 4 : chunks->link.count * 2);
        return fresh++;
    }

    void Give(void* thing) noexcept
    {
        Slot* const slot = static_cast<Slot*>(thing);
        slot->link.next = back;
        back = slot;
    }

    // Everything is given back at once. Little memory is kept for the next time, much is not.
    void Clear() noexcept
    {
        Slot* const newest = chunks;
        const bool keep = newest != nullptr && newest->link.count * sizeof(Slot) <= 4096;
        FreeAll(keep ? newest : nullptr);
        back = nullptr;
        fresh = keep ? newest + 1 : nullptr;
        freshEnd = keep ? newest + newest->link.count : nullptr;
    }

private:
    // The first slot of a chunk holds the chunk before it and its own size. A slot that was given back holds the next
    // one.
    union Slot
    {
        struct
        {
            Slot* next;
            std::size_t count;
        } link;
        alignas(T) unsigned char bytes[sizeof(T)];
    };

    void More(std::size_t count)
    {
        Slot* const chunk = std::allocator<Slot>().allocate(count);
        chunk->link.next = chunks;
        chunk->link.count = count;
        chunks = chunk;
        fresh = chunk + 1;
        freshEnd = chunk + count;
    }
    void FreeAll(Slot* but)
    {
        while (chunks != nullptr)
        {
            Slot* const chunk = chunks;
            chunks = chunk->link.next;
            if (chunk != but)
                std::allocator<Slot>().deallocate(chunk, chunk->link.count);
        }
        chunks = but;
        if (but != nullptr)
            but->link.next = nullptr;
    }

    Slot* chunks = nullptr; // The newest and largest first.
    Slot* back = nullptr;
    Slot *fresh = nullptr, *freshEnd = nullptr; // Never used, in the newest chunk.
};
} // namespace core
} // namespace septim

#endif
