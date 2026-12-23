// model_info FILE                 prints every block of a model or animation file, with its values in the file's order
// model_info FOLDER [THREADS]     reads every .nif and .kf file below the folder, writes each back, and prints a
// summary
#include "Fields.h"
#include "Memory.h"
#include "Reader.h"
#include "WriteBack.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;
using namespace septim::models;

namespace
{
constexpr std::uintmax_t MOST = std::uintmax_t{1} << 30;
constexpr std::size_t MOST_SHOWN = 12;

bool Load(const fs::path& path, std::vector<char>& bytes)
{
    std::error_code error;
    const std::uintmax_t size = fs::file_size(path, error);
    if (error || size > MOST)
        return false;
    std::ifstream in(path, std::ios::binary);
    bytes.resize(static_cast<std::size_t>(size));
    in.read(bytes.data(), static_cast<std::streamsize>(size));
    return in.good() || (size == 0 && !in.bad());
}

void Show(Text text)
{
    std::printf(" \"");
    for (char c : text.substr(0, 200))
        std::printf(c >= ' ' && c <= '~' ? "%c" : "\\x%02x", c >= ' ' && c <= '~' ? c : static_cast<unsigned char>(c));
    std::printf("\"");
}

// Shows what Fields.h goes through.
class Printer
{
public:
    std::uint32_t version = 0, userVersion = 0, userVersion2 = 0;

    template <class... T> void operator()(const T&... values) { (One(values), ...); }
    void Flag(std::uint8_t value) { std::printf(value ? " yes" : " no"); }
    void String(Text text) { Show(text); }
    template <class T> void Many(const Array<T>& array, std::uint64_t)
    {
        std::printf(" [%u:", array.count);
        for (std::size_t i = 0; i < std::min(array.size(), MOST_SHOWN); ++i)
            One(array[i]);
        std::printf(array.size() > MOST_SHOWN ? " ...]" : "]");
    }
    template <class T, class... M> void Rows(const Array<T>& array, std::uint64_t, M T::*... members)
    {
        std::printf(" [%u:", array.count);
        for (std::size_t i = 0; i < std::min(array.size(), MOST_SHOWN); ++i)
            (One(array[i].*members), ...);
        std::printf(array.size() > MOST_SHOWN ? " ...]" : "]");
    }
    template <class T, class G> void List(const Array<T>& array, std::uint64_t, std::size_t, G fields)
    {
        for (T value : array)
        {
            std::printf("\n    -");
            fields(*this, value);
        }
    }
    template <class T, class G> void When(bool yes, const T* pointer, G fields)
    {
        if (!yes || !pointer)
            return;
        T value = *pointer;
        std::printf(" (");
        fields(*this, value);
        std::printf(" )");
    }
    template <class T, class G> void Maybe(const T* pointer, G fields)
    {
        if (!pointer)
            std::printf(" none");
        When(pointer != nullptr, pointer, fields);
    }
    void Type(KeyType type) { std::printf(" type %u", static_cast<unsigned>(type)); }
    void Refuse(bool, const char*) {}

private:
    template <class T> void One(const T& value)
    {
        if constexpr (IsLink<T>)
            std::printf(value.block < 0 ? " ->none" : " ->%d", value.block);
        else if constexpr (std::is_floating_point_v<T>)
            std::printf(" %g", static_cast<double>(value));
        else if constexpr (std::is_arithmetic_v<T>)
            std::printf(" %lld", static_cast<long long>(value));
        else if constexpr (std::is_same_v<T, Triangle>)
            std::printf(" (%u %u %u)", value.a, value.b, value.c);
        else if constexpr (std::is_array_v<T>)
        {
            for (std::size_t i = 0; i < std::min(std::size(value), MOST_SHOWN); ++i)
                One(value[i]);
        }
        else
        {
            // Everything else is made of floats.
            float numbers[sizeof(T) / sizeof(float)];
            std::memcpy(numbers, &value, sizeof(value));
            std::printf(" (");
            for (std::size_t i = 0; i < std::size(numbers); ++i)
                std::printf(i == 0 ? "%g" : " %g", static_cast<double>(numbers[i]));
            std::printf(")");
        }
    }
};

int ShowFile(const fs::path& path)
{
    std::vector<char> bytes;
    if (!Load(path, bytes))
    {
        std::printf("cannot read the file\n");
        return 1;
    }
    std::string error;
    const auto model = ReadModel(bytes.data(), bytes.size(), error);
    if (!model)
    {
        std::printf("%s\n", error.c_str());
        return 1;
    }
    Show(model->headLine);
    std::printf(", user %u %u, by", model->userVersion, model->userVersion2);
    for (Text maker : model->madeBy)
        Show(maker);
    std::printf("\n%u blocks, roots:", model->blocks.count);
    for (Link root : model->roots)
        std::printf(" %d", root.block);
    std::printf("\n");
    Printer printer;
    printer.version = model->version;
    printer.userVersion = model->userVersion;
    printer.userVersion2 = model->userVersion2;
    for (std::size_t i = 0; i < model->blocks.size(); ++i)
    {
        const Block* block = model->blocks[i];
        std::printf("%zu %.*s:", i, static_cast<int>(NameOf(block->kind).size()), NameOf(block->kind).data());
        switch (block->kind)
        {
#define SEPTIM_MODELS_X(name, Struct)                                                                                  \
    case Kind::name:                                                                                                   \
    {                                                                                                                  \
        Struct copy = *static_cast<const Struct*>(block);                                                              \
        Fields(printer, copy);                                                                                         \
        break;                                                                                                         \
    }
            SEPTIM_MODELS_KINDS(SEPTIM_MODELS_X)
#undef SEPTIM_MODELS_X
        default:
            Show(static_cast<const UnknownBlock*>(block)->kindName);
            std::printf(" %u bytes", static_cast<const UnknownBlock*>(block)->bytes.count);
        }
        std::printf("\n");
    }
    return 0;
}

struct Totals
{
    std::uint64_t files = 0, read = 0, same = 0, bytes = 0, blocks = 0, unknown = 0, onePiece = 0;
    double seconds = 0, slowest = 0;
    std::string slowestFile;
    std::map<std::string, std::uint64_t> errors; // Without the place, with the number of files.
    std::vector<std::string> wrong;

