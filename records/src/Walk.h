// Goes past the records and groups of a file, and past the fields of a record. The layout is in records/FORMAT.md.
#ifndef SEPTIM_RECORDS_WALK_H
#define SEPTIM_RECORDS_WALK_H

#include "septim/files/Source.h"
#include "septim/records/Records.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace septim::records
{
constexpr std::uint32_t HEAD = 20; // Of a record and of a group.
constexpr std::uint32_t PACKED = 0x40000;

// Bytes of the source, `about` of them at a time.
class Window
{
public:
    Window(const files::Source& from, std::size_t about) : source(from), room(about), bytes(new std::uint8_t[room]) {}

    // n bytes from a place, which stay until the next call. Null when they are not there.
    const std::uint8_t* At(std::uint64_t place, std::size_t n)
    {
        if (place < start || place + n > start + held)
        {
            if (place > source.size || n > source.size - place)
                return nullptr;
            if (n > room)
            {
                bytes.reset(new std::uint8_t[n]);
                room = n;
            }
            held = 0;
            const std::size_t much = static_cast<std::size_t>(std::min<std::uint64_t>(room, source.size - place));
            if (!source.Read(place, bytes.get(), much))
                return nullptr;
            start = place;
            held = much;
        }
        return bytes.get() + (place - start);
    }

private:
    const files::Source& source;
    std::size_t room;
    std::unique_ptr<std::uint8_t[]> bytes;
    std::uint64_t start = 0;
    std::size_t held = 0;
};

struct Head
{
    std::uint32_t place; // Of the head in the file.
    Kind kind;
    std::uint32_t size; // Of a record: without the head. Of a group: with it.
    std::uint32_t flags;
    Id id;
    // Of a group.
    std::uint32_t label, type;
};

inline Head HeadAt(const std::uint8_t* p, std::uint32_t place)
{
    using files::U32;
    return {place, U32(p), U32(p + 4), U32(p + 8), U32(p + 12), U32(p + 8), U32(p + 12)};
}

inline bool Fail(std::string& error, std::uint64_t place, const char* reason)
{
    error = "byte " + std::to_string(place) + ": " + reason;
    return false;
}

// All records and groups from `from` up to `to`, in the order of the file. `see` gets the head and the groups around
// it, the innermost last, and gives false to stop, with the reason in `error`.
template <class See>
bool GoPast(Window& window, std::uint32_t from, std::uint32_t to, std::string& error, const See& see)
{
    struct Around
    {
        Head head;
        std::uint32_t end;
    };
    constexpr std::size_t DEEPEST = 32; // The game's file has 6.
    std::vector<Around> around;
    std::uint32_t at = from;
    for (;;)
    {
        std::uint32_t end = around.empty() ? to : around.back().end;
        while (at == end)
        {
            if (around.empty())
                return true;
            around.pop_back();
            end = around.empty() ? to : around.back().end;
        }
        if (end - at < HEAD)
            return Fail(error, at, "too few bytes for a record");
        const std::uint8_t* const bytes = window.At(at, HEAD);
        if (bytes == nullptr)
            return Fail(error, at, "the file cannot be read");
        const Head head = HeadAt(bytes, at);
        const bool group = head.kind == Letters("GRUP");
        if (group && head.size < HEAD)
            return Fail(error, at, "a group is shorter than its head");
        if (head.size > end - at - (group ? 0 : HEAD))
            return Fail(error, at,
                        group ? "a group is longer than what it stands in" : "a record is longer than its group");
        if (!see(head, around))
            return false;
        if (!group)
        {
            at += HEAD + head.size;
            continue;
        }
        if (around.size() == DEEPEST)
            return Fail(error, at, "too many groups in each other");
        around.push_back({head, at + head.size});
        at += HEAD;
    }
}

struct Field
{
    Kind kind;
    const std::uint8_t* bytes;
    std::uint32_t size;
};

// The fields of one record, unpacked if need be.
class Fields
{
public:
    // False with the reason in `error`.
    bool Open(Window& window, const Head& head, std::string& error);
    // False at the end, and when the fields are damaged: then Good is false.
    bool Next(Field& field);
    bool Good() const { return good; }

private:
    std::vector<std::uint8_t> plain;
    const std::uint8_t* at = nullptr;
    const std::uint8_t* end = nullptr;
    bool good = true;
};

void Count(std::vector<Counted>& all, Kind kind);
// Up to the first zero, or all of it.
std::string TextOf(const Field& field);
} // namespace septim::records

#endif
