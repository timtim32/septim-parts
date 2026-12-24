#include "Check.h"
#include "TempFolder.h"
#include "septim/core/Files.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winioctl.h>
#else
#include <csignal>
#include <sys/resource.h>
#endif

using namespace septim::core;

namespace
{
constexpr std::size_t AHEAD[] = {0, 1, 4, 16, 1000, 64 * 1024};

// These change the file, so they go into CHECK and not into CHECK_EQ.
// Reads n bytes, and gives those that came. "!" when it touched more than it says.
std::string Read(File& file, std::size_t n)
{
    std::string bytes(n + 1, '~');
    const std::size_t got = file.Read(&bytes[0], n);
    if (got > n || bytes.find_first_not_of('~', got) != std::string::npos)
        return "!";
    return bytes.substr(0, got);
}

std::string Letters(std::mt19937& random, std::size_t n)
{
    std::string letters(n, ' ');
    for (char& letter : letters)
        letter = static_cast<char>('a' + random() % 26);
    return letters;
}

std::size_t Write(File& file, const std::string& bytes) { return file.Write(bytes.data(), bytes.size()); }

std::string Line(File& file, std::size_t room, std::size_t& used)
{
    std::vector<char> text(room + 1, '~');
    used = file.Line(text.data(), room);
    return text[room] == '~' ? std::string(text.data()) : "!";
}

// The system refuses every byte of this file from `from` on, until this ends.
class Refuses
{
public:
#ifdef _WIN32
    Refuses(const std::string& name, DWORD from)
        : other(CreateFileW(std::filesystem::u8path(name).c_str(), GENERIC_READ | GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr))
    {
        works = LockFile(other, from, 0, 1 << 30, 0) != 0;
    }
    ~Refuses() { CloseHandle(other); }

    bool works;

private:
    HANDLE other;
#else
    Refuses(const std::string&, rlim_t from) : signalBefore(std::signal(SIGXFSZ, SIG_IGN))
    {
        works = getrlimit(RLIMIT_FSIZE, &before) == 0;
        rlimit now = before;
        now.rlim_cur = from;
        works = works && setrlimit(RLIMIT_FSIZE, &now) == 0;
    }
    ~Refuses()
    {
        setrlimit(RLIMIT_FSIZE, &before);
        std::signal(SIGXFSZ, signalBefore);
    }

    bool works;

private:
    void (*signalBefore)(int);
    rlimit before;
#endif
};
} // namespace

TEST_CASE("a file on disk does what a plain row of bytes does, whatever is read ahead")
{
    const TempFolder folder;
    std::mt19937 random(1);
    for (int round = 0; round < 300; ++round)
    {
        std::string row = round % 10 == 0 ? "" : Letters(random, random() % 3000);
        folder.Put("a", row);
        const OpenTo way = static_cast<OpenTo>(round % 3);
        DiskFile file(folder.Name("a").c_str(), way, AHEAD[random() % 6]);
        REQUIRE(file.Good());
        if (way == OpenTo::Write)
            row.clear();
        std::size_t place = way == OpenTo::Append ? row.size() : 0;
        bool same = true;
        for (int step = 0; step < 100 && same; ++step)
        {
            const std::size_t n = random() % (random() % 4 == 0 ? 2000 : 12);
            const std::uint32_t what = random() % 8;
            if (what < 5 && way == OpenTo::Read)
            {
                const std::string right = place < row.size() ? row.substr(place, n) : "";
                same = Read(file, n) == right;
                place += right.size();
            }
            else if (what < 5)
            {
                const std::string bytes = Letters(random, n);
                same = Write(file, bytes) == n;
                if (n > 0)
                    row.resize(std::max(row.size(), place + n));
                for (std::size_t i = 0; i < n; ++i)
                    row[place + i] = bytes[i];
                place += n;
            }
            else if (what < 7)
            {
                const From from = static_cast<From>(random() % 3);
                const std::size_t base = from == From::Start ? 0 : from == From::Here ? place : row.size();
                const std::size_t to = random() % (row.size() + 20);
                file.Go(static_cast<std::int64_t>(to) - static_cast<std::int64_t>(base), from);
                place = to;
            }
            same = same && file.Good() && file.Size() == row.size() && file.Place() == place;
        }
        CHECK(same);
        CHECK(file.Close());
        CHECK(folder.Content("a") == row);
    }
}

