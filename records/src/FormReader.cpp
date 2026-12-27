#include "Table.h"

#include <cmath>

namespace septim::records
{
namespace
{
using files::F32;

// The corners of a world only grow: with each file the smallest and the greatest count.
void Grow(Kind field, const std::vector<std::uint8_t>& old, std::vector<std::uint8_t>& now)
{
    if (old.size() != 8 || now.size() != 8)
        return;
    for (std::size_t at = 0; at < 8; at += 4)
    {
        const float a = F32(old.data() + at), b = F32(now.data() + at);
        if (field == Letters("NAM0") ? a < b : a > b)
            std::copy_n(old.begin() + static_cast<std::ptrdiff_t>(at), 4,
                        now.begin() + static_cast<std::ptrdiff_t>(at));
    }
}

// Fields that a form can have more than once, also when it has just one now. Each has the number of a form in it, or
// belongs to a row of fields whose order counts.
constexpr std::size_t NO_NUMBER = SIZE_MAX;
struct Repeating
{
    Kind form, field;
    std::size_t number; // Where that number stands.
};
const Repeating* FindRepeating(Kind form, Kind field)
{
    static constexpr Repeating ALL[] = {
        {Letters("RACE"), Letters("SPLO"), 0},         {Letters("BSGN"), Letters("SPLO"), 0},
        {Letters("NPC_"), Letters("SPLO"), 0},         {Letters("CREA"), Letters("SPLO"), 0},
        {Letters("RACE"), Letters("XNAM"), 0},         {Letters("FACT"), Letters("XNAM"), 0},
        {Letters("NPC_"), Letters("SNAM"), 0},         {Letters("CREA"), Letters("SNAM"), 0},
        {Letters("CONT"), Letters("CNTO"), 0},         {Letters("NPC_"), Letters("CNTO"), 0},
        {Letters("CREA"), Letters("CNTO"), 0},         {Letters("RACE"), Letters("NAM0"), NO_NUMBER},
        {Letters("RACE"), Letters("NAM1"), NO_NUMBER}, {Letters("RACE"), Letters("MNAM"), NO_NUMBER},
        {Letters("RACE"), Letters("FNAM"), NO_NUMBER}, {Letters("RACE"), Letters("INDX"), NO_NUMBER},
        {Letters("RACE"), Letters("MODL"), NO_NUMBER}, {Letters("RACE"), Letters("MODB"), NO_NUMBER},
        {Letters("RACE"), Letters("ICON"), NO_NUMBER}};
    for (const Repeating& one : ALL)
        if (one.form == form && one.field == field)
            return &one;
    return nullptr;
}
} // namespace

// Each number means what it means in its own file.
bool FormReader::Same(const Kept& a, const Kept& b, std::size_t at) const
{
    if (a.bytes.size() != b.bytes.size() || a.bytes.size() < at + 4)
        return a.file == b.file && a.bytes == b.bytes;
    const auto rest = static_cast<std::ptrdiff_t>(at);
    return table.NumberIn(a.file, files::U32(a.bytes.data() + at)) ==
               table.NumberIn(b.file, files::U32(b.bytes.data() + at)) &&
           std::equal(a.bytes.begin(), a.bytes.begin() + rest, b.bytes.begin()) &&
           std::equal(a.bytes.begin() + rest + 4, a.bytes.end(), b.bytes.begin() + rest + 4);
}

Window& FormReader::Of(std::uint8_t file)
{
    if (windows[file] == nullptr)
        windows[file] = std::make_unique<Window>(table.sources[file], much);
    return *windows[file];
}

bool FormReader::ReadRecord(std::uint8_t file, std::uint32_t place, std::string& error)
{
    fields.clear();
    const auto read = [&]
    {
        Window& window = Of(file);
        const std::uint8_t* const bytes = window.At(place, HEAD);
        if (bytes == nullptr)
            return Fail(error, place, "the file cannot be read");
        if (!record.Open(window, HeadAt(bytes, place), error))
            return false;
        Field field;
        while (record.Next(field))
            fields.push_back({field.kind, field.bytes, field.size, file});
        return record.Good() || Fail(error, place, FIELDS_DAMAGED);
    };
    return read() || FailIn(table.files[file], error);
}

bool FormReader::Read(const Row& row, std::string& error)
{
    if (row.more)
    {
        const auto found = std::partition_point(table.more.begin(), table.more.end(),
                                                [&row](const More& one) { return one.id < row.id; });
        if (found->layers.size() > 1)
            return ReadLayers(row, found->layers, error);
    }
    return ReadRecord(row.file, row.place, error);
}

// The bytes of each layer are kept aside, as the next one may come from the same window.
bool FormReader::ReadLayers(const Row& row, const std::vector<Layer>& layers, std::string& error)
{
    std::vector<Kept> now;
    kept.clear();
    for (const Layer& layer : layers)
    {
        if (!ReadRecord(layer.file, layer.place, error))
            return false;
        now.clear();
        for (const One& field : fields)
            now.push_back({field.kind, field.file, {field.bytes, field.bytes + field.size}});
        const auto has = [](auto& all, Kind kind)
        { return std::find_if(all.begin(), all.end(), [kind](const Kept& one) { return one.kind == kind; }); };
        if (layer.whole)
        {
            for (Kept& old : kept)
            {
                if (!Keeps(row.kind, old.kind))
                    continue;
                const auto same = has(now, old.kind);
                if (same == now.end())
                    now.push_back(std::move(old));
                else if (row.kind == Letters("WRLD"))
                    Grow(old.kind, old.bytes, same->bytes);
            }
            kept.swap(now);
            continue;
        }
        // A part: a field that stands there once is replaced where it stands. What repeats is added behind, but not
        // when it is there already.
        const auto times = [](const std::vector<Kept>& all, Kind kind)
        { return std::count_if(all.begin(), all.end(), [kind](const Kept& one) { return one.kind == kind; }); };
        const std::size_t before = kept.size();
        for (Kept& one : now)
        {
            const Repeating* const list = FindRepeating(row.kind, one.kind);
            const auto end = kept.begin() + static_cast<std::ptrdiff_t>(before);
            const auto old = std::find_if(kept.begin(), end, [&](const Kept& o) { return o.kind == one.kind; });
            if (list != nullptr && list->number != NO_NUMBER)
            {
                const auto same = [&](const Kept& other)
                { return other.kind == one.kind && Same(other, one, list->number); };
                if (std::any_of(kept.begin(), end, same))
                    continue;
            }
            else if (list == nullptr && old != end && times(kept, one.kind) == 1 && times(now, one.kind) == 1)
            {
                if (row.kind == Letters("WRLD"))
                    Grow(old->kind, old->bytes, one.bytes);
                *old = one;
                continue;
            }
            kept.push_back(one);
        }
    }
    fields.clear();
    for (const Kept& one : kept)
        fields.push_back({one.kind, one.bytes.data(), static_cast<std::uint32_t>(one.bytes.size()), one.file});
    return true;
}
} // namespace septim::records
