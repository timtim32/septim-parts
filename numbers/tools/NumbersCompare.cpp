// numbers_compare FOLDER: gives the part the draws of the game that the describing side recorded, and compares each
// register. FOLDER holds cases.json and rows.json.
#include "Json.h"
#include "septim/numbers/Numbers.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>

using namespace septim::numbers;

namespace
{
struct Four
{
    float v[4];
};
using Key = std::tuple<Stage, std::uint32_t, std::string>; // Stage, register, name.
using Named = std::map<Key, Four>;
using KeySet = std::set<Key>;

bool Load(const std::string& path, json::Value& to)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return file && json::Reader::Read(text.str(), to);
}

Named Values(const json::Value& list)
{
    Named all;
    for (const json::Value& n : list.list)
    {
        Four f{};
        for (std::size_t i = 0; i < 4 && i < n["value"].list.size(); ++i)
            f.v[i] = n["value"].list[i].Float();
        all[{n["stage"].text == "vertex" ? Stage::Vertex : Stage::Pixel,
             static_cast<std::uint32_t>(n["register"].number), n["name"].text}] = f;
    }
    return all;
}

KeySet KeysOf(const Named& all)
{
    KeySet keys;
    for (const auto& one : all)
        keys.insert(one.first);
    return keys;
}

// The two halves of a shader that reads these. Registers beside each other with one name are one number, called after
// the first of them, because the data does not say which row of the number that is.
struct Pair
{
    std::uint32_t halves[2] = {NONE, NONE};
    struct Part
    {
        std::uint32_t name, row;
    };
    std::map<Key, Part> parts;
};

Pair Make(Shaders& shaders, const KeySet& keys)
{
    Pair pair;
    std::vector<Read> reads[2];
    std::string last;
    for (const Key& k : keys)
    {
        std::vector<Read>& r = reads[std::get<0>(k) == Stage::Vertex ? 0 : 1];
        const std::uint32_t at = std::get<1>(k);
        const bool goesOn = !r.empty() && last == std::get<2>(k) && r.back().first + r.back().count == at;
        if (goesOn)
            ++r.back().count;
        else
            r.push_back({std::get<2>(k) + " from " + std::to_string(at), at, 1, 0});
        last = std::get<2>(k);
        pair.parts[k] = {shaders.Name(std::get<0>(k), r.back().name), at - r.back().first};
    }
    for (int i = 0; i < 2; ++i)
    {
        std::string error;
        pair.halves[i] = shaders.Add(i == 0 ? Stage::Vertex : Stage::Pixel, reads[i], Packing::Close, error);
        if (pair.halves[i] == NONE)
            std::printf("%s\n", error.c_str());
    }
    return pair;
}

struct Totals
{
    long draws = 0, registers = 0, wrong = 0, bytes = 0, listed = 0, missed = 0, unknown = 0;
};

// Draws with both halves and compares every register that is read.
std::set<Key> DrawBoth(const Shaders& shaders, Numbers& numbers, const Pair& pair, const Named& expected, Totals& t)
{
    std::set<Key> changed;
    const Block blocks[2] = {numbers.Draw(pair.halves[0]), numbers.Draw(pair.halves[1])};
    ++t.draws;
    for (const auto& part : pair.parts)
    {
        const std::size_t i = std::get<0>(part.first) == Stage::Vertex ? 0 : 1;
        const std::uint32_t at = shaders.PlaceOf(pair.halves[i], std::get<1>(part.first));
        ++t.registers;
        t.wrong += blocks[i].data == nullptr || at == NONE ||
                   std::memcmp(blocks[i].data + at, expected.at(part.first).v, REGISTER_BYTES) != 0;
        for (std::uint32_t c = 0; c < blocks[i].changes; ++c)
            if (at >= blocks[i].changed[c].at && at - blocks[i].changed[c].at < blocks[i].changed[c].bytes)
                changed.insert(part.first);
    }
    for (const Block& b : blocks)
        for (std::uint32_t c = 0; c < b.changes; ++c)
            t.bytes += b.changed[c].bytes;
    return changed;
}

