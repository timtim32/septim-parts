// Damages the bytes of a file by chance. The same numbers give the same damage on every computer.
#ifndef SEPTIM_DAMAGE_DAMAGE_H
#define SEPTIM_DAMAGE_DAMAGE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace damage
{
using Bytes = std::vector<std::uint8_t>;

// A file that a reader should take as it is.
struct Good
{
    std::string name;
    Bytes bytes;
};

// Numbers that look like chance. Those of the standard library differ from one library to the next.
class Chance
{
public:
    explicit Chance(std::uint64_t start) : m_state(start) {}
    std::uint64_t Next();
    std::size_t Below(std::size_t n) { return n == 0 ? 0 : static_cast<std::size_t>(Next() % n); }
    bool OneIn(std::size_t n) { return Below(n) == 0; }

private:
    std::uint64_t m_state;
};

// Damages one of the files in one to four ways. `what` says which, for people.
Bytes Damaged(const std::vector<Good>& files, std::size_t which, Chance& chance, std::string& what);
} // namespace damage

#endif
