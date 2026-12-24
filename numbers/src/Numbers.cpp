#include "septim/numbers/Numbers.h"

#include <algorithm>
#include <cstring>

namespace septim::numbers
{
namespace
{
std::size_t Of(Stage stage) { return stage == Stage::Vertex ? 0 : 1; }
} // namespace

std::uint32_t Shaders::Name(Stage stage, const std::string& name) noexcept
{
    if (name.empty())
        return NONE;
    try
    {
        std::vector<std::string>& all = names[Of(stage)];
        const auto found = std::find(all.begin(), all.end(), name);
        const auto number = static_cast<std::uint32_t>(found - all.begin());
        if (found == all.end())
            all.push_back(name);
        return number;
    }
    catch (...)
    {
        return NONE; // No memory.
    }
}

std::uint32_t Shaders::Add(Stage stage, const std::vector<Read>& reads, Packing packing, std::string& error) noexcept
{
    try
    {
        error.clear();
        Half half{stage, 0, {}};
        bool isRead[REGISTERS] = {};
        for (const Read& r : reads)
        {
            if (r.count == 0 || r.count > REGISTERS || r.first > REGISTERS - r.count || r.row > REGISTERS - r.count)
            {
                error = "registers " + std::to_string(r.first) + " and on, " + std::to_string(r.count) + " of \"" +
                        r.name + "\": there are only " + std::to_string(REGISTERS);
                return NONE;
            }
            for (std::uint32_t i = r.first; i < r.first + r.count; ++i)
            {
                if (isRead[i])
                {
                    error = "register " + std::to_string(i) + " is read twice";
                    return NONE;
                }
                isRead[i] = true;
            }
            const std::uint32_t number = Name(stage, r.name);
            if (number == NONE && !r.name.empty())
                return NONE;
            half.pieces.push_back({number, r.first, r.count, r.row, 0});
        }
        std::sort(half.pieces.begin(), half.pieces.end(),
                  [](const Piece& a, const Piece& b) { return a.first < b.first; });
        for (Piece& p : half.pieces)
        {
            p.at = packing == Packing::Close ? half.bytes : p.first * REGISTER_BYTES;
            half.bytes = p.at + p.count * REGISTER_BYTES;
        }
        halves.push_back(std::move(half));
        return static_cast<std::uint32_t>(halves.size() - 1);
    }
    catch (...)
    {
        return NONE; // No memory.
    }
}

std::uint32_t Shaders::Bytes(std::uint32_t half) const noexcept
{
    return half < halves.size() ? halves[half].bytes : 0;
}

std::uint32_t Shaders::PlaceOf(std::uint32_t half, std::uint32_t registerNumber) const noexcept
{
    if (half < halves.size())
        for (const Piece& p : halves[half].pieces)
            if (registerNumber >= p.first && registerNumber - p.first < p.count)
                return p.at + (registerNumber - p.first) * REGISTER_BYTES;
    return NONE;
}

bool Numbers::Set(Stage stage, std::uint32_t name, const void* from, std::uint32_t rows, std::uint32_t row) noexcept
{
    if (name >= shaders->names[Of(stage)].size() || rows > REGISTERS || row > REGISTERS - rows)
        return false;
    if (rows == 0)
        return true;
    try
    {
        std::vector<Value>& all = values[Of(stage)];
        if (name >= all.size())
            all.resize(shaders->names[Of(stage)].size());
        Value& v = all[name];
        if (row > v.rows.size())
            return false;
        if (v.rows.size() < row + rows)
            v.rows.resize(row + rows);
        else if (std::memcmp(&v.rows[row], from, rows * sizeof(Register)) == 0)
            return true;
        std::memcpy(&v.rows[row], from, rows * sizeof(Register));
        ++v.version;
        return true;
    }
    catch (...)
    {
        return false; // No memory.
    }
}

bool Numbers::SetRegisters(Stage stage, std::uint32_t first, const void* from, std::uint32_t count) noexcept
{
    if (count > REGISTERS || first > REGISTERS - count)
        return false;
    if (count > 0)
        std::memcpy(&registers[Of(stage)][first], from, count * sizeof(Register));
    return true;
}

Block Numbers::Draw(std::uint32_t number) noexcept
{
    if (number >= shaders->halves.size())
        return {};
    const Shaders::Half& half = shaders->halves[number];
    try
    {
        if (number >= lasts.size())
            lasts.resize(shaders->halves.size());
        Last& last = lasts[number];
        if (last.versions.size() != half.pieces.size() || last.data.size() * sizeof(Register) != half.bytes)
        {
            last.known = false;
            last.data.assign(half.bytes / sizeof(Register), {});
            last.versions.assign(half.pieces.size(), 0);
            last.changed.reserve(last.data.size()); // Never more ranges than registers.
        }
    }
    catch (...)
    {
        return {}; // No memory.
    }

    Last& last = lasts[number];
    const std::vector<Value>& all = values[Of(half.stage)];
    last.changed.clear();
    for (std::size_t i = 0; i < half.pieces.size(); ++i)
    {
        const Shaders::Piece& p = half.pieces[i];
        Register* const held = &registers[Of(half.stage)][p.first];
        std::uint64_t version = 0; // Of a number that fills the whole piece.
        if (p.number < all.size() && all[p.number].rows.size() > p.row)
        {
            const Value& v = all[p.number];
            const std::size_t rows = std::min<std::size_t>(p.count, v.rows.size() - p.row);
            // Always, because another half may have put something else there, and a third one may read it without a
            // name.
            std::memcpy(held, &v.rows[p.row], rows * sizeof(Register));
            if (rows == p.count)
                version = v.version;
        }
        if (last.known && version != 0 && last.versions[i] == version)
            continue;
        last.versions[i] = version;

        Register* const data = &last.data[p.at / sizeof(Register)];
        for (std::uint32_t r = 0; r < p.count; ++r)
        {
            // As bits: 0 is not minus 0, and what is not a number is like any other.
            if (last.known && data[r].bits[0] == held[r].bits[0] && data[r].bits[1] == held[r].bits[1])
                continue;
            data[r] = held[r];
            const std::uint32_t at = p.at + r * REGISTER_BYTES;
            if (!last.changed.empty() && last.changed.back().at + last.changed.back().bytes == at)
                last.changed.back().bytes += REGISTER_BYTES;
            else
                last.changed.push_back({at, REGISTER_BYTES});
        }
    }
    last.known = true;
    return {reinterpret_cast<const std::uint8_t*>(last.data.data()), half.bytes, last.changed.data(),
            static_cast<std::uint32_t>(last.changed.size())};
}

void Numbers::Forget(std::uint32_t half) noexcept
{
    if (half < lasts.size())
        lasts[half].known = false;
}

void Numbers::ForgetAll() noexcept
{
    for (Last& last : lasts)
        last.known = false;
}
} // namespace septim::numbers
