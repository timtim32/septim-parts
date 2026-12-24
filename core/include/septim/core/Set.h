// Values one after another. Taking one out moves the last one into its place. In spite of its name it may hold a value
// twice.
#ifndef SEPTIM_CORE_SET_H
#define SEPTIM_CORE_SET_H

#include "septim/core/Array.h"

namespace septim
{
namespace core
{
// The values lie beside each other. What goes out of the set is let go at once.
template <typename T> class Set
{
public:
    explicit Set(std::uint32_t about = 0) noexcept { Reserve(about); }
    Set(const Set& other) noexcept
    {
        Reserve(other.size);
        for (const T& value : other)
            Add(value);
    }
    Set(Set&& other) noexcept { Swap(other); }
    Set& operator=(Set other) noexcept
    {
        Swap(other);
        return *this;
    }
    ~Set()
    {
        RemoveAll();
        Free();
    }
    void Swap(Set& other) noexcept
    {
        std::swap(values, other.values);
        std::swap(size, other.size);
        std::swap(kept, other.kept);
    }

    std::uint32_t Size() const { return size; }
    const T& operator[](std::uint32_t place) const { return values[place]; }
    T& operator[](std::uint32_t place) { return values[place]; }
    const T* Data() const { return values; }
    const T* begin() const { return values; }
    const T* end() const { return values + size; }

    void Add(T value) noexcept
    {
        if (size == kept)
            MoveTo(kept < 4 ? 4
                            : static_cast<std::uint32_t>(std::min(std::uint64_t{kept} * 2, std::uint64_t{NOWHERE})));
        ::new (static_cast<void*>(values + size)) T(std::move(value));
        ++size;
    }

    // False when it is there already.
    bool AddUnique(T value) noexcept
    {
        if (Find(value) != NOWHERE)
            return false;
        Add(std::move(value));
        return true;
    }

    // The first place, or NOWHERE.
    std::uint32_t Find(const T& value) const
    {
        for (std::uint32_t i = 0; i < size; ++i)
            if (values[i] == value)
                return i;
        return NOWHERE;
    }

    // The last one moves into this place, which must be below the size. Gives what was there.
    T RemoveAt(std::uint32_t place) noexcept
    {
        T old = std::move(values[place]);
        if (place != size - 1)
            values[place] = std::move(values[size - 1]);
        DropLast();
        return old;
    }

    // The rest moves up. Gives what was there.
    T RemoveAtInOrder(std::uint32_t place) noexcept
    {
        T old = std::move(values[place]);
        std::move(values + place + 1, values + size, values + place);
        DropLast();
        return old;
    }

    // Beyond the size nothing happens.
    void ReplaceAt(std::uint32_t place, T value) noexcept
    {
        if (place < size)
            std::swap(values[place], value);
    }

    void RemoveAll() noexcept
    {
        while (size > 0)
        {
            const T old = std::move(values[size - 1]);
            DropLast();
            static_cast<void>(old); // It goes here.
        }
    }

    // Memory for this many, when it is known how many are coming.
    void Reserve(std::uint32_t count) noexcept
    {
        if (count > kept)
            MoveTo(count);
    }

private:
    void DropLast()
    {
        --size;
        values[size].~T();
    }

    void MoveTo(std::uint32_t count)
    {
        T* const to = std::allocator<T>().allocate(count);
        for (std::uint32_t i = 0; i < size; ++i)
        {
            ::new (static_cast<void*>(to + i)) T(std::move(values[i]));
            values[i].~T();
        }
        Free();
        values = to;
        kept = count;
    }
    void Free()
    {
        if (values != nullptr)
            std::allocator<T>().deallocate(values, kept);
    }

    T* values = nullptr;
    std::uint32_t size = 0, kept = 0;
};
} // namespace core
} // namespace septim

#endif
