// tree_info FILE      prints everything in one tree file as text
// tree_info FOLDER    reads every .spt file below the folder and prints a summary
#include "Fields.h"
#include "WriteBack.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

namespace fs = std::filesystem;
using namespace septim::trees;
using detail::Fields;

namespace
{
constexpr std::uintmax_t MAX_FILE = 64u << 20;

std::string Clean(const std::string& text)
{
    std::string out;
    for (char c : text)
    {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u >= 32 && u < 127)
            out += c;
        else
        {
            char hex[8];
            std::snprintf(hex, sizeof hex, "\\x%02x", static_cast<unsigned>(u));
            out += hex;
        }
    }
    return out;
}

std::string Show(float v)
{
    char s[32];
    std::snprintf(s, sizeof s, "%g", static_cast<double>(v));
    return s;
}
std::string Show(std::uint8_t v) { return std::to_string(v); }
std::string Show(std::uint32_t v) { return std::to_string(v); }
std::string Show(const std::string& v) { return "\"" + Clean(v) + "\""; }
std::string Show(const Vec3& v) { return Show(v.x) + " " + Show(v.y) + " " + Show(v.z); }

template <std::size_t N> std::string Show(const std::array<float, N>& v)
{
    std::string out;
    for (float f : v)
        out += (out.empty() ? "" : " ") + Show(f);
    return out;
}
std::string Show(const TextureCorners& v) { return Show(v.uv); }
std::string Show(const Surface& v) { return Show(v.values); }
std::string Show(const Ball& v) { return "centre " + Show(v.centre) + ", radius " + Show(v.radius); }
std::string Show(const Cylinder& v)
{
    return "position " + Show(v.position) + ", radius " + Show(v.radius) + ", height " + Show(v.height);
}
std::string Show(const Box& v) { return "position " + Show(v.position) + ", size " + Show(v.size); }
std::string Show(const std::vector<TextureCorners>& v)
{
    std::string out = std::to_string(v.size());
    for (const TextureCorners& corners : v)
        out += " (" + Show(corners) + ")";
    return out;
}
std::string Show(const Curve& v)
{
    std::string out = Show(v.low) + " to " + Show(v.high) + ", variation " + Show(v.variation) + ", points";
    for (const CurvePoint& p : v.points)
        out += " (" + Show(p.x) + " " + Show(p.y) + ", " + Show(p.directionX) + " " + Show(p.directionY) + ", " +
               Show(p.weight) + ")";
    return out;
}

// Prints the members, or only counts them.
class Printer
{
public:
    explicit Printer(bool print) : m_print(print) {}

    std::size_t values = 0;
    std::size_t rawValues = 0;
    std::map<std::uint32_t, std::set<std::string>> rawTags; // Tag, and the different values seen.

    template <class M> void Value(std::uint32_t tag, const char* name, const M& member)
    {
        ++values;
        const bool raw = std::string(name).compare(0, 3, "raw") == 0;
        const std::string text = Show(member);
        if (raw)
        {
            ++rawValues;
            rawTags[tag].insert(text);
        }
        Line(std::string(name) + (raw ? "" : " [" + std::to_string(tag) + "]") + ": " + text);
    }

    void Marker(std::uint32_t) {}

    template <class S> void Section(std::uint32_t, std::uint32_t, const char* name, const S& section)
    {
        Group(name, section);
    }

    template <class S> void Optional(std::uint32_t, std::uint32_t, const char* name, const std::optional<S>& section)
    {
        if (section)
            Group(name, *section);
    }

    template <class S> void OptionalTail(const char* name, const std::optional<S>& section)
    {
        if (section)
            Group(name, *section);
    }

    template <class S>
    void List(std::uint32_t, std::uint32_t, std::uint32_t, const char* name, const std::vector<S>& list)
    {
        ++values; // The number of items is a value in the file too.
        PerLevel(0, name, list, 0);
    }

    template <class S> void PerLevel(std::uint32_t, const char* name, const std::vector<S>& list, std::size_t)
    {
        for (std::size_t i = 0; i < list.size(); ++i)
            Group(std::string(name) + "[" + std::to_string(i) + "]", list[i]);
    }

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
    template <class S> void Group(const std::string& name, const S& section)
    {
        Line(name);
        ++m_depth;
        Fields(*this, section);
        --m_depth;
    }

