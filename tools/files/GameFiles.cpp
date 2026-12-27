// Tries the archives and records parts on the files of a game you own.
//
//     game_files archive FILE [THREADS]        opens it, reads every file in it, and says how long that took
//     game_files files FILE                    a line for each file in it: checksum, size, name
//     game_files records FILE [ROOM [ARCHIVE...]]   walks the file; with a room: what is in it, and whether its models
//     are there game_files things FILE                   a line for each thing in each room, and for each base that one
//     of them has
//
// compare.py reads the lines of `files` and `things`.
#include "septim/archives/Archive.h"
#include "septim/core/Files.h"
#include "septim/records/Records.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// After it.
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

using namespace septim;
using archives::Archive;

namespace
{
files::Source SourceOf(const core::DiskFile& file)
{
    return {file.Size(),
            [](const void* own, std::uint64_t from, void* to, std::size_t n)
            { return static_cast<const core::DiskFile*>(own)->ReadAt(from, to, n); },
            &file};
}

using Clock = std::chrono::steady_clock;
double Since(Clock::time_point begin)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
}

// The most memory this program has had, in MB.
double MostMemory()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters = {};
    GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters);
    return static_cast<double>(counters.PeakPagefileUsage) / 1e6;
#else
    rusage usage = {};
    getrusage(RUSAGE_SELF, &usage);
#ifdef __APPLE__
    return static_cast<double>(usage.ru_maxrss) / 1e6;
#else
    return static_cast<double>(usage.ru_maxrss) / 1e3;
#endif
#endif
}

int Wrong(const std::string& what)
{
    std::fprintf(stderr, "error: %s\n", what.c_str());
    return 1;
}

std::unique_ptr<const Archive> OpenArchive(const core::DiskFile& file, const char* name)
{
    std::string error;
    std::unique_ptr<const Archive> archive = Archive::Open(SourceOf(file), error);
    if (archive == nullptr)
        Wrong(std::string(name) + ": " + error);
    return archive;
}

std::uint32_t Checksum(const std::vector<std::uint8_t>& bytes)
{
    static const std::vector<std::uint32_t> table = []
    {
        std::vector<std::uint32_t> all(256);
        for (std::uint32_t i = 0; i < 256; ++i)
        {
            all[i] = i;
            for (int k = 0; k < 8; ++k)
                all[i] = all[i] >> 1 ^ (all[i] & 1 ? 0xEDB88320u : 0);
        }
        return all;
    }();
    std::uint32_t sum = 0xFFFFFFFF;
    for (const std::uint8_t byte : bytes)
        sum = sum >> 8 ^ table[(sum ^ byte) & 0xFF];
    return ~sum;
}

int TryArchive(const char* name, int threads)
{
    const Clock::time_point begin = Clock::now();
    const core::DiskFile file(name);
    const auto archive = OpenArchive(file, name);
    if (archive == nullptr)
        return 1;
    const double opened = Since(begin), memory = MostMemory();
    std::atomic<std::size_t> next{0}, bad{0};
    std::atomic<std::uint64_t> all{0};
    const auto work = [&]
    {
        std::vector<std::uint8_t> bytes;
        std::string error;
        for (std::size_t i = next++; i < archive->Count(); i = next++)
            if (archive->Find(archive->Name(i)) != i || !archive->Read(i, bytes, error))
                bad += Wrong(archive->Name(i) + ": " + error);
            else
                all += bytes.size();
    };
    const Clock::time_point reading = Clock::now();
    std::vector<std::thread> more;
    for (int i = 1; i < threads; ++i)
        more.emplace_back(work);
    work();
    for (std::thread& thread : more)
        thread.join();
    std::printf("%s: opened in %.2f ms with %.1f MB; %zu files, %zu bad, %.1f MB in %.0f ms with %d threads, most "
                "memory %.1f MB\n",
                name, opened, memory, archive->Count(), bad.load(), static_cast<double>(all) / 1e6, Since(reading),
                threads, MostMemory());
    return bad == 0 ? 0 : 1;
}

