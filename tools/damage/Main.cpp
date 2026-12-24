// Tries what the readers of the parts do with files that are damaged. Read README.md beside this file.
#include "../../faces/tests/CountMemory.h"
#include "Reader.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <memory>
#include <thread>

#if defined(__SANITIZE_ADDRESS__)
#define SEPTIM_DAMAGE_ASAN
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define SEPTIM_DAMAGE_ASAN
#endif
#endif
#ifdef SEPTIM_DAMAGE_ASAN
#include <sanitizer/common_interface_defs.h>
#endif

using namespace damage;

namespace
{
using Clock = std::chrono::steady_clock;

const Reader* const READERS[] = {
    &MODELS, &PICTURES, &FACES, &ANIMATION, &TREES,
#ifdef SEPTIM_DAMAGE_MOVIE
    &MOVIE,
#endif
};

struct Wish
{
    std::uint64_t start = 1, first = 0, tries = 2000;
    double seconds = 0; // More than 0: so long for each reader, however many tries that is.
    double most = 30;   // Seconds for one try.
    const char* keep = nullptr;
    std::vector<const Reader*> readers;
    std::vector<const char*> files; // Instead of those of the reader.
};

// How to do the present try again, for when the program does not live to tell. It is written before the try begins.
char present[4000] = "before the first try";
std::atomic<long long> began{-1}; // In milliseconds, or -1 between two tries.

// Memory for everything that is done with one file after reading, in bytes, also what was given back in between.
constexpr std::size_t MOST_LATER = std::size_t{1} << 30;

long long Now()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

void SayPresent()
{
    std::fprintf(stderr, "\nIt went wrong in: %s\n", present);
    std::fflush(stderr);
}
void OnSignal(int signal)
{
    SayPresent();
    std::signal(signal, SIG_DFL);
    std::raise(signal);
}

void Watch(double most)
{
    for (;;)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        const long long since = began;
        if (since >= 0 && static_cast<double>(Now() - since) > most * 1000)
        {
            std::fprintf(stderr, "\nNo answer after %g seconds.", most);
            SayPresent();
            std::_Exit(3);
        }
    }
}

struct Count
{
    std::uint64_t tries = 0, read = 0, wrong = 0;
    long long slowest = 0;
    std::uint64_t slowestTry = 0;
    double mostMemory = 0; // As a part of what is allowed.
    std::uint64_t mostMemoryTry = 0;
};

void Try(const Reader& reader, const std::vector<Good>& files, std::uint64_t number, const Wish& wish, Count& count)
{
    // Each try has its own numbers, so that it can be done again without those before it.
    Chance chance(wish.start * 0x100000001B3u ^ number * 0xD6E8FEB86659FD93u);
    // First each file as it is.
    const bool whole = number < files.size();
    const std::size_t which = whole ? static_cast<std::size_t>(number) : chance.Below(files.size());
    std::string what = files[which].name + ", as it is";
    const Bytes bytes = whole ? files[which].bytes : Damaged(files, which, chance, what);
    std::snprintf(present, sizeof present, "damaged --start %llu --only %llu %s\n  (%s)",
                  static_cast<unsigned long long>(wish.start), static_cast<unsigned long long>(number), reader.name,
                  what.c_str());
    if (wish.keep)
        std::ofstream(wish.keep, std::ios::binary)
            .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));

    // Memory of exactly the right size, so that one byte too far is seen.
    std::unique_ptr<std::uint8_t[]> exact;
    if (!bytes.empty())
    {
        exact.reset(new std::uint8_t[bytes.size()]);
        std::memcpy(exact.get(), bytes.data(), bytes.size());
    }
    Answer answer;
    answer.least = reader.least;
    answer.times = reader.times;
    answer.size = bytes.size();
    const long long begin = Now();
    began = begin;
    answer.Begin();
    reader.read(files[which].name, exact.get(), bytes.size(), chance, answer);
    began = -1;
    const std::size_t later = MemoryAsked().bytes;
    if (later > MOST_LATER)
        answer.Wrong("using it asked for " + std::to_string(later) + " bytes of memory");
    const long long took = Now() - begin;

    if (whole && !answer.read)
        answer.Wrong("a good file is refused");
    if (!answer.wrong.empty())
    {
        std::printf("WRONG: %s\n  in %s\n", answer.wrong.c_str(), present);
        if (!answer.reason.empty())
            std::printf("  it said: %s\n", answer.reason.c_str());
        ++count.wrong;
    }
    if (wish.tries == 1)
        std::printf("%s\n  %s%s\n", present, answer.read ? "it was read" : "refused: ", answer.reason.c_str());
    ++count.tries;
    count.read += answer.read;
    if (took > count.slowest)
    {
        count.slowest = took;
        count.slowestTry = number;
    }
    const double memory =
        static_cast<double>(answer.memory) /
        (static_cast<double>(answer.least) + static_cast<double>(answer.times) * static_cast<double>(answer.size));
    if (memory > count.mostMemory)
    {
        count.mostMemory = memory;
        count.mostMemoryTry = number;
    }
}

