// Reads the recorded draws of a describing side, for the tools that draw them once more on a card. The recordings come
// from the game and are not in this repository.
#ifndef SEPTIM_RECORDING_H
#define SEPTIM_RECORDING_H

#include "Json.h"
#include "Made.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>

namespace recording
{
using namespace made;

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
inline void Fill(Four& to, const json::Value& from)
{
    for (std::size_t i = 0; i < 4 && i < from.list.size(); ++i)
        to[i] = from.list[i].Float();
}
// Rows of a matrix. They must be there.
template <std::size_t R, std::size_t N> void FillRows(float (&to)[R][N], const json::Value& from)
{
    for (std::size_t r = 0; r < R; ++r)
        Fill(to[r], from.list.at(r));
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
        p.bytes = BytesOf(values);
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

// What every recorded draw has. Its numbers and pictures each part reads in its own way.
struct Recorded
{
    json::Value c;
    card::Mesh mesh;
    card::Draw draw;
    std::uint32_t width = 0, height = 0; // Of the whole picture.

    // All but the values of the corners, which `Add` names.
    bool Open(const std::string& path, std::string& error)
    {
        if (!json::Reader::Read(Load(path), c))
        {
            error = "no case: " + path;
            return false;
        }
        const bool map = c["side"].kind == json::Value::Kind::Number;
        width = map ? Whole(c["side"]) : Whole(c["screen"].list.at(0));
        height = map ? width : Whole(c["screen"].list.at(1));
        mesh.rows = FromHex(c["rows"].text);
        mesh.rowBytes = Whole(c["row_bytes"]);
        mesh.strip = c["strip"].number != 0;
        for (const json::Value& t : c["triangles"].list)
            mesh.triangles.push_back(static_cast<std::uint16_t>(t.number));
        draw.mesh = &mesh;
        const std::size_t slash = path.find_last_of("/\\");
        folder = (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + "../pictures/";
        return true;
    }

    bool Has(const char* name) const { return !c["values"][name].list.empty(); }
    std::uint32_t At(const char* name) const { return Whole(c["values"][name].list.at(0)); }
    // A value of the corners, when they have it.
    void Add(const char* name, std::uint32_t location, std::uint32_t floats)
    {
        if (Has(name))
            mesh.values.push_back({location, floats, At(name)});
    }
    bool Take(const std::string& file, card::Picture& picture, std::string& error) const
    {
        if (LoadPicture(folder + file, picture))
            return true;
        error = "no picture " + file;
        return false;
    }
    // The bones, twelve numbers each.
    std::vector<float> Bones() const
    {
        std::vector<float> bones;
        for (const json::Value& bone : c["numbers"]["bones"].list)
            for (const json::Value& row : bone.list)
                for (const json::Value& x : row.list)
                    bones.push_back(x.Float());
        return bones;
    }
    // The dots that the case names in `piece`, out of the whole picture, with `each` numbers for a dot.
    std::vector<float> Cut(const json::Value& piece, const std::vector<float>& whole, std::size_t each) const
    {
        const std::size_t every = piece["every"].number > 0 ? Whole(piece["every"]) : 1;
        std::vector<float> cut;
        for (std::size_t y = 0; y < Whole(piece["height"]); ++y)
            for (std::size_t x = 0; x < Whole(piece["width"]); ++x)
            {
                const std::size_t at = (Whole(piece["y"]) + y * every) * width + Whole(piece["x"]) + x * every;
                for (std::size_t k = 0; k < each; ++k)
                    cut.push_back(whole.at(at * each + k));
            }
        return cut;
    }

private:
    std::string folder;
};

// Puts a corner on dot `i` of a picture that is one dot high, and as far away for the fog as `lands`, where another "to
// screen" puts it.
inline void LandOn(float (&toScreen)[4][4], std::size_t i, std::uint32_t width, const double (&lands)[4])
{
    const double far = lands[0] * lands[0] + lands[1] * lands[1] + lands[3] * lands[3];
    const double across = 2 * static_cast<double>(i) / width - 1, w = std::sqrt(far / (across * across + 2));
    toScreen[0][3] = static_cast<float>(across * w);
    toScreen[1][3] = toScreen[3][3] = static_cast<float>(w);
}
// The same, for the "to screen" `own` and a place. Without one, 1 away.
inline void LandOn(float (&toScreen)[4][4], std::size_t i, std::uint32_t width, const json::Value& own,
                   const float (&place)[3])
{
    double lands[4] = {};
    for (const std::size_t r : {std::size_t{0}, std::size_t{1}, std::size_t{3}})
    {
        float row[4] = {0, 0, 0, 1};
        if (!own.list.empty())
            Fill(row, own.list.at(r));
        lands[r] = double{row[0]} * place[0] + double{row[1]} * place[1] + double{row[2]} * place[2] + row[3];
    }
    LandOn(toScreen, i, width, lands);
}

// How many dots of a depth picture were drawn.
inline std::size_t Drawn(const std::vector<float>& depth)
{
    std::size_t drawn = 0;
    for (const float z : depth)
        drawn += z < 1;
    return drawn;
}
} // namespace recording

#endif
