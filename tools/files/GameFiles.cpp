// Tries the archives and records parts on the files of a game you own.
//
//     game_files archive FILE [THREADS]        opens it, reads every file in it, and says how long that took
//     game_files files FILE                    a line for each file in it: checksum, size, name
//     game_files records GAME [ROOM [ARCHIVE...]]   walks the files; with a room: what is in it, and whether its
//                                              models are there
//     game_files things GAME                   a line for each room, for each thing in it, and for each base that one
//                                              of them has
//     game_files forms GAME [all]              a line for each form that is there at the start, or for all of them: its
//                                              number, kind and flags, and the files that have it
//     game_files kinds GAME                    reads every form of every kind, and says how many and how long
//     game_files ask GAME [THREADS]            asks from several threads at once, and says how long an answer takes
//     game_files state GAME [CHANGED [SEED]]   holds the state of all things against their records, changes many of
//     them
//                                              at random, and saves and loads that, also with another order of files
//
// GAME is a data file, for that one and the files that it builds on, or a folder, for all its files. With
// `--plugins Plugins.txt` before the command only the files count that this one names. compare.py reads the lines of
// `files`, `things` and `forms`.
#include "../../state/tests/Anybody.h"
#include "FromRecords.h"
#include "septim/archives/Archive.h"
#include "septim/core/Files.h"
#include "septim/records/Kinds.h"
#include "septim/records/Records.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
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

// The memory of this program, in MB: the most it has had, or what it has now, where the system says so.
double Memory(bool now)
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters = {};
    GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters);
    return static_cast<double>(now ? counters.PagefileUsage : counters.PeakPagefileUsage) / 1e6;
#else
    if (now)
        return 0;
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
    const double opened = Since(begin), memory = Memory(false);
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
                threads, Memory(false));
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

// The files of a game, and what is in them.
struct Game
{
    std::vector<std::unique_ptr<core::DiskFile>> disk;
    std::unique_ptr<const records::Records> records;

    // `plugins` is a Plugins.txt, or null. Turned round, the file that was written last is the first.
    bool Open(const std::filesystem::path& path, const char* plugins, bool turned = false)
    {
        namespace fs = std::filesystem;
        const bool one = !fs::is_directory(path);
        std::vector<records::DataFile> folder;
        std::vector<std::string> wanted;
        for (const fs::directory_entry& entry : fs::directory_iterator(one ? path.parent_path() : path))
        {
            const std::string name = entry.path().filename().string();
            const std::string ending = entry.path().extension().string();
            if (!entry.is_regular_file() || (ending != ".esm" && ending != ".esp"))
                continue;
            disk.push_back(std::make_unique<core::DiskFile>(entry.path().string().c_str()));
            using Tenths = std::chrono::duration<std::int64_t, std::ratio<1, 10000000>>;
            const auto written = std::chrono::duration_cast<Tenths>(entry.last_write_time().time_since_epoch());
            folder.push_back({name, turned ? -written.count() : written.count(), SourceOf(*disk.back())});
            if (!one)
                wanted.push_back(name);
        }
        if (one)
            wanted.push_back(path.filename().string());
        if (plugins != nullptr)
        {
            std::ifstream file(plugins, std::ios::binary);
            wanted = records::NamesIn(std::string(std::istreambuf_iterator<char>(file), {}));
        }
        records::Order order;
        std::string error;
        if (!records::FindOrder(folder, wanted, order, error))
            return Wrong(error) == 0;
        for (const std::string& message : order.messages)
            std::fprintf(stderr, "%s\n", message.c_str());
        records = records::Records::Open(order.files, {}, error);
        return records != nullptr || Wrong(error) == 0;
    }
};

// Of everything that is there at the start, or of all, by number.
std::vector<records::Id> AllForms(const records::Records& game, bool all)
{
    using namespace records;
    std::vector<Id> ids;
    for (const Counted& kind : game.Kinds())
        for (const Id id : game.OfKind(kind.kind))
            ids.push_back(id);
    std::vector<Id> in;
    std::string error;
    if (all)
        for (const RoomPlace& room : game.Rooms())
        {
            ids.push_back(room.id);
            if (!game.FormsIn(room.id, in, error))
                Wrong(error);
            ids.insert(ids.end(), in.begin(), in.end());
        }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
}

int ListForms(const records::Records& game, bool all)
{
    for (const records::Id id : AllForms(game, all))
    {
        const auto form = game.Find(id);
        std::printf("%08X\t%s\t%X", id, records::Text(form->kind).c_str(), form->flags);
        for (const std::uint8_t file : game.FilesOf(id))
            std::printf("\t%s", game.Files()[file].name.c_str());
        std::printf("\n");
    }
    return 0;
}

