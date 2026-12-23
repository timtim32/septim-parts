#include "septim/trees/TreeFile.h"

#include "Fields.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>
#include <utility>

namespace septim::trees
{
namespace
{
using detail::Fields;

// Reads the numbers of a curve, which stand in the file as text. An own function, because std::strtof follows the
// language settings of the computer and std::from_chars does not know floats everywhere yet.
class TextReader
{
public:
    TextReader(const char* text, std::size_t size) : m_text(text), m_size(size) {}

    std::size_t Position() const { return m_pos; }

    bool AtEnd()
    {
        SkipSpace();
        return m_pos == m_size;
    }

    bool Word(const char* word)
    {
        SkipSpace();
        const std::size_t length = std::strlen(word);
        if (m_size - m_pos < length || std::memcmp(m_text + m_pos, word, length) != 0)
            return false;
        m_pos += length;
        return true;
    }

    bool Number(float& out)
    {
        SkipSpace();
        std::size_t p = m_pos;
        const bool negative = p < m_size && m_text[p] == '-';
        if (p < m_size && (m_text[p] == '-' || m_text[p] == '+'))
            ++p;
        std::uint64_t digits = 0;
        int exponent = 0;
        bool any = false, point = false;
        for (; p < m_size; ++p)
        {
            const char c = m_text[p];
            if (c == '.' && !point)
            {
                point = true;
                continue;
            }
            if (c < '0' || c > '9')
                break;
            any = true;
            // More digits than fit in 64 bits do not matter for a float, only their place does.
            if (digits < 100'000'000'000'000'000)
            {
                digits = digits * 10 + static_cast<std::uint64_t>(c - '0');
                exponent -= point ? 1 : 0;
            }
            else if (!point && exponent < 1000)
                ++exponent;
        }
        if (!any)
            return false;
        if (p < m_size && (m_text[p] == 'e' || m_text[p] == 'E'))
        {
            ++p;
            const bool down = p < m_size && m_text[p] == '-';
            if (p < m_size && (m_text[p] == '-' || m_text[p] == '+'))
                ++p;
            int value = 0;
            const std::size_t first = p;
            for (; p < m_size && m_text[p] >= '0' && m_text[p] <= '9'; ++p)
                value = value < 1000 ? value * 10 + (m_text[p] - '0') : value;
            if (p == first)
                return false;
            exponent += down ? -value : value;
        }
        // A number ends at white space, so that "1x" or "1.2.3" is not taken for two things.
        if (p < m_size && !IsSpace(m_text[p]))
            return false;
        // The powers of ten up to 22 are exact, so the short numbers in these files come out rounded only once.
        double value = static_cast<double>(digits);
        for (; exponent > 0 && value != 0 && value < 1e40; exponent -= Step(exponent))
            value *= Power(Step(exponent));
        for (; exponent < 0 && value != 0; exponent += Step(-exponent))
            value /= Power(Step(-exponent));
        if (value > static_cast<double>(FLT_MAX))
            return false;
        out = static_cast<float>(negative ? -value : value);
        m_pos = p;
        return true;
    }

private:
    static bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
    static int Step(int exponent) { return exponent > 22 ? 22 : exponent; }

    static double Power(int exponent)
    {
        double value = 1;
        while (exponent-- > 0)
            value *= 10;
        return value;
    }

    void SkipSpace()
    {
        while (m_pos < m_size && IsSpace(m_text[m_pos]))
            ++m_pos;
    }

    const char* m_text;
    std::size_t m_size;
    std::size_t m_pos = 0;
};

// Goes through the file once, from front to back. After the first mistake every function does nothing, so the table
// needs no checks of its own. Each pass through a loop reads at least one tag, so no loop outlasts the file.
class Reader
{
public:
    Reader(const std::uint8_t* data, std::size_t size, ReadError& error) : m_data(data), m_size(size), m_error(error) {}

    bool Ok() const { return m_ok; }

    void Finish()
    {
        if (m_ok && m_pos != m_size)
            Fail(m_pos, "there are " + std::to_string(m_size - m_pos) + " more bytes after the end of the tree");
    }

    template <class M> void Value(std::uint32_t tag, const char* name, M& member)
    {
        if (!Tag(tag, name))
            return;
        m_name = name;
        Read(member);
    }

    void Marker(std::uint32_t tag) { Tag(tag, "a section mark"); }

    template <class S> void Section(std::uint32_t begin, std::uint32_t end, const char* name, S& section)
    {
        if (!Tag(begin, name))
            return;
        Fields(*this, section);
        Tag(end, "the end of a section");
    }

    template <class S>
    void Optional(std::uint32_t begin, std::uint32_t end, const char* name, std::optional<S>& section)
    {
        if (NextIs(begin))
            Section(begin, end, name, section.emplace());
    }

    template <class S> void OptionalTail(const char*, std::optional<S>& section)
    {
        if (m_ok && m_pos != m_size)
            Fields(*this, section.emplace());
    }

    template <class S>
    void List(std::uint32_t countTag, std::uint32_t begin, std::uint32_t end, const char* name, std::vector<S>& list)
    {
        std::uint32_t count = 0;
        Value(countTag, name, count);
        // The count is not trusted for the memory: an item is only made when its first tag is there.
        for (std::uint32_t i = 0; m_ok && i < count; ++i)
        {
            if (!NextIs(begin))
                return Fail(m_pos, std::string(name) + ": " + std::to_string(count) + " expected, but only " +
                                       std::to_string(i) + " found");
            Section(begin, end, name, list.emplace_back());
        }
    }

