// Puts the bytes of made-up files together, for the tests of the parts that read the game's large files.
#ifndef SEPTIM_FILES_TESTS_MADE_H
#define SEPTIM_FILES_TESTS_MADE_H

#include <cstdint>
#include <string>
#include <vector>

namespace madebytes
{
using Bytes = std::vector<std::uint8_t>;

inline void Put(Bytes& to, std::uint32_t value)
{
    for (int i = 0; i < 4; ++i)
        to.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}
// One by one: GCC 12 wrongly warns of a write past the end when a range goes into a vector that was just made.
inline void Put(Bytes& to, const std::string& text)
{
    for (const char c : text)
        to.push_back(static_cast<std::uint8_t>(c));
}
inline void Put(Bytes& to, const Bytes& bytes)
{
    for (const std::uint8_t byte : bytes)
        to.push_back(byte);
}

// As zlib would when nothing can be made smaller; up to 65,535 bytes.
inline Bytes Packed(const std::string& text)
{
    const std::size_t n = text.size();
    Bytes all{0x78, 0x01, 1, static_cast<std::uint8_t>(n), static_cast<std::uint8_t>(n >> 8)};
    all.push_back(static_cast<std::uint8_t>(~n));
    all.push_back(static_cast<std::uint8_t>(~n >> 8));
    Put(all, text);
    std::uint32_t a = 1, b = 0;
    for (const char c : text)
    {
        a = (a + static_cast<std::uint8_t>(c)) % 65521;
        b = (b + a) % 65521;
    }
    for (const std::uint32_t part : {b >> 8, b, a >> 8, a})
        all.push_back(static_cast<std::uint8_t>(part));
    return all;
}
} // namespace madebytes

#endif
