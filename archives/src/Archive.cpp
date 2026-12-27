#include "septim/archives/Archive.h"

#include "septim/files/Unpack.h"

#include <algorithm>
#include <new>
#include <numeric>
#include <tuple>

// The layout is in archives/FORMAT.md.
namespace septim::archives
{
namespace
{
using files::U32;

constexpr std::size_t HEAD = 36, FOLDER = 16, FILE_ROW = 16;
constexpr std::uint32_t HAS_FOLDER_NAMES = 1, HAS_FILE_NAMES = 2, PACKED = 4, HIGH_BYTE_FIRST = 0x40;
constexpr std::uint32_t OTHER_WAY = 0x40000000, SIZE = 0x3FFFFFFF;

char Small(char c)
{
    if (c == '/')
        return '\\';
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// Below, the same or above zero. `small` is in small letters already.
int Compare(std::string_view small, std::string_view any)
{
    const std::size_t n = std::min(small.size(), any.size());
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto a = static_cast<unsigned char>(small[i]), b = static_cast<unsigned char>(Small(any[i]));
        if (a != b)
            return a < b ? -1 : 1;
    }
    return small.size() == any.size() ? 0 : small.size() < any.size() ? -1 : 1;
}

bool Fail(std::string& error, std::string reason)
{
    error = std::move(reason);
    return false;
}
} // namespace

std::string_view Archive::FolderOf(const File& file) const
{
    const Folder& folder = folders[file.folder];
    return std::string_view(names).substr(folder.name, folder.length);
}

std::string_view Archive::NameOf(const File& file) const
{
    return std::string_view(names).substr(file.name, file.length);
}

std::unique_ptr<const Archive> Archive::Open(const files::Source& source, std::string& error) noexcept
{
    try
    {
        error.clear();
        std::unique_ptr<Archive> archive(new Archive);
        archive->source = source;
        if (archive->ReadLists(error))
            return archive;
    }
    catch (const std::bad_alloc&)
    {
        error = "no memory";
    }
    return nullptr;
}

bool Archive::ReadLists(std::string& error)
{
    std::uint8_t head[HEAD];
    if (source.size < HEAD)
        return Fail(error, "too short for an archive");
    if (!source.Read(0, head, HEAD))
        return Fail(error, "the archive cannot be read");
    if (U32(head) != 0x00415342) // "BSA" and a zero.
        return Fail(error, "not an archive");
    if (U32(head + 4) != 103)
        return Fail(error, "an archive of version " + std::to_string(U32(head + 4)) + ", not 103");
    const std::uint32_t start = U32(head + 8), flags = U32(head + 12);
    const std::uint32_t folderCount = U32(head + 16), fileCount = U32(head + 20);
    const std::uint32_t folderNames = U32(head + 24), fileNames = U32(head + 28);
    if ((flags & HAS_FOLDER_NAMES) == 0 || (flags & HAS_FILE_NAMES) == 0)
        return Fail(error, "an archive without names");
    if ((flags & HIGH_BYTE_FIRST) != 0)
        return Fail(error, "an archive for another machine");

    // Each folder name has a byte with its length before it, which the head does not count.
    const std::uint64_t rows = std::uint64_t{folderCount} * FOLDER;
    const std::uint64_t blocks = std::uint64_t{fileCount} * FILE_ROW + folderNames + folderCount;
    const std::uint64_t all = rows + blocks + fileNames;
    if (start < HEAD || start > source.size || all > source.size - start || all > 0xFFFFFFFF)
        return Fail(error, "the archive ends inside its lists");
    std::vector<std::uint8_t> lists(static_cast<std::size_t>(all));
    if (!source.Read(start, lists.data(), lists.size()))
        return Fail(error, "the archive cannot be read");

    names.reserve(static_cast<std::size_t>(folderNames) + fileNames);
    folders.reserve(folderCount);
    entries.reserve(fileCount);
    const std::uint8_t* at = lists.data() + rows;
    const std::uint8_t* const end = at + blocks;
    for (std::uint32_t i = 0; i < folderCount; ++i)
    {
        const std::string number = "folder " + std::to_string(i);
        const std::uint32_t count = U32(lists.data() + i * FOLDER + 8);
        // The length counts the zero behind the name.
        if (at == end || *at == 0 || static_cast<std::size_t>(end - at) < std::size_t{1} + *at || at[*at] != 0)
            return Fail(error, number + " has no good name");
        const Folder folder{static_cast<std::uint32_t>(names.size()), *at - 1u};
        names.append(reinterpret_cast<const char*>(at + 1), folder.length);
        folders.push_back(folder);
        at += std::size_t{1} + *at;
        if (count > fileCount - entries.size() || count > static_cast<std::size_t>(end - at) / FILE_ROW)
            return Fail(error, number + " has more files than the archive");
        for (std::uint32_t k = 0; k < count; ++k, at += FILE_ROW)
        {
            const std::uint32_t size = U32(at + 8), place = U32(at + 12);
            entries.push_back({0, 0, i, place, size & SIZE, ((flags & PACKED) != 0) != ((size & OTHER_WAY) != 0)});
        }
    }
    if (entries.size() != fileCount || at != end)
        return Fail(error, "the folders do not add up to the whole");

    const char* name = reinterpret_cast<const char*>(end);
    const char* const last = name + fileNames;
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        const char* const zero = std::find(name, last, '\0');
        if (zero == last || zero == name)
            return Fail(error, "file " + std::to_string(i) + " has no good name");
        entries[i].name = static_cast<std::uint32_t>(names.size());
        entries[i].length = static_cast<std::uint32_t>(zero - name);
        names.append(name, zero);
        name = zero + 1;
        if (entries[i].place < start + all || std::uint64_t{entries[i].place} + entries[i].size > source.size)
            return Fail(error, "file " + std::to_string(i) + " lies past the end of the archive, or in its lists");
    }
    std::transform(names.begin(), names.end(), names.begin(), Small);

