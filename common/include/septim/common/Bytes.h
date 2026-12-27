// Plain numbers to bytes and back, for parts that give their whole state to be kept: `Save` and `Restore`. A list of
// what is kept is written once, as a function that takes one of the two below and hands it each number.
//
// The bytes are those of the computer that wrote them. They serve to go on with the same build of a program, not as a
// format of files that must last.
#ifndef SEPTIM_COMMON_BYTES_H
#define SEPTIM_COMMON_BYTES_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

namespace septim
{
namespace common
{
using Bytes = std::vector<std::uint8_t>;

class Writes
{
public:
    explicit Writes(Bytes& to) : bytes(to) {}
    template <class T> void operator()(const T& value) const
    {
        static_assert(std::is_arithmetic<T>::value || std::is_enum<T>::value, "one number at a time");
        const std::uint8_t* from = reinterpret_cast<const std::uint8_t*>(&value);
        bytes.insert(bytes.end(), from, from + sizeof(T));
    }
    // A list: how many, and then each with `one`.
    template <class T, class One> void Each(const std::vector<T>& list, const One& one) const
    {
        (*this)(static_cast<std::uint32_t>(list.size()));
        for (const T& it : list)
            one(it);
    }

private:
    Bytes& bytes;
};

// Behind the end it gives zeros, and says so.
class Reads
{
public:
    Reads(const std::uint8_t* from, std::size_t many) : at(from), left(from != nullptr ? many : 0) {}
    template <class T> void operator()(T& value)
    {
        static_assert(std::is_arithmetic<T>::value || std::is_enum<T>::value, "one number at a time");
        value = T();
        if (sizeof(T) > left)
        {
            left = 0;
            failed = true;
            return;
        }
        std::memcpy(&value, at, sizeof(T));
        at += sizeof(T);
        left -= sizeof(T);
    }
    void operator()(bool& value)
    {
        std::uint8_t byte = 0;
        (*this)(byte);
        value = byte != 0;
    }
    template <class T, class One> void Each(std::vector<T>& list, const One& one)
    {
        std::uint32_t count = 0;
        (*this)(count);
        list.clear();
        if (count > left) // Each takes a byte at least.
        {
            failed = true;
            return;
        }
        list.resize(count);
        for (T& it : list)
            one(it);
    }
    bool Failed() const { return failed; }
    const std::uint8_t* At() const { return at; }
    std::size_t Left() const { return left; }

private:
    const std::uint8_t* at;
    std::size_t left;
    bool failed = false;
};

// FNV-1a. It finds what was damaged by accident, and is no guard against who wants to deceive.
inline std::uint64_t Hash(const std::uint8_t* bytes, std::size_t size)
{
    std::uint64_t hash = 14695981039346656037ull;
    for (std::size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash;
}

// What stands before the numbers: whose they are, of which version, and a hash.
constexpr std::size_t HEAD = 16;
inline void Begin(Bytes& bytes, std::uint32_t mark, std::uint32_t version)
{
    bytes.clear();
    const Writes put(bytes);
    put(mark);
    put(version);
    put(std::uint64_t{0}); // For the hash.
}
// When all is written.
inline void Seal(Bytes& bytes)
{
    const std::uint64_t hash = Hash(bytes.data() + HEAD, bytes.size() - HEAD);
    std::memcpy(bytes.data() + HEAD - sizeof(hash), &hash, sizeof(hash));
}
// Empty when what follows the head is whole, or why not. `name` is what they should have been.
inline std::string Broken(const std::uint8_t* bytes, std::size_t size, std::uint32_t mark, std::uint32_t version,
                          const char* name)
{
    Reads take(bytes, size);
    std::uint32_t its = 0, of = 0;
    std::uint64_t hash = 0;
    take(its);
    take(of);
    take(hash);
    if (size == 0 || bytes == nullptr || its != mark)
        return std::string("this is not ") + name;
    if (of != version)
        return std::string(name) + " of version " + std::to_string(of) + ", and this program knows " +
               std::to_string(version);
    if (take.Failed() || Hash(take.At(), take.Left()) != hash)
        return std::string(name) + ", but damaged or cut off";
    return {};
}
} // namespace common
} // namespace septim

#endif