int ListThings(const records::Records& game)
{
    using namespace records;
    std::set<Id> bases;
    std::string error;
    for (const RoomPlace& place : game.Rooms())
    {
        Room room;
        if (!game.ReadRoom(place.id, room, error))
            return Wrong(error);
        if (room.broken != 0)
            return Wrong(std::to_string(room.id) + " " + room.editorName + " has broken things");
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
            std::printf(" of %x %x %d many %d %d", thing.owner, thing.ownerGlobal, thing.ownerRank, thing.count,
                        thing.open);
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
        std::printf(" %d", base.food);
        if (Contents in; Read(game, id, in, error))
            for (const Contents::Line& line : in.lines)
                std::printf(" %x*%d", line.what, line.count);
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
    if (!game.ReadRoom(place->id, room, error))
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
                    thing.turn[0], thing.turn[1], thing.turn[2], thing.size, base.canBeTaken ? " taken" : "",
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

int TryRecords(int argc, char** argv, const char* plugins)
{
    const Clock::time_point begin = Clock::now();
    Game game;
    if (!game.Open(argv[2], plugins))
        return 1;
    const double took = Since(begin);
    for (const records::Counted& one : game.records->Kinds())
        std::printf("%s %u  ", records::Text(one.kind).c_str(), one.count);
    std::printf("\n");
    for (const records::FileOn& file : game.records->Files())
        std::printf("%-28s %s %7u records and %5u groups, the head says %7u together\n", file.name.c_str(),
                    file.master ? "master " : "plug-in", file.records, file.groups, file.promised);
    std::printf("walked in %.0f ms, most memory %.1f MB: %zu rooms, %zu settings, %u records passed over\n", took,
                Memory(false), game.records->Rooms().size(), game.records->Settings().size(), game.records->Refused());
    return argc > 3 ? ShowRoom(*game.records, argv[3], {argv + 4, argv + argc}) : 0;
}

template <class Form> bool ReadsAs(const records::Records& game, records::Id id)
{
    Form form;
    std::string error;
    return records::Read(game, id, form, error) || Wrong(error) == 0;
}

int ReadKinds(const records::Records& game)
{
    using namespace records;
    const std::pair<Kind, bool (*)(const Records&, Id)> readers[] = {
        {Letters("GLOB"), ReadsAs<Global>},         {Letters("RACE"), ReadsAs<Race>},
        {Letters("CLAS"), ReadsAs<Class>},          {Letters("SKIL"), ReadsAs<Skill>},
        {Letters("BSGN"), ReadsAs<BirthSign>},      {Letters("LTEX"), ReadsAs<GroundKind>},
        {Letters("LAND"), ReadsAs<Land>},           {Letters("WATR"), ReadsAs<Water>},
        {Letters("WRLD"), ReadsAs<records::World>}, {Letters("CONT"), ReadsAs<Contents>},
        {Letters("NPC_"), ReadsAs<Contents>},       {Letters("CREA"), ReadsAs<Contents>},
    };
    struct Read
    {
        std::uint32_t forms = 0, bad = 0;
        std::uint64_t fields = 0;
        double took = 0, meant = 0;
    };
    std::map<std::string, Read> kinds;
    FormFields fields;
    std::string error;
    int bad = 0;
    for (const Id id : AllForms(game, true))
    {
        const Kind kind = game.Find(id)->kind;
        Read& one = kinds[Text(kind)];
        ++one.forms;
        const Clock::time_point begin = Clock::now();
        if (!game.ReadFields(id, fields, error))
            bad += Wrong(error);
        const double fieldsTook = Since(begin);
        const Clock::time_point middle = Clock::now();
        one.fields += fields.all.size();
        for (const auto& reader : readers)
            if (reader.first == kind && !reader.second(game, id))
                ++bad;
        one.took += fieldsTook;
        one.meant += Since(middle);
    }
    for (const auto& [kind, one] : kinds)
        std::printf("%s %7u forms, %8llu fields, %6.1f us each, and %6.1f us for what they mean\n", kind.c_str(),
                    one.forms, static_cast<unsigned long long>(one.fields), 1000 * one.took / one.forms,
                    1000 * one.meant / one.forms);
    std::printf("%d bad\n", bad);
    return bad == 0 ? 0 : 1;
}

int Ask(const records::Records& game, int threads)
{
    using namespace records;
    const std::vector<Id> ids = AllForms(game, true);
    struct Question
    {
        const char* name;
        int times;
        std::uint64_t (*ask)(const Records&, const std::vector<Id>&, std::uint32_t);
    };
    const Question questions[] = {
        {"a form by its number", 1000000,
         [](const Records& g, const std::vector<Id>& all, std::uint32_t n) -> std::uint64_t
         { return g.Find(all[n % all.size()])->flags; }},
        {"its fields", 100000,
         [](const Records& g, const std::vector<Id>& all, std::uint32_t n) -> std::uint64_t
         {
             FormFields fields;
             std::string error;
             g.ReadFields(all[n % all.size()], fields, error);
             return fields.bytes.size();
         }},
        {"the land at a place", 1000000,
         [](const Records& g, const std::vector<Id>&, std::uint32_t n) -> std::uint64_t
         {
             const RoomPlace* const at =
                 g.RoomAt(TAMRIEL, static_cast<int>(n % 128) - 64, static_cast<int>(n / 128 % 128) - 64);
             return at != nullptr ? at->id : 0;
         }},
        {"a room with all its things", 5000,
         [](const Records& g, const std::vector<Id>&, std::uint32_t n) -> std::uint64_t
         {
             Room room;
             std::string error;
             g.ReadRoom(g.Rooms()[n % g.Rooms().size()].id, room, error);
             return room.things.size();
         }},
        {"the ground at a place", 5000,
         [](const Records& g, const std::vector<Id>&, std::uint32_t n) -> std::uint64_t
         {
             Id number = 0;
             Land land;
             std::string error;
             g.FindLand(TAMRIEL, static_cast<int>(n % 64) - 32, static_cast<int>(n / 64 % 64) - 32, number, error);
             Read(g, number, land, error);
             return land.heights.size();
         }},
    };
    for (const Question& question : questions)
    {
        // Each thread asks the same, and all have to add up to the same.
        std::vector<std::uint64_t> sums(static_cast<std::size_t>(threads));
        const Clock::time_point begin = Clock::now();
        std::vector<std::thread> asking;
        for (std::uint64_t& sum : sums)
            asking.emplace_back(
                [&]
                {
                    std::mt19937 chance(7);
                    std::uint64_t all = 0;
                    for (int i = 0; i < question.times; ++i)
                        all += question.ask(game, ids, chance());
                    sum = all;
                });
        for (std::thread& thread : asking)
            thread.join();
        const double took = Since(begin);
        for (const std::uint64_t sum : sums)
            if (sum != sums[0])
                return Wrong("threads got different answers");
        std::printf("%-28s %8.2f us, with %d threads at once\n", question.name, 1000 * took / question.times, threads);
    }
    return 0;
}
// How it is and what is in it, for every thing of the game.
bool SameEverywhere(const state::State& a, const state::State& b, const std::vector<records::Id>& things)
{
    std::size_t different = 0;
    for (const records::Id id : things)
        if (const std::string its = anybody::All(a, id); its != anybody::All(b, id) && ++different <= 5)
            std::fprintf(stderr, "%s\nis now\n%s\n", its.c_str(), anybody::All(b, id).c_str());
    return different == 0;
}

// Field by field, so that it does not lean on what FromRecords.h makes of it.
bool SaysTheSame(const records::Thing& a, const state::Thing& b)
{
    const bool lock = a.lock.has_value() == b.lock.has_value() &&
                      (!a.lock || (a.lock->level == b.lock->level && a.lock->key == b.lock->key &&
                                   a.lock->leveled == b.lock->leveled));
    return a.id == b.id && a.base == b.base && static_cast<int>(a.what) == static_cast<int>(b.what) &&
           a.place == b.place && a.turn == b.turn && a.size == b.size && a.off == b.off && a.follows == b.follows &&
           a.against == b.against && lock && a.owner == b.owner.who && a.ownerGlobal == b.owner.global &&
           a.ownerRank == b.owner.rank && a.count == b.count && a.open == b.open &&
           b.always == ((a.flags & records::FORM_ALWAYS) != 0) &&
           b.startsOff == ((a.flags & records::FORM_STARTS_OFF) != 0) && b.leadsTo == (a.exit ? a.exit->door : 0);
}

// Every thing in its room, and alone, while nothing is known of it: as its record says.
bool FreshIsTheRecord(const records::Records& game, const state::State& fresh, std::vector<records::Id>& things,
                      std::vector<records::Id>& holders, std::vector<records::Id>& kinds)
{
    using namespace records;
    std::string error;
    std::size_t different = 0, shared = 0, holding = 0;
    const auto wrong = [&](Id id, const std::string& a, const std::string& b)
    {
        if (++different <= 5)
            std::fprintf(stderr, "%08X\n%s\n%s\n%s\n", id, error.c_str(), a.c_str(), b.c_str());
    };
    std::vector<state::Now> all;
    std::vector<state::Held> held;
    for (const RoomPlace& place : game.Rooms())
    {
        Room room;
        if (!game.ReadRoom(place.id, room, error) || !fresh.InRoom(place.id, all, error))
            return Wrong(error) == 0;
        // Of what is always there in a world it has what stands on no land.
        const auto elsewhere = [&](const Thing& one) { return game.RoomOf(one.id)->id != place.id; };
        if (place.keeper)
            room.things.erase(std::remove_if(room.things.begin(), room.things.end(), elsewhere), room.things.end());
        if (all.size() != room.things.size())
            wrong(place.id, "another number of things", "");
        for (std::size_t i = 0; i < std::min(all.size(), room.things.size()); ++i)
        {
            const Thing& thing = room.things[i];
            things.push_back(thing.id);
            Thing its = thing;
            // A door has the lock and the owner of its other side when it has none.
            Thing other;
            if (thing.exit && game.ReadThing(thing.exit->door, other, error) && other.exit &&
                other.exit->door == thing.id && other.id != thing.id)
            {
                shared += (!thing.lock && other.lock) || (thing.owner == 0 && other.owner != 0);
                if (!thing.lock)
                    its.lock = other.lock;
                if (thing.owner == 0)
                {
                    its.owner = other.owner;
                    its.ownerGlobal = other.ownerGlobal;
                    its.ownerRank = other.ownerRank;
                }
            }
            state::Now start, alone; // Nothing but the thing, its room and whether it is locked.
            start.thing = all[i].thing;
            start.room = place.id;
            start.locked = its.lock.has_value();
            const std::string said = anybody::Said(all[i]);
            if (!SaysTheSame(its, all[i].thing) || said != anybody::Said(start))
                wrong(thing.id, "is not as its record", said);
            if (!fresh.Ask(thing.id, alone, error) || said != anybody::Said(alone))
                wrong(thing.id, said, anybody::Said(alone));
            const auto base = game.Find(thing.base);
            if (!base ||
                (base->kind != Letters("CONT") && base->kind != Letters("NPC_") && base->kind != Letters("CREA")))
                continue;
            Contents contents;
            if (!Read(game, thing.base, contents, error) || !fresh.Inside(thing.id, held, error))
            {
                wrong(thing.id, "cannot be opened", "");
                continue;
            }
            holders.push_back(thing.id);
            std::map<Id, std::int64_t> counts;
            for (const Contents::Line& line : contents.lines)
                if (const auto what = game.Find(line.what); what && what->kind != Letters("LVLI"))
                    counts[line.what] += line.count;
            holding += counts.size();
            for (const state::Held& one : held)
            {
                if (counts[one.what] != one.count || one.ordinary != one.count || !one.piles.empty())
                    wrong(thing.id, "has another number of", std::to_string(one.what));
                counts.erase(one.what);
            }
            for (const auto& [what, count] : counts)
                if (count != 0)
                    wrong(thing.id, "has lost a kind", "");
        }
    }
    for (const Kind kind : {Letters("MISC"), Letters("WEAP"), Letters("ARMO"), Letters("CLOT"), Letters("INGR"),
                            Letters("ALCH"), Letters("BOOK"), Letters("AMMO"), Letters("KEYM"), Letters("LIGH")})
        for (const Id id : game.OfKind(kind))
            kinds.push_back(id);
    std::printf(
        "%zu things in %zu rooms, %zu chests, persons and creatures with %zu kinds in them: %zu differ. %zu doors "
        "have a lock or an owner from their other side\n",
        things.size(), game.Rooms().size(), holders.size(), holding, different, shared);
    return different == 0;
}

int TryState(const char* path, const char* plugins, std::size_t many, std::uint32_t seed)
{
    using namespace records;
    Game game, other;
    if (!game.Open(path, plugins) || !other.Open(path, plugins, true))
        return 1;
    std::string error;
    std::vector<Id> things, holders, kinds, rooms;
    const fromrecords::Start start(*game.records), turned(*other.records);
    const state::Rules rules = fromrecords::RulesOf(*game.records);
    const state::State fresh(start, rules);
    if (!FreshIsTheRecord(*game.records, fresh, things, holders, kinds) || things.empty() || holders.empty())
        return 1;
    for (const RoomPlace& place : game.records->Rooms())
        rooms.push_back(place.id);

    // What the state costs in time: all rooms from the records, and from a state.
    std::vector<state::Now> all;
    Room room;
    const auto everyRoom = [&](const char* name, const auto& read)
    {
        const Clock::time_point begin = Clock::now();
        for (const Id id : rooms)
            if (!read(id))
                Wrong(error);
        std::printf("  all rooms %-26s %6.0f ms\n", name, Since(begin));
    };
    everyRoom("from the records", [&](Id id) { return game.records->ReadRoom(id, room, error); });
    everyRoom("with nothing changed", [&](Id id) { return fresh.InRoom(id, all, error); });

    const double before = Memory(true);
    state::State changed(start, rules);
    const double nothing = Memory(true);
    {
        anybody::Anybody who(things, holders, kinds, rooms, seed);
        const Clock::time_point begin = Clock::now();
        std::size_t times = 0;
        for (; changed.Known() < many; ++times)
            who.Does(changed);
        std::printf("%zu acts at random took %.0f ms: %zu things changed\n", times, Since(begin), changed.Known());
        things.insert(things.end(), who.things.begin() + static_cast<std::ptrdiff_t>(things.size()), who.things.end());
        things.push_back(state::PLAYER);
    }
    everyRoom("with these", [&](Id id) { return changed.InRoom(id, all, error); });

    common::Bytes bytes;
    Clock::time_point begin = Clock::now();
    changed.Save(bytes);
    const double saving = Since(begin);
    state::Files files;
    const double loaded = Memory(true);
    state::State same(start, rules);
    begin = Clock::now();
    if (!same.Load(bytes.data(), bytes.size(), files, error))
        return Wrong(error);
    const double loading = Since(begin);
    std::printf(
        "saved in %.1f ms, loaded in %.1f ms, %zu bytes; in memory %.2f MB, and %.2f MB when nothing is changed\n",
        saving, loading, bytes.size(), Memory(true) - loaded, nothing - before);
    if (!SameEverywhere(changed, same, things))
        return Wrong("a state that was saved and loaded is another one");

    // Another order of the plug-ins, and back.
    std::printf("the other order:");
    for (const FileOn& file : other.records->Files())
        std::printf(" %s", file.name.c_str());
    std::printf("\n");
    state::State there(turned, rules), back(start, rules);
    common::Bytes again, once;
    if (!there.Load(bytes.data(), bytes.size(), files, error))
        return Wrong(error);
    there.Save(again);
    if (again != bytes || !files.missing.empty() || !files.added.empty())
        return Wrong("the save is another one with another order of files");
    if (!back.Load(again.data(), again.size(), files, error))
        return Wrong(error);
    back.Save(once);
    if (once != bytes || !SameEverywhere(changed, back, things))
        return Wrong("a state that went through another order of files is another one");
    std::printf("the same to the last bit, for %zu things: %zu known, %zu of files that are not on\n", things.size(),
                back.Known(), back.Waiting());
    return 0;
}
} // namespace

int main(int argc, char** argv)
{
    const char* plugins = nullptr;
    if (argc > 3 && std::strcmp(argv[1], "--plugins") == 0)
    {
        plugins = argv[2];
        argc -= 2;
        argv += 2;
    }
    const std::string what = argc > 2 ? argv[1] : "";
    if (what == "archive")
        return TryArchive(argv[2], argc > 3 ? std::atoi(argv[3]) : 1);
    if (what == "files")
        return ListFiles(argv[2]);
    if (what == "records")
        return TryRecords(argc, argv, plugins);
    if (what == "state")
        return TryState(argv[2], plugins, argc > 3 ? static_cast<std::size_t>(std::max(0, std::atoi(argv[3]))) : 10000,
                        argc > 4 ? static_cast<std::uint32_t>(std::atoi(argv[4])) : 1);
    if (what == "things" || what == "forms" || what == "kinds" || what == "ask")
    {
        Game game;
        if (!game.Open(argv[2], plugins))
            return 1;
        return what == "things"  ? ListThings(*game.records)
               : what == "forms" ? ListForms(*game.records, argc > 3)
               : what == "kinds" ? ReadKinds(*game.records)
                                 : Ask(*game.records, argc > 3 ? std::max(1, std::atoi(argv[3])) : 1);
    }
    std::printf("game_files archive FILE [THREADS] | files FILE | records GAME [ROOM [ARCHIVE...]] | things GAME | "
                "forms GAME [all] | kinds GAME | ask GAME [THREADS] | state GAME [CHANGED [SEED]]\n");
    return 2;
}
