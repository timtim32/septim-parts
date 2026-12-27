// Tries the terrain part on the ground of a game you own.
//
//     terrain_files page GAME       the points in the game of which the page of the describing side says the answer
//     terrain_files count GAME      all cells outdoors: water, borders that do not fit, and how far the two ways to cut
//                                   a square lie apart
//
// GAME is a data folder: all its files are on. Nothing that this prints belongs in the repository.
#include "TerrainOf.h"
#include "septim/core/Files.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>

using namespace septim;

namespace
{
struct Game
{
    std::vector<std::unique_ptr<core::DiskFile>> disk;
    std::unique_ptr<const records::Records> records;
    std::unique_ptr<const GroundKinds> kinds;

    // Without a name every file of the folder, else the main file and that one.
    bool Open(const char* folder, const char* only = nullptr)
    {
        namespace fs = std::filesystem;
        std::vector<records::DataFile> all;
        std::vector<std::string> wanted, faults;
        for (const fs::directory_entry& entry : fs::directory_iterator(folder))
        {
            const std::string name = entry.path().filename().string(), ending = entry.path().extension().string();
            if (!entry.is_regular_file() || (ending != ".esm" && ending != ".esp") ||
                (only != nullptr && ending != ".esm" && name != only))
                continue;
            disk.push_back(std::make_unique<core::DiskFile>(entry.path().string().c_str()));
            using Tenths = std::chrono::duration<std::int64_t, std::ratio<1, 10000000>>;
            const auto written = std::chrono::duration_cast<Tenths>(entry.last_write_time().time_since_epoch());
            const files::Source source{disk.back()->Size(),
                                       [](const void* own, std::uint64_t from, void* to, std::size_t n)
                                       { return static_cast<const core::DiskFile*>(own)->ReadAt(from, to, n); },
                                       disk.back().get()};
            all.push_back({name, written.count(), source});
            wanted.push_back(name);
        }
        records::Order order;
        std::string error;
        if (records::FindOrder(all, wanted, order, error))
            records = records::Records::Open(order.files, {}, error);
        if (records == nullptr)
        {
            std::fprintf(stderr, "error: %s\n", error.c_str());
            return false;
        }
        kinds = std::make_unique<const GroundKinds>(*records, faults);
        for (const std::string& fault : faults)
            std::fprintf(stderr, "error: %s\n", fault.c_str());
        return faults.empty();
    }

