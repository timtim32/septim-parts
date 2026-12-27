// Tries the weather part, and the weathers, climates and regions of the records part, on the files of a game you own.
//
//     weather_files read GAME                  reads all of them, says what is left out by kind, and works out every
//                                              weather at every hour and on the way to every other one
//     weather_files lands GAME                 the regions that lands name, and the climates of worlds and rooms
//     weather_files look GAME CLIMATE WEATHER HOUR [BEFORE SHARE]   what it gives then; numbers in hex
//     weather_files days GAME REGION DAYS      which share of the time each weather has for who stays in one region
//
// GAME is a data folder: all its files are on. Nothing that this prints belongs in the repository.
#include "WeatherOf.h"
#include "septim/core/Files.h"
#include "septim/weather/Falling.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <random>

using namespace septim;

namespace
{
int Wrong(const std::string& what)
{
    std::fprintf(stderr, "error: %s\n", what.c_str());
    return 1;
}

struct Game
{
    std::vector<std::unique_ptr<core::DiskFile>> disk;
    std::unique_ptr<const records::Records> records;
    weather::Almanac almanac;

    bool Open(const char* folder)
    {
        namespace fs = std::filesystem;
        std::vector<records::DataFile> all;
        std::vector<std::string> wanted;
        for (const fs::directory_entry& entry : fs::directory_iterator(folder))
        {
            const std::string name = entry.path().filename().string(), ending = entry.path().extension().string();
            if (!entry.is_regular_file() || (ending != ".esm" && ending != ".esp"))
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
        if (records == nullptr || !AlmanacOf(*records, almanac, error))
            return Wrong(error) == 0;
        return true;
    }
};

template <class Form> void Count(const records::Records& game, records::Kind kind)
{
    std::map<std::string, std::uint32_t> skipped;
    std::uint32_t count = 0, more = 0;
    std::string error;
    for (const records::Id id : game.OfKind(kind))
    {
        Form form;
        if (!records::Read(game, id, form, error))
            Wrong(error);
        ++count;
        more += game.FilesOf(id).size() > 1;
        for (const records::Counted& one : form.skippedFields)
            skipped[records::Text(one.kind)] += one.count;
    }
    std::printf("%s: %u read, %u of them in more than one file. Left out:", records::Text(kind).c_str(), count, more);
    for (const auto& [name, times] : skipped)
        std::printf(" %s %u", name.c_str(), times);
    std::printf("\n");
}

bool Good(const weather::Look& look)
{
    bool good = std::isfinite(look.fogNear) && std::isfinite(look.fogFar) && look.wind >= 0 && look.wind <= 1;
    for (const auto& colour : look.colours)
        for (const float one : colour)
            good = good && one >= 0 && one <= 1;
    for (const float one : look.eye)
        good = good && std::isfinite(one);
    return good;
}

int Read(const Game& game)
{
    const records::Records& records = *game.records;
    Count<records::Weather>(records, records::Letters("WTHR"));
    Count<records::Climate>(records, records::Letters("CLMT"));
    Count<records::Region>(records, records::Letters("REGN"));

    std::uint32_t lists = 0, marks = 0, unknown = 0, outlines = 0;
    const auto known = [&](const std::vector<weather::Chance>& all)
    {
        for (const weather::Chance& one : all)
            unknown += game.almanac.FindWeather(one.weather) == nullptr;
    };
    for (const weather::Region& one : game.almanac.regions)
    {
        lists += !one.weathers.empty();
        marks += !one.weathers.empty() && one.goesBeforeOthers;
        outlines += static_cast<std::uint32_t>(one.outlines.size());
        known(one.weathers);
    }
    for (const weather::Climate& one : game.almanac.climates)
        known(one.weathers);
    std::printf("%u regions have a list of weathers, %u of these go before others; %u outlines; %u weathers in lists "
                "that are not there\n",
                lists, marks, outlines, unknown);

    const weather::Settings settings;
    std::uint64_t looks = 0, wrong = 0;
    for (const weather::Climate& climate : game.almanac.climates)
        for (const weather::Weather& now : game.almanac.weathers)
            for (const weather::Weather& before : game.almanac.weathers)
                for (int hour = 0; hour < 24; ++hour)
                {
                    weather::Sky sky;
                    sky.where = weather::Where::Outside;
                    sky.climate = climate.id;
                    sky.now = now.id;
                    sky.before = &now == &before ? 0 : before.id;
                    sky.share = &now == &before ? 1 : static_cast<float>(hour) / 24;
                    sky.hour = hour + 0.4;
                    wrong += !Good(weather::LookNow(sky, game.almanac, {}, settings));
                    ++looks;
                }
    std::printf("%llu looks, %llu wrong\n", static_cast<unsigned long long>(looks),
                static_cast<unsigned long long>(wrong));
    return wrong == 0 && unknown == 0 ? 0 : 1;
}

int Lands(const Game& game)
{
    const records::Records& records = *game.records;
    std::uint32_t lands = 0, named = 0, bare = 0, unknown = 0, elsewhere = 0, inside = 0, likeOutside = 0, own = 0;
    std::string error;
    for (const records::RoomPlace& place : records.Rooms())
    {
        records::Room room;
        if (!records.ReadRoom(place.id, room, error))
            return Wrong(error);
        if (room.inside)
        {
            likeOutside += room.likeOutside;
            own += room.likeOutside && room.climate != 0;
            continue;
        }
        ++lands;
        (room.regions.empty() ? bare : named) += 1;
        bool other = false;
        for (const records::Id id : room.regions)
        {
            const weather::Region* const region = game.almanac.FindRegion(id);
            unknown += region == nullptr;
            other = other || (region != nullptr && region->world != place.world);
        }
        elsewhere += other;
        if (!place.hasPlace || place.keeper)
            continue;
        const auto middle = [](std::int32_t at) { return (static_cast<float>(at) + 0.5f) * records::LAND_SIZE; };
        inside += weather::RegionAt(game.almanac, room.regions, place.world, middle(place.x), middle(place.y)) != 0;
    }
    std::printf("%u lands: %u name regions, %u do not. %u names of no region, %u lands name one of another world. The "
                "middle of %u is in a region\n",
                lands, named, bare, unknown, elsewhere, inside);
    std::printf("%u rooms like outside, %u with a climate of their own\n", likeOutside, own);
    std::uint32_t worlds = 0, within = 0, climates = 0;
    for (const records::Id id : records.OfKind(records::Letters("WRLD")))
    {
        records::World world;
        if (!records::Read(records, id, world, error))
            return Wrong(error);
        ++worlds;
        within += world.within != 0;
        climates += world.climate != 0;
    }
    std::printf("%u worlds, %u within another one, %u with a climate\n", worlds, within, climates);
    return 0;
}

int Print(const Game& game, int argc, char** argv)
{
    using namespace weather;
    const auto number = [&](int i) { return static_cast<Id>(std::strtoul(argv[i], nullptr, 16)); };
    const Settings settings;
    Sky sky;
    sky.where = Where::Outside;
    sky.climate = number(3);
    sky.now = number(4);
    sky.hour = std::atof(argv[5]);
    if (argc > 7)
    {
        sky.before = number(6);
        sky.share = static_cast<float>(std::atof(argv[7]));
    }
    const Climate* const climate = game.almanac.FindClimate(sky.climate);
    if (climate == nullptr || game.almanac.FindWeather(sky.now) == nullptr)
        return Wrong("no such climate or weather");
    const Look look = LookNow(sky, game.almanac, {}, settings);
    for (const ColourOf which : {HIGH, NEAR_HORIZON, AMBIENT, SUNLIGHT, FOG})
        std::printf("%.1f %.1f %.1f | ", 255 * static_cast<double>(look.colours[which][0]),
                    255 * static_cast<double>(look.colours[which][1]),
                    255 * static_cast<double>(look.colours[which][2]));
    const SunNow sun = SunAt(sky.hour, *climate, settings);
    const std::array<Fall, 2> falls = FallsNow(sky, game.almanac);
    std::printf("%.0f %.0f | %.0f %.0f %.2f | %.2f | wind %.4f | falls %.3f %.3f\n", static_cast<double>(look.fogNear),
                static_cast<double>(look.fogFar), static_cast<double>(sun.place[0]), static_cast<double>(sun.place[2]),
                static_cast<double>(sun.solid), static_cast<double>(StarsAt(sky.hour, *climate, settings)),
                static_cast<double>(look.wind), static_cast<double>(falls[0].strength),
                static_cast<double>(falls[1].strength));
    return 0;
}

int Days(const Game& game, char** argv)
{
    using namespace weather;
    const Settings settings;
    const Region* const region = game.almanac.FindRegion(static_cast<Id>(std::strtoul(argv[3], nullptr, 16)));
    if (region == nullptr)
        return Wrong("no such region");
    std::mt19937 chance(1);
    const Dice dice = [&] { return static_cast<std::uint32_t>(chance()); };
    Clock clock;
    clock.values.speed = 3000; // The shares do not hang on it.
    Sky sky;
    GoTo(sky, Where::Outside, 0, region->id, settings);
    const float last = clock.values.daysPassed + static_cast<float>(std::atof(argv[4]));
    std::map<Id, std::uint64_t> pictures;
    std::uint64_t all = 0;
    const auto begin = std::chrono::steady_clock::now();
    while (clock.values.daysPassed < last)
    {
        clock.Go(0.05);
        Update(sky, clock.Hour(), game.almanac, dice, settings);
        ++pictures[sky.now];
        ++all;
    }
    const std::chrono::duration<double, std::nano> took = std::chrono::steady_clock::now() - begin;
    for (const auto& [id, count] : pictures)
        std::printf("%08X %.2f %%\n", id, 100 * static_cast<double>(count) / static_cast<double>(all));
    std::printf("%.0f ns for a picture\n", took.count() / static_cast<double>(all));
    return 0;
}
} // namespace

int main(int argc, char** argv)
{
    const auto is = [&](const char* name, int from) { return argc >= from && std::strcmp(argv[1], name) == 0; };
    if (!is("read", 3) && !is("lands", 3) && !is("look", 6) && !is("days", 5))
        return Wrong("usage: weather_files read|lands|look|days GAME ...");
    Game game;
    if (!game.Open(argv[2]))
        return 1;
    return is("read", 3)    ? Read(game)
           : is("lands", 3) ? Lands(game)
           : is("look", 6)  ? Print(game, argc, argv)
                            : Days(game, argv);
}
