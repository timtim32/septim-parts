// Reads the recorded draws of a describing side, for the tools that draw them once more on a card. The recordings come
// from the game and are not in this repository.
#ifndef SEPTIM_RECORDING_H
#define SEPTIM_RECORDING_H

#include "Card.h"
#include "Json.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>

namespace recording
{
inline std::string Load(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

inline std::vector<std::uint8_t> FromHex(const std::string& text)
{
    const auto digit = [](char c) { return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; };
    std::vector<std::uint8_t> bytes(text.size() / 2);
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(digit(text[2 * i]) << 4 | digit(text[2 * i + 1]));
    return bytes;
}

inline std::uint32_t Whole(const json::Value& v) { return static_cast<std::uint32_t>(v.number); }

template <std::size_t N> void Fill(float (&to)[N], const json::Value& from)
{
    for (std::size_t i = 0; i < N && i < from.list.size(); ++i)
        to[i] = from.list[i].Float();
}

// A float of 16 bits, which is never a very small one here.
inline float FromHalf(std::uint32_t half)
{
    const std::uint32_t rest = half & 0x7FFF,
                        whole = (half & 0x8000) << 16 | (rest < 0x400 ? 0 : (rest << 13) + 0x38000000);
    float value;
    std::memcpy(&value, &whole, 4);
    return value;
}

inline bool LoadPicture(const std::string& path, card::Picture& p)
{
    const std::string file = Load(path);
    if (file.size() < 128 || file.compare(0, 4, "DDS ") != 0)
        return false;
    const auto number = [&](std::size_t at)
    {
        std::uint32_t n;
        std::memcpy(&n, file.data() + at, 4);
        return n;
    };
    p.height = number(12);
    p.width = number(16);
    p.levels = number(28);
    const std::string kind = file.substr(84, 4);
    if (kind == "DXT1" || kind == "DXT3" || kind == "DXT5")
    {
        p.kind = kind == "DXT1" ? card::Kind::Dxt1 : kind == "DXT3" ? card::Kind::Dxt3 : card::Kind::Dxt5;
        p.bytes.assign(file.begin() + 128, file.end());
    }
    else if (number(88) == 32) // Blue, green, red and alpha, a byte each.
    {
        p.kind = card::Kind::Bytes;
        p.bytes.assign(file.begin() + 128, file.end());
        for (std::size_t i = 0; i + 3 < p.bytes.size(); i += 4)
            std::swap(p.bytes[i], p.bytes[i + 2]);
    }
    else if (number(84) == 113) // Four floats of 16 bits.
    {
        p.kind = card::Kind::Floats;
        p.smooth = true;
        p.levels = 1;
        const std::size_t count = std::size_t{p.width} * p.height * 4;
        if (file.size() < 128 + 2 * count)
            return false;
        std::vector<float> values(count);
        for (std::size_t i = 0; i < count; ++i)
            values[i] = FromHalf(static_cast<std::uint8_t>(file[128 + 2 * i]) |
                                 static_cast<std::uint32_t>(static_cast<std::uint8_t>(file[129 + 2 * i])) << 8);
        p.bytes = std::vector<std::uint8_t>(count * 4);
        std::memcpy(p.bytes.data(), values.data(), p.bytes.size());
    }
    else // One byte of grey for each dot.
    {
        if (number(88) != 8)
            return false;
        p.kind = card::Kind::Bytes;
        for (std::size_t i = 128; i < file.size(); ++i)
        {
            const std::uint8_t grey = static_cast<std::uint8_t>(file[i]);
            p.bytes.insert(p.bytes.end(), {grey, grey, grey, 255});
        }
    }
    p.onEdge = 8;
    return true;
}

template <class T> bool Save(const char* path, const std::vector<T>& values)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(values.data()), static_cast<std::streamsize>(values.size() * sizeof(T)));
    return file.good();
}

inline int Fail(const std::string& why)
{
    std::fprintf(stderr, "%s\n", why.c_str());
    return 1;
}

// Four floats as a picture of one dot.
inline card::Picture OneDot(const float (&four)[4])
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.width = p.height = 1;
    p.bytes.resize(sizeof(four));
    std::memcpy(p.bytes.data(), four, sizeof(four));
    return p;
}

// The numbers of a draw as bytes.
template <class T> std::vector<std::uint8_t> BytesOf(const T& numbers)
{
    std::vector<std::uint8_t> bytes(sizeof(numbers));
    std::memcpy(bytes.data(), &numbers, sizeof(numbers));
    return bytes;
}
} // namespace recording

#endif
