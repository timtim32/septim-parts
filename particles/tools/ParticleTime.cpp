// How long many copies of an effect take on one thread, and a sum over everything they draw. With that sum a faster way
// can be held against the one before: the particles have to be the same to the last bit.
#include "EffectFile.h"

#include "septim/particles/Effect.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace septim::particles;
using Clock = std::chrono::steady_clock;

struct Sum
{
    std::uint64_t value = 14695981039346656037ULL; // FNV-1a.
    void Add(const void* data, std::size_t size)
    {
        const unsigned char* bytes = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < size; ++i)
            value = (value ^ bytes[i]) * 1099511628211ULL;
    }
};

std::shared_ptr<const Effect> Load(const char* path)
{
    std::ifstream file(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    json::Value value;
    effect_file::EffectOfFile read;
    std::string error;
    if (!file || !json::Reader::Read(text, value))
        error = "cannot be read";
    else if (effect_file::Read(value, read, error))
        if (std::shared_ptr<const Effect> effect = Effect::Make(std::move(read.description), error))
            return effect;
    std::fprintf(stderr, "%s: %s\n", path, error.c_str());
    return nullptr;
}

std::vector<Copy> CopiesOf(const std::shared_ptr<const Effect>& effect, std::size_t count)
{
    std::vector<Copy> copies;
    std::string error;
    for (std::size_t i = 0; i < count; ++i)
        if (std::optional<Copy> copy = Copy::Make(effect, i, error))
            copies.push_back(std::move(*copy));
    return copies;
}

std::size_t MostRoom(const Effect& effect)
{
    int room = 0;
    for (const SystemDescription& s : effect.Data().systems)
        room = std::max(room, s.room);
    return static_cast<std::size_t>(room);
}

// All that the game does with a copy, with every sort of step: moving, turning, standing still, long and short, back,
// rules that go on and off, and wind.
std::uint64_t SumOf(const std::shared_ptr<const Effect>& effect)
{
    Sum sum;
    std::vector<Drawn> drawn(MostRoom(*effect));
    std::vector<Copy> copies = CopiesOf(effect, 4);
    for (std::size_t c = 0; c < copies.size(); ++c)
    {
        Copy& copy = copies[c];
        StepInput input;
        input.model.at[0] = 12000.5 * static_cast<double>(c);
        for (int step = 0; step < 900; ++step)
        {
            const int kind = step / 30 % 10;
            input.seconds = kind == 3 ? 0.11 : kind == 4 ? 1.0 / 144 : step == 400 ? 5 : step == 500 ? -0.3 : 1.0 / 60;
            if (step % 97 == 50)
                input.seconds = 0;
            if (kind == 2 || kind == 3)
                input.model.at[1] += 3.7;
            if (kind == 6 && c > 0)
            {
                const float turned[9] = {0, 0, 1, 1, 0, 0, 0, 1, 0}, half[9] = {0.6f, 0.8f, 0, -0.8f, 0.6f, 0, 0, 0, 1};
                std::memcpy(input.model.turned, step % 4 < 2 ? turned : half, sizeof(turned));
                input.model.scale = c == 2 ? 1.5f : 1;
            }
            input.wind = {kind == 7 ? 0.5f : 0, 0.1f * static_cast<float>(c), 0};
            for (std::size_t s = 0; s < copy.Systems(); ++s)
            {
                SystemNow& now = copy.Now(s);
                if (step % 60 == 45)
                    now.sourcePlace.at[2] += 1.5;
                if (step == 300 && c == 3)
                    now.place.at[0] += 20;
                if (!now.rules.empty() && step % 200 == 150)
                    now.rules[static_cast<std::size_t>(step / 200) % now.rules.size()].on = step % 400 != 150;
                if (c == 1 && step == 600)
                    for (RuleNow& rule : now.rules)
                        rule.on = true;
                copy.Step(s, input);
                const std::size_t living = copy.Living(s);
                const double origin[3] = {input.model.at[0], 7, 0};
                copy.Write(s, drawn.data(), origin);
                sum.Add(drawn.data(), living * sizeof(Drawn));
                if (const std::optional<Bounds> box = copy.BoundsOf(s))
                    sum.Add(&*box, sizeof(Bounds));
                for (std::size_t i = 0; i < living; ++i)
                {
                    const Particle p = copy.Look(s, i);
                    sum.Add(&p.velocity, sizeof(p.velocity));
                    sum.Add(&p.life, sizeof(p.life));
                }
            }
        }
    }
    return sum.value;
}

double Middle(std::vector<double> v)
{
    std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2), v.end());
    return v[v.size() / 2];
}

