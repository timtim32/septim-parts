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
} // namespace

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
        // A part: where the old one has a kind of field, all of that kind in the new one stand there instead. What the
        // old one does not have comes behind.
        std::vector<Kept> both;
        const auto move = [&](Kind kind)
        {
            for (Kept& one : now)
                if (one.kind == kind)
                    both.push_back(one);
        };
        for (Kept& old : kept)
            if (has(now, old.kind) == now.end())
                both.push_back(std::move(old));
            else if (has(both, old.kind) == both.end())
                move(old.kind);
        for (const Kept& one : now)
            if (has(both, one.kind) == both.end())
                move(one.kind);
        kept.swap(both);
    }
    fields.clear();
    for (const Kept& one : kept)
        fields.push_back({one.kind, one.bytes.data(), static_cast<std::uint32_t>(one.bytes.size()), one.file});
    return true;
}
} // namespace septim::records
