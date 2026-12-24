// Hands out objects of one type and takes them back. An object keeps what it held, and never moves.
#ifndef SEPTIM_CORE_POOL_H
#define SEPTIM_CORE_POOL_H

#include "septim/core/Set.h"

namespace septim
{
namespace core
{
template <typename T> class Pool
{
public:
    explicit Pool(std::uint32_t about = 8) noexcept : next(about > 0 ? about : 1) {}
    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;
    // All objects end, also those that are out.
    ~Pool()
    {
        for (const Chunk& chunk : chunks)
        {
            for (std::uint32_t i = 0; i < chunk.made; ++i)
                reinterpret_cast<T*>(chunk.places[i].bytes)->~T();
            std::allocator<Place>().deallocate(chunk.places, chunk.count);
        }
    }

    std::uint32_t Out() const { return out; }

    // An object that is not out. It is made once, and not made anew when it comes back: whoever takes it fills it.
    T* Take() noexcept
    {
        ++out;
        Place* place = back;
        if (place != nullptr)
            back = place->next;
        else
        {
            if (chunks.Size() == 0 || Newest().made == Newest().count)
                More();
            place = &Newest().places[Newest().made++];
            ::new (static_cast<void*>(place->bytes)) T();
        }
        place->isOut = true;
        return reinterpret_cast<T*>(place->bytes);
    }

    // Of this pool, or null. Twice does no harm.
    void GiveBack(T* thing) noexcept
    {
        Place* const place = reinterpret_cast<Place*>(thing);
        if (place == nullptr || !place->isOut)
            return;
        place->isOut = false;
        place->next = back;
        back = place;
        --out;
    }

private:
    struct Place
    {
        alignas(T) unsigned char bytes[sizeof(T)]; // First, so that the object and its place have one address.
        Place* next;
        bool isOut;
    };
    struct Chunk
    {
        Place* places;
        std::uint32_t count, made;
    };

    Chunk& Newest() { return chunks[chunks.Size() - 1]; }
    void More()
    {
        chunks.Add({std::allocator<Place>().allocate(next), next, 0});
        next = next < 0x40000000 ? next * 2 : next;
    }

    septim::core::Set<Chunk> chunks;
    Place* back = nullptr;
    std::uint32_t next, out = 0;
};
} // namespace core
} // namespace septim

#endif