void Give(Numbers& numbers, const Pair& pair, const Named& values)
{
    for (const auto& part : pair.parts)
        numbers.Set(std::get<0>(part.first), part.second.name, values.at(part.first).v, 1, part.second.row);
}

void Print(const char* what, const Totals& t)
{
    std::printf("%-12s %4ld draws, %6ld registers, %ld wrong", what, t.draws, t.registers, t.wrong);
}
} // namespace

int main(int argc, char** argv)
{
    json::Value cases, rows;
    if (argc != 2 || !Load(std::string(argv[1]) + "/cases.json", cases) ||
        !Load(std::string(argv[1]) + "/rows.json", rows))
    {
        std::fprintf(stderr, "numbers_compare FOLDER, with cases.json and rows.json\n");
        return 2;
    }
    long wrong = 0;

    // Each draw by itself. What its shaders read is kept for the rows.
    std::map<std::pair<std::string, int>, std::set<KeySet>> known;
    Totals single;
    for (const json::Value& c : cases.list)
    {
        const Named values = Values(c["numbers"]);
        known[{c["place"].text, static_cast<int>(c["shaders"].number)}].insert(KeysOf(values));
        Shaders shaders;
        const Pair pair = Make(shaders, KeysOf(values));
        Numbers numbers(shaders);
        Give(numbers, pair, values);
        DrawBoth(shaders, numbers, pair, values, single);
    }
    Print("cases", single);
    std::printf("\n");
    wrong += single.wrong;

    for (std::size_t p = 0; p < rows.names.size(); ++p)
    {
        const std::string& place = rows.names[p];
        Shaders shaders;
        Numbers numbers(shaders);
        std::map<std::pair<int, KeySet>, Pair> pairs;
        std::map<std::pair<Stage, std::uint32_t>, Four> held; // By register: what the last draw that read it got.
        std::set<int> used;
        std::map<int, KeySet> namedSoFar;
        Totals t;
        for (const json::Value& draw : rows.list[p].list)
        {
            const int id = static_cast<int>(draw["shaders"].number);
            const auto read = static_cast<std::size_t>(draw["read"].number);
            const Named changed = Values(draw["changed"]);
            for (const auto& c : changed)
                held[{std::get<0>(c.first), std::get<1>(c.first)}] = c.second;
            std::set<KeySet>& sets = known[{place, id}];
            if (changed.size() == read)
                sets.insert(KeysOf(changed));
            // The registers this draw reads: as many as it says, and those that changed among them.
            const KeySet* reads = nullptr;
            for (const KeySet& k : sets)
            {
                bool fits = k.size() == read;
                for (const auto& c : changed)
                    fits = fits && k.count(c.first) != 0;
                for (const Key& one : k)
                    fits = fits && held.count({std::get<0>(one), std::get<1>(one)}) != 0;
                if (fits)
                    reads = &k;
            }
            // The data does not name them all: then those it has named for this shader up to here.
            KeySet& named = namedSoFar[id];
            for (const Key& k : KeysOf(changed))
                named.insert(k);
            if (reads == nullptr)
            {
                t.unknown += static_cast<long>(read - named.size());
                reads = &named;
            }
            const auto made = pairs.find({id, *reads});
            const Pair& pair = made != pairs.end() ? made->second : (pairs[{id, *reads}] = Make(shaders, *reads));
            Named expected;
            for (const Key& k : *reads)
                expected[k] = held.at({std::get<0>(k), std::get<1>(k)});
            Give(numbers, pair, expected);
            const std::set<Key> told = DrawBoth(shaders, numbers, pair, expected, t);
            if (!used.insert(id).second)
                for (const auto& c : changed)
                {
                    ++t.listed;
                    t.missed += told.count(c.first) == 0;
                }
        }
        Print(place.c_str(), t);
        std::printf(", %.0f new bytes a draw; %ld changes listed, %ld of them not new for the same half; %ld registers "
                    "not named\n",
                    static_cast<double>(t.bytes) / static_cast<double>(t.draws > 0 ? t.draws : 1), t.listed, t.missed,
                    t.unknown);
        wrong += t.wrong;
    }
    return wrong == 0 ? 0 : 1;
}