    void Add(const Totals& t)
    {
        files += t.files, read += t.read, same += t.same, bytes += t.bytes, blocks += t.blocks;
        unknown += t.unknown, onePiece += t.onePiece, seconds += t.seconds;
        if (t.slowest > slowest)
            slowest = t.slowest, slowestFile = t.slowestFile;
        for (const auto& [text, n] : t.errors)
            errors[text] += n;
        wrong.insert(wrong.end(), t.wrong.begin(), t.wrong.end());
    }
};

void ReadOne(const fs::path& path, Totals& totals)
{
    using Clock = std::chrono::steady_clock;
    std::vector<char> bytes;
    ++totals.files;
    if (!Load(path, bytes))
    {
        totals.wrong.push_back(path.u8string() + ": cannot be read");
        return;
    }
    std::string error;
    const auto start = Clock::now();
    const auto model = ReadModel(bytes.data(), bytes.size(), error);
    const double seconds = std::chrono::duration<double>(Clock::now() - start).count();
    totals.seconds += seconds;
    totals.bytes += bytes.size();
    if (seconds > totals.slowest)
        totals.slowest = seconds, totals.slowestFile = path.u8string();
    if (!model)
    {
        ++totals.errors[error.substr(error.rfind(": ") + 2)];
        totals.wrong.push_back(path.u8string() + ": " + error);
        return;
    }
    ++totals.read;
    totals.blocks += model->blocks.count;
    totals.unknown += model->unknown;
    totals.onePiece += model->memory->Pieces() == 1;
    const std::vector<std::uint8_t> back = WriteBack(*model);
    if (back.size() == bytes.size() && std::memcmp(back.data(), bytes.data(), back.size()) == 0)
        ++totals.same;
    else
    {
        std::size_t at = 0;
        while (at < std::min(back.size(), bytes.size()) && back[at] == static_cast<std::uint8_t>(bytes[at]))
            ++at;
        totals.wrong.push_back(path.u8string() + ": written back it differs from byte " + std::to_string(at));
    }
}

int ReadFolder(const fs::path& folder, unsigned threads)
{
    std::vector<fs::path> paths;
    for (const auto& entry : fs::recursive_directory_iterator(folder))
    {
        std::string end = entry.path().extension().string();
        std::transform(end.begin(), end.end(), end.begin(),
                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
        if (entry.is_regular_file() && (end == ".nif" || end == ".kf"))
            paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());
    std::atomic<std::size_t> next{0};
    std::mutex mutex;
    Totals totals;
    const auto work = [&]
    {
        Totals mine;
        for (std::size_t i = next++; i < paths.size(); i = next++)
            ReadOne(paths[i], mine);
        const std::lock_guard<std::mutex> lock(mutex);
        totals.Add(mine);
    };
    std::vector<std::thread> workers;
    for (unsigned i = 1; i < threads; ++i)
        workers.emplace_back(work);
    work();
    for (std::thread& worker : workers)
        worker.join();

    std::sort(totals.wrong.begin(), totals.wrong.end());
    for (std::size_t i = 0; i < std::min<std::size_t>(totals.wrong.size(), 40); ++i)
        std::printf("%s\n", totals.wrong[i].c_str());
    for (const auto& [text, n] : totals.errors)
        std::printf("%6llu files: %s\n", static_cast<unsigned long long>(n), text.c_str());
    const auto count = [](std::uint64_t n) { return static_cast<unsigned long long>(n); };
    std::printf("%llu files, %llu read to the last byte, %llu the same when written back\n", count(totals.files),
                count(totals.read), count(totals.same));
    std::printf("%llu blocks, %llu of an unknown kind; memory in one piece for %llu files\n", count(totals.blocks),
                count(totals.unknown), count(totals.onePiece));
    const double megabytes = static_cast<double>(totals.bytes) / 1e6;
    if (totals.files != 0 && megabytes > 0)
        std::printf("%.1f MB; reading alone: %.3f ms per file, %.3f ms per MB, slowest %.1f ms (%s)\n", megabytes,
                    totals.seconds * 1e3 / static_cast<double>(totals.files), totals.seconds * 1e3 / megabytes,
                    totals.slowest * 1e3, totals.slowestFile.c_str());
    return totals.same == totals.files ? 0 : 1;
}

} // namespace

int main(int count, char** arguments)
{
    if (count != 2 && count != 3)
    {
        std::printf("model_info FILE | model_info FOLDER [THREADS]\n");
        return 2;
    }
    const fs::path path = arguments[1];
    std::error_code error;
    if (!fs::is_directory(path, error))
        return ShowFile(path);
    const int threads = count == 3 ? std::atoi(arguments[2]) : 1;
    return ReadFolder(path, static_cast<unsigned>(std::clamp(threads, 1, 64)));
}