TEST_CASE("before the first byte a file turns bad for good, and what was right before stays right")
{
    const TempFolder folder;
    folder.Put("a", "abcdef");
    for (const std::size_t ahead : AHEAD)
    {
        DiskFile in(folder.Name("a").c_str(), OpenTo::Read, ahead);
        in.Go(100);
        CHECK(in.Good());
        CHECK(Read(in, 3) == "");
        in.Go(-6, From::End);
        CHECK(Read(in, 3) == "abc");
        in.Go(-4, From::Here);
        CHECK(!in.Good());
        in.Go(0);
        CHECK(!in.Good());
        CHECK(Read(in, 3) == "");
        CHECK_EQ(in.Size(), 6u);

        DiskFile out(folder.Name("b").c_str(), OpenTo::Write, ahead);
        CHECK(Write(out, "xyz") == 3u);
        out.Go(std::numeric_limits<std::int64_t>::min(), From::End);
        CHECK(!out.Good());
        CHECK(Write(out, "more") == 0u);
        CHECK(!out.Close());
        CHECK_EQ(folder.Content("b"), "xyz");
    }
    DiskFile distant(folder.Name("a").c_str());
    distant.Go(std::numeric_limits<std::int64_t>::max());
    CHECK(distant.Good());
    CHECK(Read(distant, 3) == "");
    distant.Go(1, From::Here);
    CHECK(!distant.Good());
}

TEST_CASE("a step from here is right while bytes wait to be written")
{
    const TempFolder folder;
    for (const std::size_t ahead : AHEAD)
    {
        DiskFile file(folder.Name("a").c_str(), OpenTo::Write, ahead);
        CHECK(Write(file, "abcdef") == 6u);
        file.Go(-2, From::Here);
        CHECK(Write(file, "XY") == 2u);
        file.Go(2, From::End);
        CHECK(Write(file, "Z") == 1u);
        CHECK(file.Close());
        CHECK(folder.Content("a") == std::string("abcdXY\0\0Z", 9));
    }
}

TEST_CASE("a file that is not there, a folder and a name of nothing are bad")
{
    const TempFolder folder;
    std::filesystem::create_directory(folder.path / "folder");
    const std::string missing = folder.Name("not/there"), inside = folder.Name("folder");
    for (const OpenTo way : {OpenTo::Read, OpenTo::Write, OpenTo::Append})
        for (const char* const name : {missing.c_str(), inside.c_str(), "", static_cast<const char*>(nullptr)})
        {
            DiskFile file(name, way);
            CHECK(!file.Good());
            CHECK(Read(file, 4) == "");
            CHECK(Write(file, "abc") == 0u);
            CHECK_EQ(file.Size(), 0u);
            char bytes[4];
            CHECK_EQ(file.ReadAt(0, bytes, 4), 0u);
            file.Go(0);
            CHECK(!file.ToDisk());
            CHECK(!file.Close());
            CHECK(!CanOpen(name, way));
            CHECK(Opener().Open(name, way) == nullptr);
        }
    CHECK(!DiskFile(folder.Name("gone").c_str()).Good());
    CHECK(!folder.Has("gone"));
}

TEST_CASE("asking whether a name can be opened changes nothing")
{
    const TempFolder folder;
    folder.Put("there", "abc");
    CHECK(CanOpen(folder.Name("there").c_str()));
    CHECK(!CanOpen(folder.Name("gone").c_str()));
    for (const OpenTo way : {OpenTo::Write, OpenTo::Append})
    {
        CHECK(CanOpen(folder.Name("there").c_str(), way));
        CHECK(CanOpen(folder.Name("gone").c_str(), way));
        CHECK(!CanOpen((folder.Name("gone") + "/").c_str(), way));
    }
    CHECK_EQ(folder.Content("there"), "abc");
    CHECK(!folder.Has("gone"));

    std::filesystem::permissions(folder.path / "there", std::filesystem::perms::owner_read);
    // Whoever runs this as the boss of the machine may write all the same.
    CHECK_EQ(CanOpen(folder.Name("there").c_str(), OpenTo::Append),
             DiskFile(folder.Name("there").c_str(), OpenTo::Append).Good());
    std::filesystem::permissions(folder.path / "there", std::filesystem::perms::owner_all);
}