    void Line(const std::string& text) const
    {
        if (m_print)
            std::printf("%*s%s\n", m_depth * 2, "", text.c_str());
    }

    bool m_print;
    int m_depth = 0;
};

bool Load(const fs::path& path, std::vector<std::uint8_t>& bytes, std::string& why)
{
    std::error_code e;
    const std::uintmax_t size = fs::file_size(path, e);
    if (e || size > MAX_FILE)
    {
        why = e ? "cannot be read" : "is too large for a tree file";
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    if (bytes.size() != size)
    {
        why = "cannot be read";
        return false;
    }
    return true;
}

std::optional<TreeFile> Read(const fs::path& path, std::vector<std::uint8_t>& bytes)
{
    std::string why;
    ReadError error;
    std::optional<TreeFile> file;
    if (Load(path, bytes, why))
    {
        file = ReadTreeFile(bytes.data(), bytes.size(), error);
        why = "byte " + std::to_string(error.offset) + ": " + error.message;
    }
    if (!file)
        std::printf("%s: %s\n", Clean(path.u8string()).c_str(), why.c_str());
    return file;
}

int PrintFile(const fs::path& path)
{
    std::vector<std::uint8_t> bytes;
    const std::optional<TreeFile> file = Read(path, bytes);
    if (!file)
        return 1;
    Printer printer(true);
    Fields(printer, *file);
    std::printf("\n%zu bytes, %zu values, %zu of them raw\n", bytes.size(), printer.values, printer.rawValues);
    return 0;
}

int PrintSummary(const fs::path& folder)
{
    std::vector<fs::path> paths;
    std::error_code e;
    for (fs::recursive_directory_iterator it(folder, e), end; !e && it != end; it.increment(e))
    {
        std::string extension = it->path().extension().u8string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
        std::error_code ignored;
        if (extension == ".spt" && it->is_regular_file(ignored))
            paths.push_back(it->path());
    }
    if (e)
    {
        std::printf("the folder cannot be read: %s\n", e.message().c_str());
        return 1;
    }
    std::sort(paths.begin(), paths.end());

    Printer all(false);
    std::size_t read = 0, same = 0, total = 0, accounted = 0;
    std::vector<std::uint8_t> bytes;
    for (const fs::path& path : paths)
    {
        const std::optional<TreeFile> file = Read(path, bytes);
        total += bytes.size();
        if (!file)
            continue;
        ++read;
        accounted += bytes.size();
        if (detail::WriteBack(*file) == bytes)
            ++same;
        else
            std::printf("%s: not the same when written back\n", Clean(path.u8string()).c_str());
        Fields(all, *file);
    }

    std::printf("files:                  %zu, of which %zu read\n", paths.size(), read);
    std::printf("bytes:                  %zu, of which %zu accounted for\n", total, accounted);
    std::printf("the same written back:  %zu files\n", same);
    std::printf("values:                 %zu, of which %zu raw, with %zu different tags\n", all.values, all.rawValues,
                all.rawTags.size());
    std::printf("raw tags, with the number of different values seen:\n");
    std::string line;
    for (const auto& [tag, seen] : all.rawTags)
    {
        const std::string item = std::to_string(tag) + " (" + std::to_string(seen.size()) + ")";
        if (line.size() + item.size() > 112)
        {
            std::printf("  %s\n", line.c_str());
            line.clear();
        }
        line += (line.empty() ? "" : ", ") + item;
    }
    if (!line.empty())
        std::printf("  %s\n", line.c_str());
    return !paths.empty() && read == paths.size() && same == read ? 0 : 1;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("tree_info FILE      prints everything in one tree file (.spt)\n"
                    "tree_info FOLDER    reads every .spt file below the folder and prints a summary\n");
        return 2;
    }
    const fs::path path = fs::path(argv[1]);
    std::error_code e;
    return fs::is_directory(path, e) ? PrintSummary(path) : PrintFile(path);
}
