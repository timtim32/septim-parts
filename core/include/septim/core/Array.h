// Places with numbers 0, 1, 2 ... that may be empty: taking something out leaves a hole, so a number that somebody
// keeps stays right. For any number of places.
#ifndef SEPTIM_CORE_ARRAY_H
#define SEPTIM_CORE_ARRAY_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

namespace septim
{
namespace core
{
constexpr std::uint32_t NOWHERE = 0xFFFFFFFF; // No place.

// A place is empty when it holds what `T()` gives: zero, or no pointer. The values lie beside each other. What goes out
// of the array is let go at once.
template <typename T> class Array
{
public:
    explicit Array(std::uint32_t roomAtFirst = 0, std::uint32_t growBy = 1) noexcept : step(growBy)
    {
        SetRoom(roomAtFirst);
    }
    Array(const Array& other) noexcept : step(other.step)
    {
        SetRoom(other.room);
        std::copy(other.places, other.places + other.size, places);
        size = other.size;
        filled = other.filled;
    }
    Array(Array&& other) noexcept : Array() { Swap(other); }
    Array& operator=(Array other) noexcept
    {
        Swap(other);
        return *this;
    }
    ~Array()
    {
        RemoveAll();
        Free();
    }
    void Swap(Array& other) noexcept
    {
        std::swap(places, other.places);
        std::swap(size, other.size);
        std::swap(filled, other.filled);
        std::swap(room, other.room);
        std::swap(step, other.step);
        std::swap(kept, other.kept);
    }

    std::uint32_t Size() const { return size; }     // The highest place in use, and 1.
    std::uint32_t Filled() const { return filled; } // Places that are not empty.
    std::uint32_t Room() const { return room; }     // Places that SetAt may use.
    std::uint32_t Step() const { return step; }
    const T& operator[](std::uint32_t place) const { return places[place]; } // Any place inside the room.
    const T* Data() const { return places; }
    const T* begin() const { return places; }
    const T* end() const { return places + size; }

    // At the end, also when the value is empty. Gives the place.
    std::uint32_t Add(T value) noexcept
    {
        const std::uint32_t place = size;
        if (place >= room)
            Grow(place);
        ++size;
        filled += IsEmpty(value) ? 0U : 1U;
        places[place] = std::move(value);
        return place;
    }

    // `place` must be inside the room. Beyond the size, the size goes along, also for an empty value.
    void SetAt(std::uint32_t place, T value) noexcept
    {
        if (place >= size)
            size = place + 1;
        filled += IsEmpty(value) ? 0U : 1U;
        filled -= IsEmpty(places[place]) ? 0U : 1U;
        std::swap(places[place], value);
    }

    std::uint32_t SetAtGrow(std::uint32_t place, T value) noexcept
    {
        if (place >= room)
            Grow(place);
        SetAt(place, std::move(value));
        return place;
    }

    // In the first hole, or else at the end. NOWHERE for an empty value.
    std::uint32_t AddFirstEmpty(T value) noexcept
    {
        if (IsEmpty(value))
            return NOWHERE;
        if (filled == size)
            return Add(std::move(value));
        const std::uint32_t place = PlaceOf(T());
        SetAt(place, std::move(value));
        return place;
    }

    // The first place that holds it, or NOWHERE. Also for an empty value.
    std::uint32_t Find(const T& value) const { return PlaceOf(value); }

    // Empties the first place that holds it. NOWHERE when there is none, or for an empty value.
    std::uint32_t Remove(const T& value) noexcept
    {
        const std::uint32_t place = IsEmpty(value) ? NOWHERE : PlaceOf(value);
        if (place != NOWHERE)
            RemoveAt(place);
        return place;
    }

    // Gives what was there. The size goes down by one when it was the last place, and never by more.
    T RemoveAt(std::uint32_t place) noexcept
    {
        if (place >= size)
            return T();
        T old = TakeOut(place);
        if (place == size - 1)
            --size;
        return old;
    }

    // Puts the last value in its place, so there is no hole. Gives what was there.
    T RemoveAtAndFill(std::uint32_t place) noexcept
    {
        if (place >= size)
            return T();
        T old = TakeOut(place);
        --size;
        if (place != size)
        {
            places[place] = std::move(places[size]);
            places[size] = T();
        }
        return old;
    }

    // The last place, empty or not. Gives what was there.
    T RemoveEnd() noexcept { return size > 0 ? RemoveAt(size - 1) : T(); }

    // The room stays. The first goes first, here and in SetRoom.
    void RemoveAll() noexcept { CutTo(0); }

    // Lets go of what does not fit.
    void SetRoom(std::uint32_t count) noexcept
    {
        CutTo(count);
        if (count > kept || count < kept / 2)
            MoveTo(count);
        room = count;
    }

    void SetStep(std::uint32_t growBy) noexcept { step = growBy; }

    // The size goes down past the empty places at the end.
    void DropEmptyEnd() noexcept
    {
        while (size > 0 && IsEmpty(places[size - 1]))
            --size;
    }

    // Closes all holes; the room becomes what is needed. Without holes nothing happens.
    void Compact() noexcept
    {
        if (filled == size)
            return;
        std::uint32_t to = 0;
        for (std::uint32_t from = 0; from < size; ++from)
        {
            if (IsEmpty(places[from]))
                continue;
            if (to != from)
            {
                places[to] = std::move(places[from]);
                places[from] = T();
            }
            ++to;
        }
        size = filled;
        SetRoom(filled);
    }

private:
    static bool IsEmpty(const T& value) { return value == T(); }

    std::uint32_t PlaceOf(const T& value) const
    {
        for (std::uint32_t i = 0; i < size; ++i)
            if (places[i] == value)
                return i;
        return NOWHERE;
    }

    T TakeOut(std::uint32_t place)
    {
        T old = std::move(places[place]);
        places[place] = T();
        filled -= IsEmpty(old) ? 0U : 1U;
        return old;
    }

    // From the first to the last. Each leaves a hole before it goes, so that the array is right at any moment: letting go
    // of one may lead back here, and even put something in.
    void CutTo(std::uint32_t most)
    {
        while (size > most)
        {
            for (std::uint32_t place = most; place < size; ++place)
            {
                const T old = TakeOut(place);
                static_cast<void>(old); // It goes here.
            }
            while (size > most && IsEmpty(places[size - 1]))
                --size;
        }
    }

    // For a place beyond the room.
    void Grow(std::uint32_t place)
    {
        const std::uint32_t by = step > 0 ? step : 1;
        if (place >= kept || by > kept - place)
            GrowMemory(std::uint64_t{place} + by);
        room = place + by;
    }
    // At least twice as much, whatever the step is.
    void GrowMemory(std::uint64_t wanted)
    {
        MoveTo(static_cast<std::uint32_t>(
            std::min(std::max({wanted, std::uint64_t{kept} * 2, std::uint64_t{4}}), std::uint64_t{NOWHERE})));
    }

    // Every place that is kept holds a value, and those beyond the size an empty one.
    void MoveTo(std::uint32_t count)
    {
        T* const to = count > 0 ? std::allocator<T>().allocate(count) : nullptr;
        for (std::uint32_t i = 0; i < size; ++i)
            ::new (static_cast<void*>(to + i)) T(std::move(places[i]));
        for (std::uint32_t i = size; i < count; ++i)
            ::new (static_cast<void*>(to + i)) T();
        Free();
        places = to;
        kept = count;
    }
    void Free()
    {
        for (std::uint32_t i = 0; i < kept; ++i)
            places[i].~T();
        if (places != nullptr)
            std::allocator<T>().deallocate(places, kept);
    }

    T* places = nullptr;
    std::uint32_t size = 0, filled = 0, room = 0, step = 1;
    std::uint32_t kept = 0; // Places in memory: the room or more.
};
} // namespace core
} // namespace septim

#endif
