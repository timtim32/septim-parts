#include "Damage.h"

#include <algorithm>
#include <iterator>

namespace damage
{
namespace
{
using std::to_string;

constexpr std::uint32_t HUGE_ONES[] = {0,          1,          2,          0x7F,       0xFF,       0x7FFF,
                                       0x8000,     0xFFFF,     0x10000,    0x10001,    1000000,    0x7FFFFFFF,
                                       0x80000000, 0xFFFFFFFF, 0xFFFFFFFC, 0x40000000, 0x55555556, 0x2AAAAAAB,
                                       0x15555556, 0xAAAAAAAB, 0x20000001, 0x7F800000, 0xFF800000, 0x7FC00000,
                                       0x7F7FFFFF, 0xFF7FFFFF, 0x00000001, 0x4F800000};
constexpr char LETTERS[] = "0123456789.-+eE {}\n\t";

std::ptrdiff_t Signed(std::size_t n) { return static_cast<std::ptrdiff_t>(n); }

// Most of what a reader decides on stands at the begin, and most sizes are whole numbers of four bytes from there.
std::size_t Place(const Bytes& bytes, Chance& chance)
{
    std::size_t room = bytes.size();
    if (chance.OneIn(3))
        room = std::min<std::size_t>(room, 128);
    const std::size_t at = chance.Below(room);
    return chance.OneIn(2) ? at & ~std::size_t{3} : at;
}

// Of a piece: mostly short, now and then up to the whole file.
std::size_t Length(std::size_t most, Chance& chance)
{
    constexpr std::size_t MOST[] = {4, 16, 64, 1024, static_cast<std::size_t>(-1)};
    most = std::min(most, MOST[chance.Below(std::size(MOST))]);
    return most == 0 ? 0 : 1 + chance.Below(most);
}

std::string OneDamage(Bytes& bytes, const std::vector<Good>& files, Chance& chance)
{
    const std::size_t at = Place(bytes, chance), rest = bytes.size() - at;
    const auto place = bytes.begin() + Signed(at);
    const std::size_t length = Length(rest, chance);
    const std::string where = " at " + to_string(at), piece = to_string(length) + " bytes" + where;
    switch (chance.Below(12))
    {
    case 0:
    {
        // Anywhere, or only the last few bytes gone.
        const std::size_t size = chance.OneIn(3) ? bytes.size() - std::min(bytes.size(), 1 + chance.Below(8)) : at;
        bytes.resize(size);
        return "cut off" + (" at " + to_string(size));
    }
    case 1:
    case 2:
    {
        const std::size_t bit = chance.Below(8);
        *place = static_cast<std::uint8_t>(*place ^ 1u << bit);
        return "bit " + to_string(bit) + " turned" + where;
    }
    case 3:
    case 4:
    case 5:
    {
        const std::uint32_t number = HUGE_ONES[chance.Below(std::size(HUGE_ONES))];
        const std::size_t size = std::min(rest, chance.OneIn(4) ? std::size_t{2} : std::size_t{4});
        for (std::size_t i = 0; i < size; ++i)
            place[Signed(i)] = static_cast<std::uint8_t>(number >> 8 * i);
        return to_string(size) + " bytes of the number " + to_string(number) + where;
    }
    case 6: // A number that is a little off, or a few times too large.
    {
        const std::uint8_t before = *place;
        const std::size_t how = chance.Below(4);
        *place = static_cast<std::uint8_t>(how == 0   ? before + 1
                                           : how == 1 ? before - 1
                                           : how == 2 ? before * 2
                                                      : before + 7);
        return "a byte from " + to_string(before) + " to " + to_string(*place) + where;
    }
    case 7:
    {
        const Bytes twice(place, place + Signed(length));
        bytes.insert(place + Signed(length), twice.begin(), twice.end());
        return "twice: " + piece;
    }
    case 8:
        bytes.erase(place, place + Signed(length));
        return "gone: " + piece;
    case 9: // Two pieces that change places.
    {
        const std::size_t second = chance.Below(length + 1);
        std::rotate(place, place + Signed(second), place + Signed(length));
        return "swapped after " + to_string(second) + ": " + piece;
    }
    case 10:
    {
        const std::size_t how = chance.Below(3);
        for (std::size_t i = 0; i < length; ++i)
            place[Signed(i)] = how == 0   ? std::uint8_t{0}
                               : how == 1 ? static_cast<std::uint8_t>(chance.Next())
                                          : static_cast<std::uint8_t>(LETTERS[chance.Below(sizeof LETTERS - 1)]);
        return (how == 0 ? "zeros: " : how == 1 ? "chance: " : "letters: ") + piece;
    }
    default:
    {
        const Good& other = files[chance.Below(files.size())];
        const std::size_t from = chance.Below(other.bytes.size());
        const std::size_t size = Length(other.bytes.size() - from, chance);
        const auto first = other.bytes.begin() + Signed(from);
        bytes.insert(place, first, first + Signed(size));
        return to_string(size) + " bytes from " + to_string(from) + " of " + other.name + " put in" + where;
    }
    }
}
} // namespace

std::uint64_t Chance::Next()
{
    // [doc] Steele, Lea and Flood, "Fast splittable pseudorandom number generators", 2014.
    m_state += 0x9E3779B97F4A7C15u;
    std::uint64_t z = m_state;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
    z = (z ^ z >> 27) * 0x94D049BB133111EBu;
    return z ^ z >> 31;
}

Bytes Damaged(const std::vector<Good>& files, std::size_t which, Chance& chance, std::string& what)
{
    Bytes bytes = files[which].bytes;
    what = files[which].name;
    for (std::size_t times = chance.OneIn(2) ? 1 : 1 + chance.Below(4); times > 0 && !bytes.empty(); --times)
        what += "; " + OneDamage(bytes, files, chance);
    return bytes;
}
} // namespace damage
