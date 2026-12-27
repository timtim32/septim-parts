#include "septim/files/Unpack.h"

#include <algorithm>
#include <cstring>

namespace septim::files
{
namespace
{
constexpr const char* TOO_EARLY = "the packed bytes end too early";
constexpr const char* TOO_LONG = "the packed bytes give more than the file says";
constexpr const char* DAMAGED = "the packed bytes are damaged";

constexpr int LONGEST = 15; // Bits in a code, RFC 1951, 3.2.7.
constexpr int QUICK = 10;   // Codes up to so many bits are found in one look.

// The bits of the file, the lowest of each byte first. Past the end come zeros, and then `count` goes below zero.
struct Bits
{
    const std::uint8_t* at;
    const std::uint8_t* end;
    std::uint64_t hold = 0;
    int count = 0;

    // At least 56 bits, or all that are left. `hold` may have true bits above `count`: they are laid over themselves
    // later.
    void Fill()
    {
        if (count < 0)
            return;
        if (end - at >= 8)
        {
            std::uint64_t next = 0;
            for (int i = 0; i < 8; ++i)
                next |= std::uint64_t{at[i]} << (8 * i);
            hold |= next << count;
            at += (63 - count) >> 3;
            count |= 56;
            return;
        }
        for (; count <= 56 && at < end; count += 8)
            hold |= std::uint64_t{*at++} << count;
    }
    // n up to 32, out of what Fill gave.
    std::uint32_t Take(int n)
    {
        const std::uint32_t bits = static_cast<std::uint32_t>(hold & ((std::uint64_t{1} << n) - 1));
        hold >>= n;
        count -= n;
        return bits;
    }
    // To the next whole byte of the file, with nothing held.
    void ToByte()
    {
        at -= count >> 3;
        hold = 0;
        count = 0;
    }
};

struct Codes
{
    std::uint16_t quick[1 << QUICK]; // Symbol * 16 + bits; 0 where the code is longer or does not exist.
    std::uint16_t count[LONGEST + 1];
    std::uint16_t symbols[288]; // In the order of their codes.

    // False when there are more codes than bits can tell apart. Too few is allowed: a code that is missing is found out
    // when it is used.
    bool Make(const std::uint8_t* bits, int n)
    {
        std::memset(quick, 0, sizeof quick);
        std::memset(count, 0, sizeof count);
        for (int i = 0; i < n; ++i)
            ++count[bits[i]];
        count[0] = 0;
        int left = 1;
        std::uint32_t next[LONGEST + 2] = {}, place[LONGEST + 2] = {};
        for (int i = 1; i <= LONGEST; ++i)
        {
            left = left * 2 - count[i];
            if (left < 0)
                return false;
            next[i + 1] = (next[i] + count[i]) << 1;
            place[i + 1] = place[i] + count[i];
        }
        for (int i = 0; i < n; ++i)
        {
            const int length = bits[i];
            if (length == 0)
                continue;
            symbols[place[length]++] = static_cast<std::uint16_t>(i);
            const std::uint32_t code = next[length]++;
            if (length > QUICK)
                continue;
            // A code stands in the file with its highest bit first.
            std::uint32_t turned = 0;
            for (int k = 0; k < length; ++k)
                turned |= (code >> k & 1) << (length - 1 - k);
            for (std::uint32_t k = turned; k < (1u << QUICK); k += 1u << length)
                quick[k] = static_cast<std::uint16_t>(i << 4 | length);
        }
        return true;
    }

