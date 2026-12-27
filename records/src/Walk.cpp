#include "Walk.h"

#include "septim/files/Unpack.h"

namespace septim::records
{
using files::U16;
using files::U32;

bool Fields::Open(Window& window, const Head& head, std::string& error)
{
    good = true;
    const std::uint8_t* const bytes = window.At(std::uint64_t{head.place} + HEAD, head.size);
    if (bytes == nullptr)
        return Fail(error, head.place, "the record cannot be read");
    at = bytes;
    end = bytes + head.size;
    if ((head.flags & PACKED) == 0)
        return true;
    if (head.size < 4)
        return Fail(error, head.place, "a packed record without its size");
    const std::uint32_t full = U32(bytes);
    if (!files::CanBecome(head.size - 4, full))
        return Fail(error, head.place, "a packed record is too short for the size it says");
    plain.resize(full);
    if (const char* const wrong = files::Unpack(bytes + 4, head.size - 4, plain.data(), full))
        return Fail(error, head.place, wrong);
    at = plain.data();
    end = at + full;
    return true;
}

bool Fields::Next(Field& field)
{
    // A field has two bytes for its size. One that needs more has a field XXXX before it, with four.
    std::uint32_t large = 0;
    for (bool isLarge = false; good && at != end; isLarge = true)
    {
        good = end - at >= 6;
        if (!good)
            break;
        field = {U32(at), at + 6, isLarge ? large : U16(at + 4)};
        good = static_cast<std::size_t>(end - field.bytes) >= field.size;
        if (!good)
            break;
        at = field.bytes + field.size;
        if (field.kind != Letters("XXXX"))
            return true;
        // It needs one behind it, and that is not another XXXX.
        good = field.size == 4 && !isLarge && at != end;
        if (good)
            large = U32(field.bytes);
    }
    return false;
}

// From the back: most records of the game's file are of a kind that comes late.
void Count(std::vector<Counted>& all, Kind kind)
{
    const auto found = std::find_if(all.rbegin(), all.rend(), [kind](const Counted& one) { return one.kind == kind; });
    if (found != all.rend())
        ++found->count;
    else
        all.push_back({kind, 1});
}

std::string TextOf(const Field& field)
{
    const std::uint8_t* const end = std::find(field.bytes, field.bytes + field.size, std::uint8_t{0});
    return std::string(field.bytes, end);
}
} // namespace septim::records
