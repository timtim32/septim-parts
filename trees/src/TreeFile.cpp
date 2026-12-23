#include "septim/trees/TreeFile.h"

#include "Fields.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>
#include <type_traits>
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

// What a section has when the file does not have it: the values that the game takes. [code, seen]
template <class S> S Missing() { return S{}; }
template <> Section9000 Missing()
{
    Section9000 s;
    s.raw9002 = 1;
    s.fade = 0.07f;
    s.raw9004 = 0.7f;
    s.leafGrowth = 0.5f;
    s.branchLevels = 6;
    s.coarseBranches = 0.5f;
    s.fewerLeaves = 0.3f;
    s.leafLevels = 4;
    s.fineBranches = 1;
    s.raw9014 = 0.05f;
    return s;
}
template <> Level16000 Missing()
{
    Level16000 l;
    l.ringPower = 1;
    l.bulgeSpread = 1;
    l.bulgeWidth = 30;
    l.bulgeWidthVariation = 10;
    l.bulgeRoundness = 1;
    l.bulgeHeight = 0.5f;
    l.bulgeHeightVariation = 0.25f;
    l.bulgeLength = 0.3f;
    l.bulgeLengthVariation = 0.1f;
    l.bulgeSlope = 1;
    return l;
}

// Finds the values of a section that were not in the file.
class Absent
{
public:
    explicit Absent(const std::vector<std::uint32_t>& there) : m_there(there) {}

    std::string first; // The first one, or empty.

    template <class M> void Value(std::uint32_t tag, const char* name, M&) { Look(tag, name); }
    template <class M> void Maybe(std::uint32_t, const char*, M&) {}
    void Marker(std::uint32_t) {}
    template <class S> void List(std::uint32_t count, std::uint32_t, std::uint32_t, const char* name, std::vector<S>&)
    {
        Look(count, name);
    }

private:
    void Look(std::uint32_t tag, const char* name)
    {
        if (first.empty() && std::find(m_there.begin(), m_there.end(), tag) == m_there.end())
            first = std::string(name) + " (tag " + std::to_string(tag) + ")";
    }

    const std::vector<std::uint32_t>& m_there;
};

// Goes through the file once, from front to back, and looks for each tag which member it belongs to. So the table is
// asked once for each tag, and the function with that tag reads. After the first mistake every function does nothing.
class Reader
{
public:
    Reader(const std::uint8_t* data, std::size_t size, ReadError& error) : m_data(data), m_size(size), m_error(error) {}

    void File(TreeFile& file)
    {
        file.section9000 = Missing<Section9000>();
        file.section11000.windLevel = 1;
        file.bulgeSeed = 444;
        std::vector<std::uint32_t> there;
        const auto has = [&there](std::uint32_t tag)
        { return std::find(there.begin(), there.end(), tag) != there.end(); };
        while (m_ok)
        {
            const bool main = !has(MAIN_END);
            if (!main && m_size - m_pos < 4)
                break; // The end, or a few bytes after it.
            if (!Next())
                return Fail(m_pos, "the file ends before tag 1001, the end of its first part");
            if (there.empty() && m_tag != 1000)
                return Fail(m_pos, "this is not a tree file: it does not begin with tag 1000");
            const std::size_t start = m_pos;
            const std::uint32_t tag = m_tag;
            if (Take(file))
            {
                if (!has(tag))
                    there.push_back(tag);
            }
            else if (m_ok && main)
                return Fail(start, "a tag that is not known: " + std::to_string(tag));
            else
                break; // The game stops here too, without a word.
            if (tag == 1000 && m_ok && file.version != "__IdvSpt_02_")
                return Fail(start, "a tree file of another version");
            if (tag == MAIN_END && m_ok && (!has(1002) || !has(1004)))
                return Fail(start, "the first part has no trunk or no leaves");
        }
        // These two have their values outside of any other section, so nothing has looked for their ends yet.
        for (const std::uint32_t begin : {15000u, 16000u})
            if (m_ok && has(begin) != has(begin + 1))
                return Fail(m_pos, "section " + std::to_string(begin) + " does not end");
        if (!m_ok)
            return;
        const std::size_t levels = file.general.levels.size();
        ForEachLevel(file.levels15000, levels, "levels15000");
        ForEachLevel(file.levels16000, levels, "levels16000");
    }

    template <class M> void Value(std::uint32_t tag, const char* name, M& member)
    {
        if (!Is(tag))
            return;
        m_name = name;
        member = M{}; // Of two, the last one counts.
        Read(member);
    }

    template <class M> void Maybe(std::uint32_t tag, const char* name, std::optional<M>& member)
    {
        if (Is(tag))
        {
            m_name = name;
            Read(member.emplace());
        }
    }

    void Marker(std::uint32_t tag) { Is(tag); }

    template <class S> void Section(std::uint32_t begin, std::uint32_t end, const char* name, S& section)
    {
        if (Is(begin))
            Inside(end, name, section);
    }

    template <class S>
    void Optional(std::uint32_t begin, std::uint32_t end, const char* name, std::optional<S>& section)
    {
        if (!Is(begin))
            return;
        if (!section)
            section.emplace();
        Inside(end, name, *section);
    }