TEST_CASE("letters outside ASCII in a name")
{
    const TempFolder folder;
    // "Pâté", Cyrillic, Japanese, and a letter that takes two places in the names of Windows.
    const char* const name = u8"P\u00e2t\u00e9 \u043c\u0435\u0447 \u5263 \U0001F5E1.txt";
    CHECK(CanOpen(folder.Name(name).c_str(), OpenTo::Write));
    DiskFile out(folder.Name(name).c_str(), OpenTo::Write);
    CHECK(Write(out, "abc") == 3u);
    CHECK(out.Close());
    CHECK(folder.Has(name));
    CHECK_EQ(folder.Content(name), "abc");
    DiskFile in(folder.Name(name).c_str());
    CHECK(Read(in, 9) == "abc");
}

TEST_CASE("opening to write empties a file at once, and others may move an open file")
{
    const TempFolder folder;
    folder.Put("a", "abc");
    DiskFile out(folder.Name("a").c_str(), OpenTo::Write);
    CHECK_EQ(std::filesystem::file_size(folder.path / "a"), 0u);
    CHECK(Write(out, "new") == 3u);
    CHECK_EQ(out.Size(), 3u);
    CHECK(Read(out, 3) == "");
    CHECK(out.Good());
    std::error_code error;
    std::filesystem::rename(folder.path / "a", folder.path / "b", error);
    CHECK(!error);
    CHECK(out.ToDisk());
    CHECK_EQ(folder.Content("b"), "new");
    CHECK(out.Close());
    CHECK(!out.Close());

    DiskFile in(folder.Name("b").c_str());
    CHECK(Write(in, "no") == 0u);
    CHECK(in.Good());
    CHECK(Read(in, 9) == "new");
}

TEST_CASE("a write that the disk refuses makes a file bad, and closing tells it")
{
    const TempFolder folder;
    const std::string much(200, 'a');
    {
        const Refuses refuses(folder.Name("a"), 100);
        REQUIRE(refuses.works);
        DiskFile straight(folder.Name("a").c_str(), OpenTo::Append, 0);
        CHECK(Write(straight, much) < 200);
        CHECK(!straight.Good());
        CHECK(Write(straight, "b") == 0u);
        CHECK(!straight.ToDisk());
        CHECK(!straight.Close());

        // Here the bytes wait, so only the end can tell.
        DiskFile waits(folder.Name("a").c_str(), OpenTo::Append);
        CHECK(Write(waits, much) == 200u);
        CHECK(waits.Good());
        CHECK(!waits.Close());

        DiskFile again(folder.Name("a").c_str(), OpenTo::Append);
        CHECK(Write(again, much) == 200u);
        CHECK(!again.ToDisk());
        CHECK(!again.Good());
    }
    DiskFile after(folder.Name("a").c_str(), OpenTo::Append);
    CHECK(Write(after, much) == 200u);
    CHECK(after.Close());
}

#ifndef __APPLE__
TEST_CASE("a read that the system refuses makes a file bad")
{
#ifdef _WIN32
    const TempFolder folder;
    folder.Put("a", std::string(200, 'a'));
    const Refuses refuses(folder.Name("a"), 0);
    REQUIRE(refuses.works);
    DiskFile file(folder.Name("a").c_str());
#else
    DiskFile file("/proc/self/mem"); // At place 0 there is no memory.
#endif
    REQUIRE(file.Good());
    char bytes[4];
    CHECK_EQ(file.ReadAt(0, bytes, 4), 0u);
    CHECK(file.Good());
    CHECK(Read(file, 4) == "");
    CHECK(!file.Good());
}
#endif

TEST_CASE("a file that turned bad is closed all the same")
{
    const TempFolder folder;
    folder.Put("a", "abc");
    // More than a program may have open at once.
    int good = 0;
    for (int i = 0; i < 5000; ++i)
    {
        DiskFile file(folder.Name("a").c_str());
        good += file.Good();
        file.Go(-1);
        good -= file.Good();
    }
    CHECK_EQ(good, 5000);
}