int ListFiles(const char* name)
{
    const core::DiskFile file(name);
    const auto archive = OpenArchive(file, name);
    if (archive == nullptr)
        return 1;
    std::vector<std::uint8_t> bytes;
    std::string error;
    for (std::size_t i = 0; i < archive->Count(); ++i)
    {
        if (!archive->Read(i, bytes, error))
            return Wrong(archive->Name(i) + ": " + error);
        std::printf("%08x %zu %s\n", Checksum(bytes), bytes.size(), archive->Name(i).c_str());
    }
    return 0;
}

std::uint32_t Bits(float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, 4);
    return bits;
}

int ListThings(const records::Records& game)
{
    using namespace records;
    std::set<Id> bases;
    std::string error;
    for (const RoomPlace& place : game.Rooms())
    {
        Room room;
        if (!game.ReadRoom(place, room, error))
            return Wrong(error);
        if (room.broken != 0)
            return Wrong(room.editorName + " has broken things");
        std::printf("room %x %d %s|%s", room.id, room.flags, room.editorName.c_str(), room.name.c_str());
        if (const auto& light = room.light)
        {
            for (const Colour& colour : {light->ambient, light->sun, light->fog})
                std::printf(" %d,%d,%d", colour[0], colour[1], colour[2]);
            std::printf(" %x %x %d %d %x %x", Bits(light->fogNear), Bits(light->fogFar), light->turnFlat, light->turnUp,
                        Bits(light->sunFade), Bits(light->fogEnd));
        }
        std::printf("\n");
        for (const Thing& thing : room.things)
        {
            bases.insert(thing.base);
            std::printf("thing %x %d %x %x", thing.id, static_cast<int>(thing.what), thing.flags, thing.base);
            for (const auto& three : {thing.place, thing.turn})
                for (const float value : three)
                    std::printf(" %x", Bits(value));
            std::printf(" %x %d %x %d", Bits(thing.size), thing.off, thing.follows, thing.against);
            if (thing.exit)
            {
                const RoomPlace* const there = game.RoomOf(thing.exit->door);
                std::printf(" to %x %x", thing.exit->door, there != nullptr ? there->id : 0);
                for (const auto& three : {thing.exit->place, thing.exit->turn})
                    for (const float value : three)
                        std::printf(" %x", Bits(value));
            }
            if (thing.lock)
                std::printf(" lock %d %x %d", thing.lock->level, thing.lock->key, thing.lock->leveled);
            std::printf("\n");
        }
    }
    for (const Id id : bases)
    {
        Base base;
        if (!game.ReadBase(id, base, error))
            return Wrong(error);
        std::printf("base %x %s %s|%s|%s %d", id, Text(base.kind).c_str(), base.editorName.c_str(), base.name.c_str(),
                    base.model.c_str(), base.doorFlags);
        if (const auto& lamp = base.lamp)
            std::printf(" lamp %d %u %d,%d,%d %x %x %x %x", lamp->seconds, lamp->radius, lamp->colour[0],
                        lamp->colour[1], lamp->colour[2], lamp->flags, Bits(lamp->falloff), Bits(lamp->view),
                        Bits(lamp->fade));
        std::printf("\n");
    }
    return 0;
}