    template <class S> void PerLevel(std::uint32_t first, const char* name, std::vector<S>& list, std::size_t levels)
    {
        for (std::size_t i = 0; m_ok && i < levels; ++i)
        {
            if (!NextIs(first))
                return Fail(m_pos, std::string(name) + ": " + std::to_string(levels) + " branch levels, but only " +
                                       std::to_string(i) + " found here");
            Fields(*this, list.emplace_back());
        }
    }

    template <class S> void Values(std::uint32_t tag, const char* name, std::vector<S>& list)
    {
        while (NextIs(tag))
            Value(tag, name, list.emplace_back());
    }

    void Fail(std::size_t offset, std::string message)
    {
        if (!m_ok)
            return;
        m_ok = false;
        m_error.offset = offset;
        m_error.message = std::move(message);
    }

private:
    // Is there room for so many bytes more?
    bool Need(std::size_t bytes)
    {
        if (m_ok && m_size - m_pos < bytes)
            Fail(m_pos, std::string("the file ends in the middle of ") + m_name);
        return m_ok;
    }

    std::uint32_t Peek() const
    {
        const std::uint8_t* p = m_data + m_pos;
        return p[0] | static_cast<std::uint32_t>(p[1]) << 8 | static_cast<std::uint32_t>(p[2]) << 16 |
               static_cast<std::uint32_t>(p[3]) << 24;
    }

    bool NextIs(std::uint32_t tag) const { return m_ok && m_size - m_pos >= 4 && Peek() == tag; }

    bool Tag(std::uint32_t tag, const char* name)
    {
        if (!m_ok)
            return false;
        if (NextIs(tag))
        {
            m_pos += 4;
            return true;
        }
        const std::string expected = std::string(name) + " (tag " + std::to_string(tag) + ") expected, but ";
        if (m_size - m_pos < 4)
            Fail(m_pos, expected + "the file ends");
        else
            Fail(m_pos, expected + "found " + std::to_string(Peek()));
        return false;
    }

    void Read(std::uint8_t& out)
    {
        if (Need(1))
            out = m_data[m_pos++];
    }

    void Read(std::uint32_t& out)
    {
        if (!Need(4))
            return;
        out = Peek();
        m_pos += 4;
    }

    void Read(float& out)
    {
        const std::size_t start = m_pos;
        std::uint32_t bits = 0;
        Read(bits);
        if (!m_ok)
            return;
        std::memcpy(&out, &bits, 4);
        if (!std::isfinite(out))
            Fail(start, std::string(m_name) + " is not a number");
    }

    void Read(Vec3& out)
    {
        Read(out.x);
        Read(out.y);
        Read(out.z);
    }

    template <std::size_t N> void Read(std::array<float, N>& out)
    {
        for (float& f : out)
            Read(f);
    }

    void Read(TextureCorners& out) { Read(out.uv); }
    void Read(Surface& out) { Read(out.values); }

    void Read(Ball& out)
    {
        Read(out.centre);
        Read(out.radius);
    }

    void Read(Cylinder& out)
    {
        Read(out.position);
        Read(out.radius);
        Read(out.height);
    }

    void Read(std::vector<TextureCorners>& out)
    {
        const std::size_t start = m_pos;
        std::uint32_t count = 0;
        Read(count);
        if (!m_ok)
            return;
        if (count > (m_size - m_pos) / 32)
        {
            Fail(start, std::string(m_name) + ": " + std::to_string(count) + " do not fit in the file");
            return;
        }
        out.resize(count);
        for (TextureCorners& corners : out)
            Read(corners);
    }

    // The bytes of a text; stays inside the file.
    bool Text(const char*& text, std::size_t& size)
    {
        const std::size_t start = m_pos;
        std::uint32_t length = 0;
        Read(length);
        if (!m_ok)
            return false;
        if (length > m_size - m_pos)
        {
            Fail(start,
                 std::string(m_name) + ": a text of " + std::to_string(length) + " bytes does not fit in the file");
            return false;
        }
        text = reinterpret_cast<const char*>(m_data + m_pos);
        size = length;
        m_pos += length;
        return true;
    }

    void Read(std::string& out)
    {
        const char* text = nullptr;
        std::size_t size = 0;
        if (Text(text, size))
            out.assign(text, size);
    }

    void Read(Curve& out)
    {
        const char* text = nullptr;
        std::size_t size = 0;
        if (!Text(text, size))
            return;
        TextReader r(text, size);
        float count = 0;
        bool good = r.Word("BezierSpline") && r.Number(out.low) && r.Number(out.high) && r.Number(out.variation) &&
                    r.Word("{") && r.Number(count);
        while (good && !r.Word("}"))
        {
            CurvePoint& p = out.points.emplace_back();
            good = r.Number(p.x) && r.Number(p.y) && r.Number(p.directionX) && r.Number(p.directionY) &&
                   r.Number(p.weight);
        }
        if (!good || !r.AtEnd())
            Fail(m_pos - size + r.Position(), std::string(m_name) + ": this is not the text of a curve");
        else if (out.points.empty() || static_cast<float>(out.points.size()) != count)
            Fail(m_pos - size, std::string(m_name) + ": the curve has another number of points than it says");
    }

    const std::uint8_t* m_data;
    std::size_t m_size;
    std::size_t m_pos = 0;
    ReadError& m_error;
    const char* m_name = "the file";
    bool m_ok = true;
};
} // namespace

std::optional<TreeFile> ReadTreeFile(const std::uint8_t* data, std::size_t size, ReadError& error) noexcept
{
    error = {};
    try
    {
        Reader reader(data, size, error);
        std::optional<TreeFile> file(std::in_place);
        Fields(reader, *file);
        reader.Finish();
        if (reader.Ok())
            return file;
    }
    catch (const std::bad_alloc&)
    {
        error.message = "out of memory"; // Short enough to need none itself.
    }
    return std::nullopt;
}
} // namespace septim::trees
