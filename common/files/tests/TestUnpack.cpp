#include "septim/files/Source.h"
#include "septim/files/Unpack.h"

#include "Check.h"
#include "Packed.h"

#include <cstring>
#include <string>
#include <utility>
#include <vector>

using namespace septim::files;

namespace
{
using Bytes = std::vector<std::uint8_t>;

Bytes FromHex(const char* text)
{
    const auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    Bytes bytes;
    for (; *text != 0; text += 2)
        bytes.push_back(static_cast<std::uint8_t>(digit(text[0]) << 4 | digit(text[1])));
    return bytes;
}

struct Chance
{
    std::uint32_t state = 1;
    std::uint32_t Next() { return state = (state * 1103515245u + 12345u) & 0x7FFFFFFFu; }
};

std::string Words()
{
    const char* const words[] = {"door ", "lamp ", "table ", "bowl ", "chair ", "of ", "the ", "and ", "wood\n"};
    Chance chance;
    std::string all;
    while (all.size() < 3000)
        all += words[(chance.Next() >> 16) % 9];
    return all;
}

// Sixteen bytes of which each comes as often as the two before it together: that asks for codes of up to 15 bits.
std::string Rare()
{
    std::string all;
    for (std::size_t i = 0, a = 1, b = 1; i < 16; ++i, b += std::exchange(a, b))
        all.append(a, static_cast<char>(i));
    Chance chance;
    for (std::size_t i = all.size() - 1; i > 0; --i)
        std::swap(all[i], all[(chance.Next() >> 8) % (i + 1)]);
    return all;
}

// With guards around it, to see that nothing is written outside.
const char* Try(const Bytes& packed, std::size_t full, std::string& to)
{
    std::string room(full + 32, '#');
    const char* const wrong = Unpack(packed.data(), packed.size(), &room[16], full);
    CHECK(room.substr(0, 16) == std::string(16, '#'));
    CHECK(room.substr(full + 16) == std::string(16, '#'));
    to = room.substr(16, full);
    return wrong;
}

void Good(const char* hex, const std::string& expected)
{
    std::string got;
    const char* const wrong = Try(FromHex(hex), expected.size(), got);
    CHECK_EQ(std::string(wrong == nullptr ? "" : wrong), "");
    CHECK(got == expected);
}
} // namespace

TEST_CASE("unpack: fixed codes, codes of its own, and long codes")
{
    Good(packed::FIXED, "a lamp, a lamp, a lamp and a door");
    Good(packed::WORDS, Words());
    Good(packed::RARE, Rare());
}

TEST_CASE("unpack: bytes that were not packed")
{
    // Two blocks: "ab", and "c", which is the last.
    const Bytes bytes{0x78, 0x01, 0, 2, 0, 0xFD, 0xFF, 'a', 'b', 1, 1, 0, 0xFE, 0xFF, 'c', 0x02, 0x4D, 0x01, 0x27};
    std::string got;
    CHECK(Try(bytes, 3, got) == nullptr);
    CHECK_EQ(got, "abc");
    // What stands behind it does not matter.
    Bytes more = bytes;
    more.push_back(7);
    CHECK(Try(more, 3, got) == nullptr);
}

TEST_CASE("unpack: another size than promised")
{
    const Bytes bytes = FromHex(packed::WORDS);
    const std::size_t full = Words().size();
    std::string got;
    CHECK_EQ(std::string(Try(bytes, full - 1, got)), "the packed bytes give more than the file says");
    CHECK_EQ(std::string(Try(bytes, full + 1, got)), "the packed bytes give less than the file says");
    CHECK(Try(bytes, 0, got) != nullptr);
}

TEST_CASE("unpack: cut off anywhere, and any bit turned")
{
    for (const auto& [hex, full] : {std::pair(packed::FIXED, std::size_t{33}), std::pair(packed::WORDS, Words().size()),
                                    std::pair(packed::RARE, Rare().size())})
    {
        const Bytes bytes = FromHex(hex);
        std::string got;
        int taken = 0;
        for (std::size_t n = 0; n < bytes.size(); ++n)
            taken += Try(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(n)), full, got) == nullptr;
        CHECK_EQ(taken, 0);
        const std::string right = Try(bytes, full, got) == nullptr ? got : "";
        for (std::size_t bit = 0; bit < bytes.size() * 8; ++bit)
        {
            Bytes other = bytes;
            other[bit / 8] ^= static_cast<std::uint8_t>(1 << bit % 8);
            // Taken only if it still says the same.
            taken += Try(other, full, got) == nullptr && got != right;
        }
        // The checksum is a weak one: in one case it is the same for other words. zlib itself takes that one too.
        CHECK_EQ(taken, hex == packed::WORDS ? 1 : 0);
    }
}

TEST_CASE("unpack: how much can come out")
{
    CHECK(CanBecome(10, 10320));
    CHECK(!CanBecome(10, 10321));
    CHECK(!CanBecome(0, 1));
    CHECK(!CanBecome(100, 0xFFFFFFFF));
}

TEST_CASE("source: only what is there")
{
    const std::uint8_t bytes[] = {1, 2, 3, 4};
    const Source source = InMemory(bytes, 4);
    std::uint8_t to[4] = {};
    CHECK(source.Read(1, to, 3));
    CHECK_EQ(U16(to), 0x0302);
    CHECK(source.Read(4, to, 0));
    CHECK(!source.Read(2, to, 3));
    CHECK(!source.Read(5, to, 0));
    CHECK(!source.Read(~std::uint64_t{0}, to, 2));
    CHECK_EQ(U32(bytes), 0x04030201u);
}