int ShowRoom(const records::Records& game, const char* name, const std::vector<const char*>& archiveNames)
{
    using namespace records;
    std::vector<std::unique_ptr<core::DiskFile>> disk;
    std::vector<std::unique_ptr<const Archive>> opened;
    for (const char* const archive : archiveNames)
    {
        disk.push_back(std::make_unique<core::DiskFile>(archive));
        opened.push_back(OpenArchive(*disk.back(), archive));
        if (opened.back() == nullptr)
            return 1;
    }
    const RoomPlace* const place = game.FindRoom(name);
    if (place == nullptr)
        return Wrong(std::string("no room ") + name);
    std::string error;
    Room room;
    const Clock::time_point begin = Clock::now();
    if (!game.ReadRoom(*place, room, error))
        return Wrong(error);
    std::map<Id, Base> bases;
    for (const Thing& thing : room.things)
        if (bases.count(thing.base) == 0 && !game.ReadBase(thing.base, bases[thing.base], error))
            return Wrong(error);
    const double took = Since(begin);
    std::printf("%s, \"%s\", %x: %zu things of %zu bases, %u broken, in %.2f ms\n", room.editorName.c_str(),
                room.name.c_str(), room.id, room.things.size(), bases.size(), room.broken, took);
    if (const auto& light = room.light)
        std::printf("light %d %d %d, sun %d %d %d, fog %d %d %d from %g to %g\n", light->ambient[0], light->ambient[1],
                    light->ambient[2], light->sun[0], light->sun[1], light->sun[2], light->fog[0], light->fog[1],
                    light->fog[2], light->fogNear, light->fogFar);
    std::set<std::string> models;
    std::vector<std::uint8_t> bytes;
    int missing = 0;
    for (const Thing& thing : room.things)
    {
        const Base& base = bases[thing.base];
        std::printf("%6x %s %-28s at %8.1f %8.1f %8.1f turn %6.2f %6.2f %6.2f size %.2f%s%s %s", thing.id,
                    Text(base.kind).c_str(), base.editorName.c_str(), thing.place[0], thing.place[1], thing.place[2],
                    thing.turn[0], thing.turn[1], thing.turn[2], thing.size, base.loose ? " loose" : "",
                    thing.off ? " off" : "", base.model.c_str());
        if (base.lamp)
            std::printf(" [lamp: radius %u, colour %d %d %d, flags %x, fade %.2f]", base.lamp->radius,
                        base.lamp->colour[0], base.lamp->colour[1], base.lamp->colour[2], base.lamp->flags,
                        base.lamp->fade);
        if (thing.exit)
        {
            const RoomPlace* const there = game.RoomOf(thing.exit->door);
            std::printf(" [to door %x in %x %s, arrive at %.1f %.1f %.1f]", thing.exit->door,
                        there != nullptr ? there->id : 0, there != nullptr && there->inside ? "inside" : "outside",
                        thing.exit->place[0], thing.exit->place[1], thing.exit->place[2]);
        }
        std::printf("\n");
        if (base.model.empty() || !models.insert(base.model).second || opened.empty())
            continue;
        bool there = false;
        for (const auto& archive : opened)
            if (const auto found = archive->Find("meshes\\" + base.model); found && !there)
                there = archive->Read(*found, bytes, error);
        if (!there)
            missing += Wrong("no model " + base.model);
    }
    std::printf("%zu models, %d missing\n", models.size(), missing);
    return missing == 0 ? 0 : 1;
}

int TryRecords(int argc, char** argv, bool list)
{
    const Clock::time_point begin = Clock::now();
    const core::DiskFile file(argv[2]);
    std::string error;
    const auto game = records::Records::Open(SourceOf(file), error);
    if (game == nullptr)
        return Wrong(error);
    if (list)
        return ListThings(*game);
    std::uint32_t seen = 0;
    for (const records::Counted& one : game->Kinds())
    {
        std::printf("%s %u  ", records::Text(one.kind).c_str(), one.count);
        seen += one.count;
    }
    std::printf(
        "\nwalked in %.0f ms, most memory %.1f MB: %u records and %u groups, the head says %u together; %zu rooms\n",
        Since(begin), MostMemory(), seen - 1, game->Groups(), game->Promised(), game->Rooms().size());
    return argc > 3 ? ShowRoom(*game, argv[3], {argv + 4, argv + argc}) : 0;
}
} // namespace

int main(int argc, char** argv)
{
    const std::string what = argc > 2 ? argv[1] : "";
    if (what == "archive")
        return TryArchive(argv[2], argc > 3 ? std::atoi(argv[3]) : 1);
    if (what == "files")
        return ListFiles(argv[2]);
    if (what == "records" || what == "things")
        return TryRecords(argc, argv, what == "things");
    std::printf("game_files archive FILE [THREADS] | files FILE | records FILE [ROOM [ARCHIVE...]] | things FILE\n");
    return 2;
}