    // -1 for a code that does not exist.
    int Next(Bits& in) const
    {
        const std::uint32_t found = quick[in.hold & ((1u << QUICK) - 1)];
        if (found != 0)
        {
            in.hold >>= found & 15;
            in.count -= static_cast<int>(found & 15);
            return static_cast<int>(found >> 4);
        }
        int code = 0, first = 0, before = 0;
        for (int length = 1; length <= LONGEST; ++length)
        {
            code |= static_cast<int>(in.Take(1));
            if (code - first < count[length])
                return symbols[before + code - first];
            before += count[length];
            first = (first + count[length]) << 1;
            code <<= 1;
        }
        return -1;
    }
};

// RFC 1951, 3.2.5.
constexpr std::uint16_t LENGTHS[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                       31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::uint8_t LENGTH_BITS[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                          2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::uint16_t DISTANCES[30] = {1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
                                         33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
                                         1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};

struct Out
{
    std::uint8_t* start;
    std::uint8_t* at;
    std::uint8_t* end;
};

const char* Stored(Bits& in, Out& out)
{
    in.ToByte();
    if (in.end - in.at < 4)
        return TOO_EARLY;
    const unsigned size = in.at[0] | in.at[1] << 8, other = in.at[2] | in.at[3] << 8;
    in.at += 4;
    if ((size ^ other) != 0xFFFF)
        return DAMAGED;
    if (static_cast<std::size_t>(in.end - in.at) < size)
        return TOO_EARLY;
    if (static_cast<std::size_t>(out.end - out.at) < size)
        return TOO_LONG;
    std::copy_n(in.at, size, out.at);
    in.at += size;
    out.at += size;
    return nullptr;
}

const char* Coded(Bits& in, Out& out, const Codes& symbols, const Codes& distances)
{
    for (;;)
    {
        // The longest that follows takes 15 + 5 + 15 + 13 bits.
        if (in.count < 48)
            in.Fill();
        const int symbol = symbols.Next(in);
        if (in.count < 0)
            return TOO_EARLY;
        if (symbol < 0 || symbol > 285)
            return DAMAGED;
        if (symbol < 256)
        {
            if (out.at == out.end)
                return TOO_LONG;
            *out.at++ = static_cast<std::uint8_t>(symbol);
            continue;
        }
        if (symbol == 256)
            return nullptr;
        const std::size_t length = LENGTHS[symbol - 257] + in.Take(LENGTH_BITS[symbol - 257]);
        const int far = distances.Next(in);
        if (far < 0 || far > 29)
            return in.count < 0 ? TOO_EARLY : DAMAGED;
        const std::size_t back = DISTANCES[far] + in.Take(far < 4 ? 0 : far / 2 - 1);
        if (in.count < 0)
            return TOO_EARLY;
        if (back > static_cast<std::size_t>(out.at - out.start))
            return DAMAGED;
        const std::size_t room = static_cast<std::size_t>(out.end - out.at);
        if (length > room)
            return TOO_LONG;
        const std::uint8_t* from = out.at - back;
        std::uint8_t* const until = out.at + length;
        // Eight at a time, which may write up to seven too many: those are written over, or fall within the room.
        if (back >= 8 && room >= length + 7)
            for (; out.at < until; out.at += 8, from += 8)
                std::memcpy(out.at, from, 8);
        else
            for (; out.at < until; ++out.at, ++from)
                *out.at = *from;
        out.at = until;
    }
}

// RFC 1951, 3.2.7: the codes stand in the file as their lengths, which are packed themselves.
const char* ReadCodes(Bits& in, Codes& symbols, Codes& distances)
{
    in.Fill();
    const int many = static_cast<int>(in.Take(5)) + 257, manyFar = static_cast<int>(in.Take(5)) + 1;
    const int manyFirst = static_cast<int>(in.Take(4)) + 4;
    if (many > 286 || manyFar > 30)
        return DAMAGED;
    constexpr std::uint8_t ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    std::uint8_t bits[286 + 30] = {};
    for (int i = 0; i < manyFirst; ++i)
    {
        if (in.count < 3)
            in.Fill();
        bits[ORDER[i]] = static_cast<std::uint8_t>(in.Take(3));
    }
    if (in.count < 0)
        return TOO_EARLY;
    if (!symbols.Make(bits, 19))
        return DAMAGED;
    std::memset(bits, 0, 19);
    for (int i = 0; i < many + manyFar;)
    {
        in.Fill();
        const int symbol = symbols.Next(in);
        std::uint8_t value = 0;
        int times = 1;
        if (symbol < 0 || (symbol == 16 && i == 0))
            return in.count < 0 ? TOO_EARLY : DAMAGED;
        if (symbol < 16)
            value = static_cast<std::uint8_t>(symbol);
        else if (symbol == 16)
        {
            value = bits[i - 1];
            times = 3 + static_cast<int>(in.Take(2));
        }
        else
            times = symbol == 17 ? 3 + static_cast<int>(in.Take(3)) : 11 + static_cast<int>(in.Take(7));
        if (in.count < 0)
            return TOO_EARLY;
        if (times > many + manyFar - i)
            return DAMAGED;
        std::memset(bits + i, value, static_cast<std::size_t>(times));
        i += times;
    }
    return symbols.Make(bits, many) && distances.Make(bits + many, manyFar) ? nullptr : DAMAGED;
}

// RFC 1951, 3.2.6.
void FixedCodes(Codes& symbols, Codes& distances)
{
    std::uint8_t bits[288];
    for (int i = 0; i < 288; ++i)
        bits[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    symbols.Make(bits, 288);
    std::memset(bits, 5, 30);
    distances.Make(bits, 30);
}

// Adler-32, RFC 1950, 8.2. After 5552 bytes the second sum could become too large for 32 bits.
std::uint32_t Checksum(const std::uint8_t* at, std::size_t size)
{
    std::uint32_t a = 1, b = 0;
    while (size > 0)
    {
        const std::size_t n = std::min<std::size_t>(size, 5552);
        for (std::size_t i = 0; i < n; ++i)
        {
            a += at[i];
            b += a;
        }
        a %= 65521;
        b %= 65521;
        at += n;
        size -= n;
    }
    return b << 16 | a;
}
} // namespace

const char* Unpack(const void* packed, std::size_t size, void* to, std::size_t full) noexcept
{
    const std::uint8_t* const bytes = static_cast<const std::uint8_t*>(packed);
    if (size < 6)
        return TOO_EARLY;
    // Method 8, a window of at most 32 KB, no dictionary, and a check of these two bytes: RFC 1950, 2.2.
    if ((bytes[0] & 15) != 8 || bytes[0] >> 4 > 7 || (bytes[1] & 32) != 0 || (bytes[0] << 8 | bytes[1]) % 31 != 0)
        return "not packed by zlib";
    Bits in{bytes + 2, bytes + size};
    std::uint8_t* const start = static_cast<std::uint8_t*>(to);
    Out out{start, start, start + full};
    Codes symbols, distances;
    for (bool last = false; !last;)
    {
        in.Fill();
        last = in.Take(1) != 0;
        const std::uint32_t way = in.Take(2);
        if (in.count < 0)
            return TOO_EARLY;
        const char* wrong = nullptr;
        if (way == 0)
            wrong = Stored(in, out);
        else if (way == 3)
            wrong = DAMAGED;
        else
        {
            if (way == 1)
                FixedCodes(symbols, distances);
            else
                wrong = ReadCodes(in, symbols, distances);
            if (wrong == nullptr)
                wrong = Coded(in, out, symbols, distances);
        }
        if (wrong != nullptr)
            return wrong;
    }
    if (out.at != out.end)
        return "the packed bytes give less than the file says";
    in.ToByte();
    if (in.end - in.at < 4)
        return TOO_EARLY;
    const std::uint32_t sum = std::uint32_t{in.at[0]} << 24 | in.at[1] << 16 | in.at[2] << 8 | in.at[3];
    return sum == Checksum(start, full) ? nullptr : "the checksum of the packed bytes is wrong";
}
} // namespace septim::files
