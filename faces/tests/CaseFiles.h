// Reads the made-up files and the cases about them, in tests/cases.
#ifndef SEPTIM_FACES_CASE_FILES_H
#define SEPTIM_FACES_CASE_FILES_H

#include "Json.h"
#include "septim/faces/Sums.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using File = std::vector<std::uint8_t>;

inline File Load(const std::string& name)
{
    std::ifstream file(SEPTIM_FACES_CASES + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// The cases, or nothing when they are not there.
inline std::vector<json::Value> Cases(const std::string& name)
{
    const File file = Load(name);
    json::Value all;
    return json::Reader::Read(std::string(file.begin(), file.end()), all) ? all.list : std::vector<json::Value>();
}

inline bool EndsWith(const std::string& text, const std::string& end)
{
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// A number that is written as its 32 bits.
inline float Bits(const json::Value& value)
{
    const auto bits = static_cast<std::uint32_t>(std::strtoul(value.text.c_str(), nullptr, 16));
    float number;
    std::memcpy(&number, &bits, 4);
    return number;
}

// All numbers of a list, also of lists in it.
inline void Flatten(const json::Value& value, std::vector<float>& to)
{
    for (const json::Value& v : value.list)
        if (v.kind == json::Value::Kind::Text)
            to.push_back(Bits(v));
        else
            Flatten(v, to);
}
inline std::vector<float> Numbers(const json::Value& value)
{
    std::vector<float> numbers;
    Flatten(value, numbers);
    return numbers;
}

inline septim::faces::Row RowOf(const std::vector<float>& numbers) { return {numbers.data(), numbers.size()}; }

// How far the two are apart, as a part of what BEHAVIOUR.md allows: one in a million of the largest number, and never
// less than 0.000001. Above 1 is wrong.
inline double Apart(const std::vector<float>& a, const std::vector<float>& b, double largest = 0)
{
    if (a.size() != b.size())
        return HUGE_VAL;
    double apart = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        largest = std::max({largest, std::fabs(double{a[i]}), std::fabs(double{b[i]})});
        apart = std::max(apart, std::fabs(double{a[i]} - b[i]));
    }
    return apart / std::max(largest * 1e-6, 1e-6);
}
inline double Largest(const std::vector<float>& numbers)
{
    double largest = 0;
    for (const float n : numbers)
        largest = std::max(largest, std::fabs(double{n}));
    return largest;
}

#endif
