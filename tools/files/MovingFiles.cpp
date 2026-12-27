// Tries `moving-models` on all models and animations in the archives of a game you own, and says how many are taken
// whole and what is left out, by kind.
//
//     moving_files [--threads N] [--names] ARCHIVE...
//
// With --names: also which files have something left out or damaged.
#include "septim/archives/Archive.h"
#include "septim/core/Files.h"
#include "septim/models/Skins.h"
#include "septim/moving-models/Moving.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>

using namespace septim;
using namespace septim::moving_models;

namespace
{
files::Source SourceOf(const core::DiskFile& file)
{
    return {file.Size(),
            [](const void* own, std::uint64_t from, void* to, std::size_t n)
            { return static_cast<const core::DiskFile*>(own)->ReadAt(from, to, n); },
            &file};
}
bool EndsIn(const std::string& name, const char* with)
{
    const std::size_t n = std::strlen(with);
    return name.size() >= n && name.compare(name.size() - n, n, with) == 0;
}
std::string FolderOf(const std::string& name) { return name.substr(0, name.find_last_of('\\')); }

struct Kept
{
    std::shared_ptr<const MovingModel> skeleton;
    std::vector<animation::Target> values; // Of all models in the folder.
};

struct Sums
{
    std::map<std::string, std::uint64_t> counts;
    std::map<std::pair<std::string, int>, std::pair<std::uint64_t, std::uint64_t>> leftOut; // How many, in how many.
    std::vector<std::string> lines;
    std::map<std::string, Kept> folders;

    void Take(const std::string& file, const char* what, const Report& report)
    {
        for (const LeftOut& one : report.leftOut)
        {
            auto& sum = leftOut[{std::string(what) + one.kind, static_cast<int>(one.why)}];
            sum.first += one.count;
            ++sum.second;
            if (one.why != LeftOut::Why::HoldsNoValue)
                lines.push_back(file + ": " + std::to_string(one.count) + " " + one.kind +
                                (one.why == LeftOut::Why::NotThere ? " for what is not there" : " not taken"));
        }
        for (const std::string& fault : report.faults)
            lines.push_back(file + ": " + fault);
        counts[std::string(what) + "faults"] += report.faults.size();
        counts[std::string(what) + (report.IsWhole() ? "taken whole" : "not whole")] += 1;
    }
    void Join(Sums&& from)
    {
        for (const auto& [name, count] : from.counts)
            counts[name] += count;
        for (const auto& [name, count] : from.leftOut)
        {
            leftOut[name].first += count.first;
            leftOut[name].second += count.second;
        }
        lines.insert(lines.end(), from.lines.begin(), from.lines.end());
        for (auto& [name, kept] : from.folders)
        {
            Kept& to = folders[name];
            if (kept.skeleton)
                to.skeleton = kept.skeleton;
            to.values.insert(to.values.end(), kept.values.begin(), kept.values.end());
        }
    }
};

bool IsFinite(const std::vector<core::Placement>& places)
{
    return std::all_of(places.begin(), places.end(),
                       [](const core::Placement& p)
                       {
                           float sum = p.move.x + p.move.y + p.move.z + p.size;
                           for (int i = 0; i < 9; ++i)
                               sum += p.turn.m[i / 3][i % 3];
                           return std::isfinite(sum);
                       });
}

void TryModel(const std::string& name, const models::Model& model, Sums& sums)
{
    Report report;
    const std::shared_ptr<const MovingModel> moving = MovingOf(model, report);
    if (!moving)
        std::abort();
    auto& c = sums.counts;
    // Held against the blocks of the file: every target of a named animation is a track or is counted, and so is every
    // controller that hangs on something.
    std::uint64_t targets = 0, tracks = 0, controllers = 0;
    for (const models::Block* block : model.blocks)
    {
        if (const auto* sequence = models::As<models::Sequence>(block))
            targets += sequence->targets.size();
        controllers += models::As<models::Controller>(block) != nullptr;
    }
    if (moving->named)
    {
        ++c["models with named animations"];
        c["named animations"] += moving->named->Count();
        for (std::size_t i = 0; i < moving->named->Count(); ++i)
            tracks += moving->named->At(i).TrackCount();
    }
    c["models with a controller"] += controllers > 0;
    c["targets of named animations in the files"] += targets;
    c["tracks of named animations"] += tracks;
    if (moving->movers)
    {
        ++c["models with something that moves by itself"];
        c["things that move by themselves"] += moving->movers->Count();
    }
    c["models with named animations or movers"] += moving->named || moving->movers;
    c["nodes"] += moving->tree.nodes.size();
    c["values that something steers"] += moving->values.size();

    for (const models::TreeNode& node : moving->tree.nodes)
        if (const auto* shape = node.isShape ? models::As<models::Shape>(node.placed) : nullptr)
        {
            models::Skin skin;
            std::string error;
            if (SkinOf(model, *shape, skin, error))
            {
                ++c["skins"];
                c["pieces of skins"] += skin.pieces.size();
            }
            else if (!error.empty())
                report.faults.push_back(error);
            c["surfaces with shapes"] += SurfaceShapes(model, *shape, report) != nullptr;
        }

    // Played: every named animation at 21 moments, and what moves by itself.
    bool finite = IsFinite(PlacesOf(*moving, static_cast<const animation::Thing*>(nullptr)));
    if (moving->named)
        for (std::size_t i = 0; i < moving->named->Count(); ++i)
        {
            const animation::Animation& a = moving->named->At(i);
            animation::Thing thing(moving->named);
            thing.Play(a.Name());
            for (int step = 0; step <= 20; ++step)
            {
                thing.Step((a.End() - a.Begin()) * step / 20);
                finite = finite && IsFinite(PlacesOf(*moving, &thing));
            }
        }
    if (moving->movers)
    {
        animation::Movers movers(moving->movers);
        movers.StartAll();
        for (int step = 0; step <= 20; ++step)
        {
            movers.Step(0.37 * step);
            finite = finite && IsFinite(PlacesOf(*moving, nullptr, &movers));
        }
    }
    c["models with a place that is no number"] += !finite;

    if (controllers > 0)
        sums.Take(name, "models: ", report);
    Kept& kept = sums.folders[FolderOf(name)];
    if (EndsIn(name, "\\skeleton.nif"))
        kept.skeleton = moving;
    for (const Steered& value : moving->values)
        kept.values.push_back(value.target);
}

// The folder of an animation or the nearest one above it that has a skeleton.
const Kept* FindFolder(const std::map<std::string, Kept>& folders, const std::string& name)
{
    for (std::string folder = FolderOf(name); folder.find('\\') != std::string::npos; folder = FolderOf(folder))
        if (const auto found = folders.find(folder); found != folders.end() && found->second.skeleton)
            return &found->second;
    return nullptr;
}

void TryAnimation(const std::string& name, const models::Model& file, const std::map<std::string, Kept>& folders,
                  Sums& sums)
{
    Report report, missing;
    const auto animations = AnimationsOf(file, report);
    sums.counts["animation files"] += 1;
    sums.counts["animations in them"] += animations.size();
    sums.Take(name, "files: ", report);
    for (const auto& animation : animations)
    {
        sums.counts["tracks in animation files"] += animation->TrackCount();
        if (const Kept* kept = FindFolder(folders, name))
        {
            ++sums.counts["animations with a skeleton"];
            CountMissing(*animation, {kept->skeleton->layout.bones, kept->values}, missing);
        }
    }
    sums.Take(name, "on the skeleton: ", missing);
}

struct Task
{
    const archives::Archive* archive;
    std::size_t file;
    std::string name;
};

template <class F> Sums OnAll(const std::vector<Task>& tasks, unsigned threads, F f)
{
    std::atomic<std::size_t> next{0};
    std::mutex lock;
    Sums all;
    const auto run = [&]
    {
        Sums own;
        std::vector<std::uint8_t> bytes;
        std::string error;
        for (std::size_t i = next++; i < tasks.size(); i = next++)
        {
            const Task& task = tasks[i];
            std::unique_ptr<const models::Model> model;
            if (task.archive->Read(task.file, bytes, error))
                model = models::ReadModel(bytes.data(), bytes.size(), error);
            if (model)
                f(task.name, *model, own);
            else
            {
                ++own.counts["refused files"];
                own.lines.push_back(task.name + ": " + error);
            }
        }
        const std::lock_guard<std::mutex> hold(lock);
        all.Join(std::move(own));
    };
    std::vector<std::thread> others;
    for (unsigned t = 1; t < threads; ++t)
        others.emplace_back(run);
    run();
    for (std::thread& other : others)
        other.join();
    return all;
}
} // namespace