    sorted.resize(entries.size());
    std::iota(sorted.begin(), sorted.end(), 0u);
    std::sort(sorted.begin(), sorted.end(),
              [this](std::uint32_t a, std::uint32_t b)
              {
                  return std::make_tuple(FolderOf(entries[a]), NameOf(entries[a]), a) <
                         std::make_tuple(FolderOf(entries[b]), NameOf(entries[b]), b);
              });
    return true;
}

std::string Archive::Name(std::size_t file) const
{
    std::string name(FolderOf(entries[file]));
    name += '\\';
    name += NameOf(entries[file]);
    return name;
}

std::optional<std::size_t> Archive::Find(std::string_view name) const noexcept
{
    const std::size_t cut = name.find_last_of("\\/");
    const std::string_view folder = name.substr(0, cut == std::string_view::npos ? 0 : cut);
    const std::string_view last = name.substr(cut == std::string_view::npos ? 0 : cut + 1);
    const auto order = [&](std::uint32_t i)
    {
        const int folders = Compare(FolderOf(entries[i]), folder);
        return folders != 0 ? folders : Compare(NameOf(entries[i]), last);
    };
    const auto found =
        std::partition_point(sorted.begin(), sorted.end(), [&](std::uint32_t i) { return order(i) < 0; });
    if (found == sorted.end() || order(*found) != 0)
        return std::nullopt;
    return *found;
}

bool Archive::Read(std::size_t number, std::vector<std::uint8_t>& to, std::string& error) const noexcept
{
    const auto fail = [&](const char* reason)
    {
        to.clear();
        error = reason;
        return false;
    };
    try
    {
        error.clear();
        if (number >= entries.size())
            return fail("no such file");
        const File& file = entries[number];
        if (!file.packed)
        {
            to.resize(file.size);
            return source.Read(file.place, to.data(), file.size) || fail("the archive cannot be read");
        }
        if (file.size < 4)
            return fail("a packed file without its size");
        const std::unique_ptr<std::uint8_t[]> packed(new std::uint8_t[file.size]);
        if (!source.Read(file.place, packed.get(), file.size))
            return fail("the archive cannot be read");
        const std::uint32_t full = U32(packed.get());
        // An empty file has its size and nothing that is packed.
        if (full == 0)
        {
            to.clear();
            return true;
        }
        if (!files::CanBecome(file.size - 4, full))
            return fail("a packed file is too short for the size it says");
        to.resize(full);
        const char* const wrong = files::Unpack(packed.get() + 4, file.size - 4, to.data(), full);
        return wrong == nullptr || fail(wrong);
    }
    catch (const std::bad_alloc&)
    {
        return fail("no memory");
    }
}
} // namespace septim::archives
