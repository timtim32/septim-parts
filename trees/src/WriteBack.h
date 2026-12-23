// Makes the bytes of a tree file again from the data that was read. If they are the same as the file, nothing was lost.
// For the tests and the command line tool, not for making new trees.
#ifndef SEPTIM_TREES_WRITE_BACK_H
#define SEPTIM_TREES_WRITE_BACK_H

#include "Fields.h"

#include <cstdio>
#include <cstring>
#include <utility>

namespace septim::trees::detail
{
class BackWriter
{
public:
    std::vector<std::uint8_t> bytes;

    template <class M> void Value(std::uint32_t tag, const char*, const M& member)
    {
        Write(tag);
        Write(member);
    }

    void Marker(std::uint32_t tag) { Write(tag); }

    template <class S> void Section(std::uint32_t begin, std::uint32_t end, const char*, const S& section)
    {
        Write(begin);
        Fields(*this, section);
        Write(end);
    }

    template <class S>
    void Optional(std::uint32_t begin, std::uint32_t end, const char* name, const std::optional<S>& section)
    {
        if (section)
            Section(begin, end, name, *section);
    }

    template <class S> void OptionalTail(const char*, const std::optional<S>& section)
    {
        if (section)
            Fields(*this, *section);
    }

    template <class S>
    void List(std::uint32_t count, std::uint32_t begin, std::uint32_t end, const char* name, const std::vector<S>& list)
    {
        Value(count, name, static_cast<std::uint32_t>(list.size()));
        for (const S& item : list)
            Section(begin, end, name, item);
    }

    template <class S> void PerLevel(std::uint32_t, const char*, const std::vector<S>& list, std::size_t)
    {
        for (const S& item : list)
            Fields(*this, item);
    }

    // One kind after the other, as in the game's files.
    template <class S, class K>
    void Values(std::uint32_t tag, const char* name, const std::vector<S>& list, const std::vector<K>&, K)
    {
        for (const S& item : list)
            Value(tag, name, item);
    }

    template <class M> void Maybe(std::uint32_t tag, const char* name, const std::optional<M>& member)
    {
        if (member)
            Value(tag, name, *member);
    }

private:
    void Write(std::uint8_t v) { bytes.push_back(v); }

    void Write(std::uint32_t v)
    {
        for (int shift = 0; shift < 32; shift += 8)
            bytes.push_back(static_cast<std::uint8_t>(v >> shift));
    }

    void Write(float v)
    {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, 4);
        Write(bits);
    }

    void Write(const Vec3& v)
    {
        Write(v.x);
        Write(v.y);
        Write(v.z);
    }

    template <std::size_t N> void Write(const std::array<float, N>& v)
    {
        for (float f : v)
            Write(f);
    }

    void Write(const TextureCorners& v) { Write(v.uv); }
    void Write(const Surface& v) { Write(v.values); }

    void Write(const Ball& v)
    {
        Write(v.centre);
        Write(v.radius);
    }

    void Write(const Cylinder& v)
    {
        Write(v.position);
        Write(v.radius);
        Write(v.height);
    }

    void Write(const Box& v)
    {
        Write(v.position);
        Write(v.size);
    }

    void Write(const std::vector<TextureCorners>& v)
    {
        Write(static_cast<std::uint32_t>(v.size()));
        for (const TextureCorners& corners : v)
            Write(corners);
    }

    void Write(const std::string& v)
    {
        Write(static_cast<std::uint32_t>(v.size()));
        bytes.insert(bytes.end(), v.begin(), v.end());
    }

    // The numbers in the game's files have at most six digits, and an exponent of three digits, such as 1e-005.
    static std::string Text(float v)
    {
        char number[32];
        std::snprintf(number, sizeof number, "%g", static_cast<double>(v));
        std::string text = number;
        const std::size_t e = text.find('e');
        if (e != std::string::npos && text.size() - e == 4)
            text.insert(e + 2, "0");
        return text;
    }

    void Write(const Curve& v)
    {
        if (v.points.empty())
        {
            // It was not in the file, and a reader wants at least one point.
            Curve one = v;
            one.points.push_back({});
            return Write(one);
        }
        std::string text = "BezierSpline " + Text(v.low) + "\t" + Text(v.high) + "\t" + Text(v.variation) +
                           "\n{\n\n\t" + std::to_string(v.points.size()) + "\n";
        for (const CurvePoint& p : v.points)
            text += "\t" + Text(p.x) + " " + Text(p.y) + " " + Text(p.directionX) + " " + Text(p.directionY) + " " +
                    Text(p.weight) + "\n";
        Write(text + "\n}\n");
    }
};

inline std::vector<std::uint8_t> WriteBack(const TreeFile& file)
{
    BackWriter writer;
    Fields(writer, file);
    return std::move(writer.bytes);
}
} // namespace septim::trees::detail

#endif