    std::optional<terrain::Cell> At(records::Id world, std::int32_t x, std::int32_t y) const
    {
        terrain::Cell cell;
        records::Land land;
        std::string error;
        if (ReadTerrain(*records, *kinds, world, x, y, cell, land, error))
            return cell;
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return std::nullopt;
    }
};

// ---- The page of 27 December 2026, "The examples" and those of worlds and later files ----

struct Point
{
    const char* world;
    double x, y;
    float height;
    float slope;                // Below 0: the page does not say.
    int material;               // The same.
    float water;                // NONE: there is none. ANY: the page does not say.
    const char* file = nullptr; // With this one, and the main file.
};
constexpr float NONE = -1e6f, ANY = -2e6f;
constexpr int EARTH = 2, GRASS = 4, STONE = 0;
const Point PAGE[] = {
    {"Tamriel", 9192, 25576, 58, 17.7f, EARTH, 0},
    {"Tamriel", 8192, 24576, -160, 0, EARTH, 0},
    {"Tamriel", 8896, 25408, -44, 32.1f, EARTH, 0},
    {"Tamriel", 11200, 28640, 524, 7.1f, GRASS, 0},
    {"Tamriel", 34768, 10192, 3056, 38.5f, EARTH, 3500},
    {"Tamriel", -60000.5, 60000.25, 10726.156f, 17.4f, GRASS, NONE},
    {"Tamriel", -0.5, -0.5, 3976.156f, 20.8f, EARTH, 3500},
    {"ToddTestLand2", 14336, 10240, -2048, 0, EARTH, 0},
    {"OblivionRD003", 30172, 148956, -2048, 0, STONE, 0},
    {"Tamriel", 12287, 25700, 419.438f, 8, GRASS, 0},
    {"Tamriel", 12288, 25700, 419.5f, 12.7f, GRASS, 0},
    {"Tamriel", 12289, 25700, 419.688f, 12.7f, GRASS, 0},
    {"Tamriel", 12287.9, 28671.9, 503.988f, 7.1f, GRASS, 0},
    {"Tamriel", 12288, 28672, 504, 7.1f, GRASS, 0},
    {"Tamriel", 262143.5, -264576, -4128.031f, 8, EARTH, 0},
    {"Tamriel", 262144, -264576, -4096, 26, EARTH, 0},
    {"Tamriel", 9728, 28480, 332, 18.6f, GRASS, 0},
    {"Tamriel", 9728.5, 28480, 332.062f, 18.6f, GRASS, 0},
    {"Tamriel", 9729, 28480, 332.375f, 26, GRASS, 0},
    {"ChorrolWorld", -55844, 99804, 14093.5f, -1, -1, ANY},
    {"BrumaWorld", 21980, 148956, 27022.75f, -1, -1, ANY},
    {"BrumaWorld", 13788, 148956, 26998.75f, -1, -1, ANY},
    {"Tamriel", 64896, 143616, 38608, -1, -1, ANY},
    {"Tamriel", -213504, -16128, 1160, -1, -1, ANY},
    {"Tamriel", 190720, -21760, 1024, -1, -1, ANY},
    {"Tamriel", 64896, 143616, 39256, -1, -1, ANY, "DLCFrostcrag.esp"},
    {"Tamriel", -213504, -16128, 520, -1, -1, ANY, "Knights.esp"},
    {"Tamriel", 190720, -21760, 976, -1, -1, ANY, "DLCMehrunesRazor.esp"},
};

int Page(const char* folder)
{
    std::map<std::string, Game> games;
    int wrong = 0;
    for (const Point& point : PAGE)
    {
        const std::string file = point.file != nullptr ? point.file : "none";
        const auto [found, isNew] = games.try_emplace(file);
        if (isNew && !found->second.Open(folder, file.c_str()))
            return 1;
        const Game& game = found->second;
        const records::Id world = game.records->FindNamed(point.world);
        const auto spot = terrain::SpotOf(point.x, point.y);
        const auto cell = game.At(world, spot->cellX, spot->cellY);
        if (!cell)
            return 1;
        const terrain::Ground ground = terrain::At(*cell, *spot);
        const float water = terrain::WaterOf(*cell).value_or(NONE);
        const bool good = std::fabs(ground.height - point.height) < 0.0011f &&
                          (point.slope < 0 || std::fabs(ground.slope - point.slope) < 0.051f) &&
                          (point.material < 0 || ground.kind.material == point.material) &&
                          (point.water == ANY || water == point.water);
        wrong += !good;
        std::printf("%s  %-13s %10.1f %10.1f  height %10.3f  slope %4.1f  kind %d  ", good ? "good " : "WRONG",
                    point.world, point.x, point.y, static_cast<double>(ground.height),
                    static_cast<double>(ground.slope), ground.kind.material);
        std::printf(water == NONE ? "no water" : "water %.0f", static_cast<double>(water));
        std::printf("%s%s\n", point.file != nullptr ? "  with " : "", point.file != nullptr ? point.file : "");
    }
    std::printf("%zu points, %d wrong\n", std::size(PAGE), wrong);
    return wrong != 0;
}

int Count(const char* folder)
{
    Game game;
    if (!game.Open(folder))
        return 1;
    std::uint32_t cells = 0, wet = 0, apart = 0, damaged = 0;
    std::map<std::string, std::uint32_t> worlds;
    std::uint64_t odd = 0;
    const float limits[] = {0, 8, 16, 32, 64};
    std::uint64_t over[std::size(limits)] = {};
    float most = 0;
    const records::Id tamriel = game.records->FindNamed("Tamriel");
    using Place = std::pair<std::int32_t, std::int32_t>;
    std::map<records::Id, std::map<Place, std::vector<float>>> grounds;
    for (const records::RoomPlace& place : game.records->Rooms())
    {
        if (place.inside || !place.hasPlace || place.keeper)
            continue;
        const auto cell = game.At(place.world, place.x, place.y);
        if (!cell)
        {
            ++damaged;
            continue;
        }
        ++cells;
        wet += terrain::WaterOf(*cell).has_value();
        if (game.records->OutermostWorld(place.world) != place.world || cell->heights.empty())
            continue;
        grounds[place.world][{place.x, place.y}] = cell->heights;
        if (place.world != tamriel)
            continue;
        for (std::uint32_t row = 0; row < terrain::SQUARES; ++row)
            for (std::uint32_t column = 1 - row % 2; column < terrain::SQUARES; column += 2)
            {
                const terrain::Spot middle{place.x, place.y, (static_cast<float>(column) + 0.5f) * terrain::SQUARE,
                                           (static_cast<float>(row) + 0.5f) * terrain::SQUARE};
                const float off = std::fabs(terrain::HeightAt(*cell, middle, terrain::Cuts::ByTurns) -
                                            terrain::HeightAt(*cell, middle, terrain::Cuts::AllSame));
                ++odd;
                for (std::size_t i = 0; i < std::size(limits); ++i)
                    over[i] += off > limits[i];
                most = std::max(most, off);
            }
    }
    std::uint32_t borders = 0;
    for (const auto& one : grounds)
        for (const auto& ground : one.second)
        {
            const auto& all = one.second;
            const Place at = ground.first;
            const std::vector<float>& heights = ground.second;
            constexpr std::uint32_t N = terrain::CORNERS;
            const auto look = [&](Place next, std::uint32_t mine, std::uint32_t its, std::uint32_t step)
            {
                const auto other = all.find(next);
                if (other == all.end())
                    return;
                ++borders;
                bool fits = true;
                for (std::uint32_t i = 0; i < N; ++i)
                    fits = fits && heights[mine + i * step] == other->second[its + i * step];
                apart += !fits;
                worlds[one.first == tamriel ? "Tamriel" : "others"] += !fits;
            };
            look({at.first + 1, at.second}, N - 1, 0, N);
            look({at.first, at.second + 1}, (N - 1) * N, 0, 1);
        }
    std::printf("%u cells outdoors, %u damaged; %u have water\n", cells, damaged, wet);
    std::printf("%u borders between grounds that count, %u do not fit", borders, apart);
    for (const auto& [name, many] : worlds)
        std::printf(", %s %u", name.c_str(), many);
    std::printf("\nodd squares of Tamriel, in their middle: %llu, the two cuts apart by more than",
                static_cast<unsigned long long>(odd));
    for (std::size_t i = 0; i < std::size(limits); ++i)
        std::printf("  %.0f: %.2f %%", static_cast<double>(limits[i]),
                    100.0 * static_cast<double>(over[i]) / static_cast<double>(odd));
    std::printf(", at most %.1f\n", static_cast<double>(most));
    return damaged != 0;
}
} // namespace

int main(int count, char** texts)
{
    if (count == 3 && std::strcmp(texts[1], "page") == 0)
        return Page(texts[2]);
    if (count == 3 && std::strcmp(texts[1], "count") == 0)
        return Count(texts[2]);
    std::printf("terrain_files page|count GAME\n");
    return 2;
}