TEST_CASE("places beyond 4 GB")
{
    const TempFolder folder;
    const std::string name = folder.Name("large");
    folder.Put("large", "start");
#ifdef _WIN32
    // Without this Windows would write all the zeros.
    const HANDLE sparse = CreateFileW(std::filesystem::u8path(name).c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD none = 0;
    REQUIRE(DeviceIoControl(sparse, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &none, nullptr) != 0);
    CloseHandle(sparse);
#endif
    constexpr std::int64_t FAR_AWAY = 5000000000;
    DiskFile out(name.c_str(), OpenTo::Append);
    out.Go(FAR_AWAY);
    CHECK(Write(out, "the end") == 7u);
    CHECK_EQ(out.Size(), static_cast<std::uint64_t>(FAR_AWAY + 7));
    CHECK(out.Close());

    DiskFile in(name.c_str());
    CHECK_EQ(in.Size(), static_cast<std::uint64_t>(FAR_AWAY + 7));
    in.Go(-3, From::End);
    CHECK(Read(in, 9) == "end");
    in.Go(-9, From::End);
    CHECK(Read(in, 5) == std::string("\0\0the", 5));
    CHECK_EQ(in.Place(), static_cast<std::uint64_t>(FAR_AWAY + 3));
    in.Go(0);
    CHECK(Read(in, 5) == "start");
    char bytes[3];
    CHECK_EQ(in.ReadAt(static_cast<std::uint64_t>(FAR_AWAY), bytes, 3), 3u);
    CHECK_EQ(std::string(bytes, 3), "the");
}

TEST_CASE("several threads read at places of one file, while its owner reads on")
{
    const TempFolder folder;
    std::mt19937 random(2);
    const std::string row = Letters(random, 300000);
    folder.Put("a", row);
    DiskFile file(folder.Name("a").c_str(), OpenTo::Read, 1000);
    std::atomic<int> wrong{0};
    std::vector<std::thread> threads;
    for (unsigned seed = 0; seed < 4; ++seed)
        threads.emplace_back(
            [&, seed]
            {
                std::mt19937 own(seed);
                std::string bytes;
                for (int i = 0; i < 3000; ++i)
                {
                    const std::size_t place = own() % (row.size() + 100), n = own() % 3000;
                    const std::string right = place < row.size() ? row.substr(place, n) : "";
                    bytes.assign(n, '~');
                    const std::size_t got = file.ReadAt(place, &bytes[0], n);
                    wrong += got != right.size() || bytes.compare(0, got, right) != 0;
                }
            });
    std::string all;
    for (std::string part = Read(file, 77); !part.empty(); part = Read(file, 77))
        all += part;
    for (std::thread& thread : threads)
        thread.join();
    CHECK_EQ(wrong.load(), 0);
    CHECK(all == row);
    char byte;
    CHECK_EQ(file.ReadAt(row.size(), &byte, 1), 0u);
    CHECK_EQ(file.ReadAt(std::numeric_limits<std::uint64_t>::max(), &byte, 1), 0u);
    CHECK(file.Good());
}

TEST_CASE("threads with files of their own")
{
    const TempFolder folder;
    std::vector<std::thread> threads;
    const char* const names[] = {"0", "1", "2", "3"};
    for (int i = 0; i < 4; ++i)
        threads.emplace_back(
            [&, i]
            {
                DiskFile file(folder.Name(names[i]).c_str(), OpenTo::Write, 100);
                for (int n = 0; n < 2000; ++n)
                    file.PutText(names[i]);
            });
    for (std::thread& thread : threads)
        thread.join();
    for (const char* const name : names)
        CHECK(folder.Content(name) == std::string(2000, name[0]));
}

TEST_CASE("lines, of a file on disk and of one in memory")
{
    const std::string text = "one\r\ntwo\n\nt\rhr\r\ree\n12345\nlast";
    const TempFolder folder;
    folder.Put("a", text);
    DiskFile disk(folder.Name("a").c_str(), OpenTo::Read, 4);
    MemoryFile memory(text.data(), text.size());
    for (File* const file : {static_cast<File*>(&disk), static_cast<File*>(&memory)})
    {
        std::size_t used = 9;
        CHECK(Line(*file, 1, used) == "");
        CHECK_EQ(used, 0u);
        const struct
        {
            const char* text;
            std::size_t used;
        } right[] = {{"one", 5},   {"two", 4}, {"", 1},     {"three", 5 + 3}, {"", 1},
                     {"12345", 5}, {"", 1},    {"last", 4}, {"", 0},          {"", 0}};
        for (const auto& line : right)
        {
            CHECK(Line(*file, 6, used) == line.text);
            CHECK_EQ(used, line.used);
        }
        CHECK(file->Good());
    }
}

TEST_CASE("a file in memory writes at the end and reads on from where it was")
{
    std::mt19937 random(3);
    for (int round = 0; round < 50; ++round)
    {
        MemoryFile file;
        std::string row;
        std::size_t place = 0;
        bool same = true;
        for (int step = 0; step < 200; ++step)
        {
            const std::size_t n = random() % (random() % 10 == 0 ? 3000 : 20);
            if (random() % 2 == 0)
            {
                const std::string bytes = Letters(random, n);
                same = same && Write(file, bytes) == n;
                row += bytes;
            }
            else
            {
                const std::string right = row.substr(place, n);
                same = same && Read(file, n) == right;
                place += right.size();
            }
            same = same && file.Good() && file.Size() == row.size();
        }
        CHECK(same);
        CHECK(row.empty() || std::memcmp(file.Bytes(), row.data(), row.size()) == 0);
    }
}

TEST_CASE("the block of a file in memory goes to the caller")
{
    MemoryFile file;
    CHECK(file.Take() == nullptr);
    CHECK(file.PutText("abc") == 3u);
    CHECK(Read(file, 2) == "ab");
    // Its own bytes, while it has to find more room.
    for (int i = 0; i < 10; ++i)
        CHECK(file.Write(file.Bytes(), static_cast<std::size_t>(file.Size())) == (std::size_t(3) << i));
    const std::size_t size = static_cast<std::size_t>(file.Size());
    CHECK_EQ(size, 3u << 10);
    const std::unique_ptr<unsigned char[]> block = file.Take();
    REQUIRE(block != nullptr);
    CHECK_EQ(std::string(reinterpret_cast<const char*>(block.get()) + size - 6, 6), "abcabc");
    CHECK_EQ(file.Size(), 0u);
    CHECK(Read(file, 2) == "");
    CHECK(file.PutText("new") == 3u);
    CHECK(Read(file, 9) == "new");
}

TEST_CASE("a file over bytes of the caller only reads them")
{
    const std::string row = "abcdef";
    MemoryFile file(row.data(), row.size());
    CHECK(Write(file, "xyz") == 0u);
    CHECK(Read(file, 4) == "abcd");
    CHECK(file.Take() == nullptr);
    CHECK(Read(file, 4) == "ef");
    CHECK(Read(file, 4) == "");
    CHECK_EQ(file.Size(), 6u);
    CHECK(file.Good());
}

TEST_CASE("a game may open files in a way of its own")
{
    const TempFolder folder;
    folder.Put("a", "on disk");
    const Opener plain;
    CHECK(plain.Can(folder.Name("a").c_str()));
    const std::unique_ptr<File> file = plain.Open(folder.Name("a").c_str());
    REQUIRE(file != nullptr);
    CHECK(Read(*file, 99) == "on disk");

    std::string archive = "in an archive";
    Opener own;
    own.own = &archive;
    own.can = [](void*, const char* name, OpenTo to) { return to == OpenTo::Read && std::strcmp(name, "b") == 0; };
    own.open = [](void* bytes, const char*, OpenTo, std::size_t)
    {
        const std::string& from = *static_cast<std::string*>(bytes);
        return std::unique_ptr<File>(new MemoryFile(from.data(), from.size()));
    };
    CHECK(own.Can("b"));
    CHECK(!own.Can("a"));
    CHECK(Read(*own.Open("b"), 99) == "in an archive");
}
