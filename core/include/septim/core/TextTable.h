// Tables with a text as key, that ends in a zero byte. Capitals are treated in an odd way, and the game depends on it:
// "Torch" and "torch" are equal, but that is only noticed when their orders have the same remainder. Otherwise they are
// two items.
#ifndef SEPTIM_CORE_TEXTTABLE_H
#define SEPTIM_CORE_TEXTTABLE_H

#include "septim/core/Table.h"

#include <cstring>

namespace septim
{
namespace core
{
// For this order capitals and small letters differ. A byte counts with its sign, on every processor.
inline std::uint32_t OrderOfText(const char* text)
{
    std::uint32_t order = 0;
    for (; *text != 0; ++text)
        order = order * 33 + static_cast<std::uint32_t>(static_cast<signed char>(*text));
    return order;
}

// Only A to Z are the same as a to z. Other bytes must be exactly equal.
inline bool EqualText(const char* a, const char* b)
{
    const auto small = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; };
    for (; small(*a) == small(*b); ++a, ++b)
        if (*a == 0)
            return true;
    return false;
}

// The table keeps the text of the caller, who must keep it as long as the item is there. With a new value comes the new
// text.
struct BorrowedText : PlainRules
{
    std::uint32_t Order(const char* key) const { return OrderOfText(key); }
    bool Equal(const char* a, const char* b) const { return EqualText(a, b); }
    template <typename V> void Changed(const char*& key, V& value, const char*& newKey, V& newValue) const
    {
        key = newKey;
        std::swap(value, newValue);
    }
};

// The table has a copy of its own until the item goes. With a new value it keeps the first text.
struct OwnText : PlainRules
{
    std::uint32_t Order(const char* key) const { return OrderOfText(key); }
    bool Equal(const char* a, const char* b) const { return EqualText(a, b); }
    template <typename V> void Added(const char*& key, V&) const
    {
        const std::size_t bytes = std::strlen(key) + 1;
        key = static_cast<const char*>(std::memcpy(std::allocator<char>().allocate(bytes), key, bytes));
    }
    template <typename V> void Goes(const char*& key, V&) const
    {
        std::allocator<char>().deallocate(const_cast<char*>(key), std::strlen(key) + 1);
    }
};

template <typename V> using TextTable = Table<const char*, V, OwnText>;
template <typename V> using BorrowedTextTable = Table<const char*, V, BorrowedText>;
} // namespace core
} // namespace septim

#endif