int main(int count, char** words)
{
    unsigned threads = 2;
    bool names = false;
    std::vector<std::unique_ptr<core::DiskFile>> files;
    std::vector<std::unique_ptr<const archives::Archive>> archives;
    std::vector<Task> models, animations;
    for (int i = 1; i < count; ++i)
    {
        if (std::strcmp(words[i], "--names") == 0)
            names = true;
        else if (std::strcmp(words[i], "--threads") == 0 && i + 1 < count)
            threads = static_cast<unsigned>(std::clamp(std::atoi(words[++i]), 1, 64));
        else
        {
            files.push_back(std::make_unique<core::DiskFile>(words[i]));
            std::string error;
            archives.push_back(archives::Archive::Open(SourceOf(*files.back()), error));
            if (!archives.back())
            {
                std::fprintf(stderr, "error: %s: %s\n", words[i], error.c_str());
                return 1;
            }
            const archives::Archive& archive = *archives.back();
            for (std::size_t f = 0; f < archive.Count(); ++f)
                if (std::string name = archive.Name(f); EndsIn(name, ".nif") || EndsIn(name, ".kf"))
                    (EndsIn(name, ".nif") ? models : animations).push_back({&archive, f, std::move(name)});
        }
    }
    if (archives.empty())
    {
        std::fprintf(stderr, "moving_files [--threads N] [--names] ARCHIVE...\n");
        return 1;
    }
    const auto begin = std::chrono::steady_clock::now();
    Sums sums = OnAll(models, threads, TryModel);
    const std::map<std::string, Kept> folders = std::move(sums.folders);
    sums.Join(OnAll(animations, threads,
                    [&](const std::string& name, const models::Model& file, Sums& own)
                    { TryAnimation(name, file, folders, own); }));

    std::printf("%zu models, %zu animation files\n", models.size(), animations.size());
    for (const auto& [name, number] : sums.counts)
        std::printf("%9llu  %s\n", static_cast<unsigned long long>(number), name.c_str());
    static const char* const WHY[] = {"holds no value", "NOT TAKEN", "NOT THERE"};
    std::printf("Left out, how many and in how many files:\n");
    for (const auto& [kind, number] : sums.leftOut)
        std::printf("%9llu %6llu  %-14s %s\n", static_cast<unsigned long long>(number.first),
                    static_cast<unsigned long long>(number.second), WHY[kind.second], kind.first.c_str());
    if (names)
        for (const std::string& line : sums.lines)
            std::printf("%s\n", line.c_str());
    std::fprintf(stderr, "%.1f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
    return 0;
}
