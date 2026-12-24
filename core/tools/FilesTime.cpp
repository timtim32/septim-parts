// files_time: how long small steps take in a file of 32 MB of its own, beside the same with the C library.
#include "../tests/TempFolder.h"
#include "septim/core/Files.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

using namespace septim::core;

namespace
{
constexpr std::size_t SIZE = 32u << 20;
constexpr std::size_t AHEAD = 64 * 1024;

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// The best of five. `work` gives how many steps it did.
template <class Work> void Time(const char* what, Work work)
{
    double best = 1e9;
    for (int i = 0; i < 5; ++i)
    {
        const double begin = Now();
        const std::size_t steps = work();
        best = std::min(best, (Now() - begin) / static_cast<double>(steps));
    }
    std::printf("%-52s %9.1f ns\n", what, best * 1e9);
}

std::FILE* OpenC(const std::string& name, const char* way)
{
#ifdef _MSC_VER
    std::FILE* file = nullptr;
    fopen_s(&file, name.c_str(), way);
#else
    std::FILE* const file = std::fopen(name.c_str(), way);
#endif
    if (file != nullptr)
        std::setvbuf(file, nullptr, _IOFBF, AHEAD);
    return file;
}
} // namespace

int main()
{
    const TempFolder folder;
    std::string text;
    while (text.size() < SIZE)
        text += "a line of a list, some forty letters long\r\n";
    text.resize(SIZE);
    folder.Put("a", text);
    const std::string from = folder.Name("a"), to = folder.Name("b");
    std::vector<char> bytes(SIZE);

    Time("read 4 bytes",
         [&]
         {
             DiskFile file(from.c_str());
             std::size_t steps = 0;
             while (file.Read(bytes.data(), 4) == 4)
                 ++steps;
             return steps;
         });
    Time("  with the C library",
         [&]
         {
             std::FILE* const file = OpenC(from, "rb");
             std::size_t steps = 0;
             while (std::fread(bytes.data(), 1, 4, file) == 4)
                 ++steps;
             std::fclose(file);
             return steps;
         });
    Time("write 4 bytes",
         [&]
         {
             DiskFile file(to.c_str(), OpenTo::Write);
             for (std::size_t i = 0; i < SIZE / 4; ++i)
                 file.Write(text.data() + i * 4, 4);
             return SIZE / 4;
         });
    Time("  with the C library",
         [&]
         {
             std::FILE* const file = OpenC(to, "wb");
             for (std::size_t i = 0; i < SIZE / 4; ++i)
                 std::fwrite(text.data() + i * 4, 1, 4, file);
             std::fclose(file);
             return SIZE / 4;
         });
    Time("a line of 43 bytes",
         [&]
         {
             DiskFile file(from.c_str());
             std::size_t steps = 0;
             while (file.Line(bytes.data(), 256) > 0)
                 ++steps;
             return steps;
         });
    Time("open, read all 32 MB at once, close",
         [&]
         {
             DiskFile file(from.c_str());
             return file.Read(bytes.data(), SIZE) == SIZE ? 1 : 0;
         });
    Time("  with the C library",
         [&]
         {
             std::FILE* const file = OpenC(from, "rb");
             const std::size_t got = std::fread(bytes.data(), 1, SIZE, file);
             std::fclose(file);
             return got == SIZE ? 1 : 0;
         });
    const DiskFile shared(from.c_str());
    for (const unsigned count : {1u, 4u})
        Time(count == 1 ? "16 KB at a place, one thread" : "16 KB at a place, four threads at once, for each",
             [&]
             {
                 std::vector<std::thread> threads;
                 std::atomic<std::size_t> steps{0};
                 for (unsigned t = 0; t < count; ++t)
                     threads.emplace_back(
                         [&, t]
                         {
                             std::vector<char> own(16 * 1024);
                             for (std::size_t i = 0; i < 4000; ++i)
                                 steps += shared.ReadAt((i * 7919 + t * 1000003) * 4096 % (SIZE - own.size()),
                                                        own.data(), own.size()) != 0;
                         });
                 for (std::thread& thread : threads)
                     thread.join();
                 return steps.load();
             });
    return 0;
}