enum class Memory
{
    Warm,
    Cold, // Other work has put the particles out of the nearest memory before each picture, as in a game.
    Apart // And the copies lie far from each other, in no order: a computer cannot guess which comes next.
};

void Time(const std::shared_ptr<const Effect>& effect, std::size_t count, Memory memory)
{
    const bool cold = memory != Memory::Warm;
    std::vector<Copy> copies;
    std::vector<std::vector<char>> between;
    std::vector<std::size_t> order;
    std::string error;
    std::uint64_t chance = 1;
    for (std::size_t c = 0; c < count; ++c)
    {
        if (std::optional<Copy> copy = Copy::Make(effect, c, error))
            copies.push_back(std::move(*copy));
        if (memory == Memory::Apart)
            for (int i = 0; i < 20; ++i)
            {
                chance = chance * 6364136223846793005ULL + 1442695040888963407ULL;
                between.emplace_back(16 + (chance >> 33) % 3000);
            }
        order.push_back(c);
        if (memory == Memory::Apart)
            std::swap(order[c], order[(chance >> 33) % (c + 1)]);
    }
    std::vector<Drawn> drawn(MostRoom(*effect));
    std::vector<std::uint64_t> other(cold ? 8 << 20 : 0, 1); // 64 MB.
    std::vector<double> steps, writes;
    std::size_t living = 0;
    std::uint64_t kept = 0;
    for (int picture = 0; picture < 900; ++picture)
    {
        for (const std::uint64_t v : other)
            kept += v;
        const Clock::time_point begin = Clock::now();
        for (const std::size_t c : order)
        {
            StepInput input;
            input.seconds = 1.0 / 60;
            input.model.at[0] = 100.0 * static_cast<double>(c);
            copies[c].Step(input);
        }
        const Clock::time_point middle = Clock::now();
        std::size_t now = 0;
        for (const std::size_t c : order)
            for (std::size_t s = 0; s < copies[c].Systems(); ++s)
            {
                const Copy& copy = copies[c];
                copy.Write(s, drawn.data());
                kept += static_cast<std::uint64_t>(drawn.empty() ? 0 : drawn[0].halfSide > 0);
                now += copy.Living(s);
            }
        const Clock::time_point end = Clock::now();
        if (picture < 180) // Until it is full.
            continue;
        steps.push_back(std::chrono::duration<double, std::micro>(middle - begin).count());
        writes.push_back(std::chrono::duration<double, std::micro>(end - middle).count());
        living = std::max(living, now);
    }
    const char* const names[] = {"warm", "cold", "apart"};
    std::printf("  %s: step %.1f us, write %.1f us; at most %zu alive%s\n", names[static_cast<int>(memory)],
                Middle(steps), Middle(writes), living, kept == 1 ? "." : "");
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "particle_time COPIES EFFECT.json ...    0 copies: only the sums\n");
        return 2;
    }
    const std::size_t count = static_cast<std::size_t>(std::max(0, std::atoi(argv[1])));
    for (int i = 2; i < argc; ++i)
    {
        const std::shared_ptr<const Effect> effect = Load(argv[i]);
        if (!effect)
            return 1;
        const std::string path = argv[i];
        std::printf("%016llx %s\n", static_cast<unsigned long long>(SumOf(effect)),
                    path.substr(path.find_last_of("/\\") + 1).c_str());
        if (count > 0)
        {
            for (const Memory memory : {Memory::Warm, Memory::Cold, Memory::Apart})
                Time(effect, count, memory);
        }
    }
    return 0;
}