bool Run(const Reader& reader, const Wish& wish)
{
    std::vector<Good> files;
    if (wish.files.empty())
        files = reader.files();
    for (const char* name : wish.files)
    {
        std::ifstream in(name, std::ios::binary);
        files.push_back({name, Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>())});
    }
    for (const Good& file : files)
    {
        if (file.bytes.empty())
        {
            std::printf("%s: there is nothing in %s\n", reader.name, file.name.c_str());
            return false;
        }
    }
    if (files.empty())
    {
        std::printf("%s: no files to begin with\n", reader.name);
        return false;
    }

    Count count;
    const Clock::time_point begin = Clock::now();
    const auto passed = [&] { return std::chrono::duration<double>(Clock::now() - begin).count(); };
    const auto goesOn = [&] { return wish.seconds > 0 ? passed() < wish.seconds : count.tries < wish.tries; };
    while (goesOn() && count.wrong < 20)
        Try(reader, files, wish.first + count.tries, wish, count);
    std::printf("%-9s %llu tries on %zu files in %.1f s: %llu read, %llu refused, %llu wrong. Slowest: %.2f s, number "
                "%llu. Most memory: %.0f%% of what is allowed, number %llu.\n",
                reader.name, static_cast<unsigned long long>(count.tries), files.size(), passed(),
                static_cast<unsigned long long>(count.read), static_cast<unsigned long long>(count.tries - count.read),
                static_cast<unsigned long long>(count.wrong), static_cast<double>(count.slowest) / 1000,
                static_cast<unsigned long long>(count.slowestTry), count.mostMemory * 100,
                static_cast<unsigned long long>(count.mostMemoryTry));
    std::fflush(stdout);
    return count.wrong == 0;
}

int Usage()
{
    std::printf("damaged [--start N] [--first N] [--tries N | --seconds S] [--most S] [--only N] [--keep FILE]\n"
                "        [--file FILE]... [READER]...\nReaders:");
    for (const Reader* reader : READERS)
        std::printf(" %s", reader->name);
    std::printf("\nREADME.md in tools/damage says what it all means.\n");
    return 2;
}

int Go(int count, char** arguments)
{
    Wish wish;
    for (int i = 1; i < count; ++i)
    {
        const std::string a = arguments[i];
        if (a.rfind("--", 0) != 0)
        {
            const std::size_t before = wish.readers.size();
            for (const Reader* reader : READERS)
                if (a == reader->name)
                    wish.readers.push_back(reader);
            if (wish.readers.size() == before)
                return Usage();
            continue;
        }
        if (++i == count)
            return Usage();
        const char* value = arguments[i];
        const std::uint64_t number = std::strtoull(value, nullptr, 10);
        if (a == "--start")
            wish.start = number;
        else if (a == "--first")
            wish.first = number;
        else if (a == "--tries")
            wish.tries = number;
        else if (a == "--only")
        {
            wish.first = number;
            wish.tries = 1;
        }
        else if (a == "--seconds")
            wish.seconds = std::strtod(value, nullptr);
        else if (a == "--most")
            wish.most = std::strtod(value, nullptr);
        else if (a == "--keep")
            wish.keep = value;
        else if (a == "--file")
            wish.files.push_back(value);
        else
            return Usage();
    }
    if (wish.readers.empty())
        wish.readers.assign(std::begin(READERS), std::end(READERS));
    if (!wish.files.empty() && wish.readers.size() != 1)
        return Usage();

    std::signal(SIGABRT, OnSignal);
#ifdef SEPTIM_DAMAGE_ASAN
    __sanitizer_set_death_callback(SayPresent);
#else
    std::signal(SIGSEGV, OnSignal);
    std::signal(SIGFPE, OnSignal);
    std::signal(SIGILL, OnSignal);
#endif
    std::thread(Watch, wish.most).detach();
    bool good = true;
    for (const Reader* reader : wish.readers)
        good = Run(*reader, wish) && good;
    std::fflush(stdout);
    return good ? 0 : 1;
}
} // namespace

void Answer::Wrong(const std::string& what)
{
    if (wrong.find(what) == std::string::npos)
        wrong += (wrong.empty() ? "" : ", ") + what;
}

void Answer::Begin() { MemoryAsked(); }

void Answer::Said(bool yes, const std::string& said)
{
    memory = MemoryAsked().bytes;
    read = yes;
    reason = said;
    if (!yes && said.empty())
        Wrong("refused without a reason");
    if (yes && !said.empty())
        Wrong("read, and still a reason");
    if (memory > least + times * size)
        Wrong("it asked for " + std::to_string(memory) + " bytes of memory for a file of " + std::to_string(size));
}

int main(int count, char** arguments)
{
    try
    {
        return Go(count, arguments);
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        SayPresent();
        return 1;
    }
}