    template <class S> void OptionalTail(const char*, std::optional<S>& section)
    {
        if (!m_ok || m_taken)
            return;
        std::optional<S> tail = section ? section : S{};
        Fields(*this, *tail);
        if (m_taken)
            section = std::move(tail);
    }

    // The number, and right after it so many blocks.
    template <class S>
    void List(std::uint32_t countTag, std::uint32_t begin, std::uint32_t end, const char* name, std::vector<S>& list)
    {
        if (!Is(countTag))
            return;
        m_name = name;
        std::uint32_t count = 0;
        Read(count);
        list.clear();
        // The count is not trusted for the memory: an item is only made when its first tag is there.
        for (std::uint32_t i = 0; m_ok && i < count; ++i)
        {
            if (!Next() || m_tag != begin)
                return Fail(m_pos, std::string(name) + ": " + std::to_string(count) + " expected, but only " +
                                       std::to_string(i) + " found");
            m_pos += 4;
            Inside(end, name, list.emplace_back());
        }
        m_taken = true;
    }

    // The levels follow each other without marks between them: each one begins with the same tag.
    template <class S> void PerLevel(std::uint32_t first, const char*, std::vector<S>& list, std::size_t levels)
    {
        if (!m_ok || m_taken)
            return;
        if (m_tag == first)
        {
            if (list.size() >= levels)
                list.clear(); // The section is there again, and the last one counts.
            list.push_back(Missing<S>());
        }
        if (!list.empty())
            Fields(*this, list.back());
    }

    template <class S, class K>
    void Values(std::uint32_t tag, const char* name, std::vector<S>& list, std::vector<K>& order, K kind)
    {
        if (!Is(tag))
            return;
        m_name = name;
        Read(list.emplace_back());
        order.push_back(kind);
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
    static constexpr std::uint32_t MAIN_END = 1001;

    // Looks at the next tag, without taking it.
    bool Next()
    {
        m_taken = false;
        if (!m_ok || m_size - m_pos < 4)
            return false;
        m_tag = Peek();
        return true;
    }

    // Is this the tag that stands here? Then it is taken.
    bool Is(std::uint32_t tag)
    {
        if (!m_ok || m_taken || m_tag != tag)
            return false;
        m_pos += 4;
        m_taken = true;
        return true;
    }

    // Lets the member with this tag read. False if there is none.
    template <class S> bool Take(S& section)
    {
        Fields(*this, section);
        return m_taken;
    }

    template <class S> void Inside(std::uint32_t end, const char* name, S& section)
    {
        std::vector<std::uint32_t> there;
        for (;;)
        {
            if (!Next())
                return Fail(m_pos, std::string("the file ends inside ") + name);
            const std::uint32_t tag = m_tag;
            const std::size_t start = m_pos;
            if (Is(end))
                break;
            if (!Take(section))
            {
                // The game passes over a tag it does not know in this one section, and nowhere else.
                constexpr bool passes = std::is_same_v<S, Section19000>;
                if constexpr (passes)
                    m_pos += m_ok ? 4 : 0;
                else
                    return Fail(start, std::string(name) + ": a tag that is not known here: " + std::to_string(tag));
            }
            if (!m_ok)
                return;
            if (std::find(there.begin(), there.end(), tag) == there.end())
                there.push_back(tag);
        }
        // What is missing in the first part has no value that anybody knows.
        if constexpr (std::is_same_v<S, General> || std::is_same_v<S, BranchLevel> || std::is_same_v<S, Leaves> ||
                      std::is_same_v<S, LeafKind>)
        {
            Absent absent(there);
            Fields(absent, section);
            if (!absent.first.empty())
                Fail(m_pos, std::string(name) + ": " + absent.first + " is missing");
        }
        m_taken = true;
    }

    template <class S> void ForEachLevel(std::vector<S>& list, std::size_t levels, const char* name)
    {
        if (list.empty())
            list.assign(levels, Missing<S>());
        if (list.size() != levels)
            Fail(m_pos, std::string(name) + ": " + std::to_string(levels) + " branch levels, but " +
                            std::to_string(list.size()) + " found here");
    }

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

    void Read(Box& out)
    {
        Read(out.position);
        Read(out.size);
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
        // Only the points count: what comes after them can be missing or be anything else.
        const bool some = count >= 1 && count == std::floor(count);
        while (good && some && static_cast<float>(out.points.size()) < count)
        {
            CurvePoint& p = out.points.emplace_back();
            good = r.Number(p.x) && r.Number(p.y) && r.Number(p.directionX) && r.Number(p.directionY) &&
                   r.Number(p.weight);
        }
        if (!good || !some)
            Fail(m_pos - size + r.Position(), std::string(m_name) + ": this is not the text of a curve");
    }

    const std::uint8_t* m_data;
    std::size_t m_size;
    std::size_t m_pos = 0;
    ReadError& m_error;
    const char* m_name = "the file";
    std::uint32_t m_tag = 0; // The one that is looked for.
    bool m_taken = false;    // It was found.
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
        reader.File(*file);
        if (error.message.empty())
            return file;
    }
    catch (const std::bad_alloc&)
    {
        error.message = "out of memory"; // Short enough to need none itself.
    }
    return std::nullopt;
}
} // namespace septim::trees
