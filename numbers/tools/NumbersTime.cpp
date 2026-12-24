// numbers_time: how long a picture of made-up draws takes, with as many numbers as a draw outdoors has.
#include "septim/numbers/Numbers.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>

using namespace septim::numbers;

namespace
{
constexpr int DRAWS = 5000, KINDS = 24, ROUNDS = 200;

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
} // namespace

int main()
{
    Shaders shaders;
    const Stage v = Stage::Vertex, p = Stage::Pixel;
    std::vector<std::uint32_t> vertex, pixel;
    std::string error;
    for (std::uint32_t k = 0; k < KINDS; ++k)
    {
        std::vector<Read> reads{{"object to screen", 0, 2, 0}, {"object to screen", 3, 1, 3},
                                {"object to shadow", 4, 3, 0}, {"light place", 16, 1, 0},
                                {"fog distances", 23, 1, 0},   {"fog colour", 24, 1, 0},
                                {"eye place", 25, 1, 0}};
        if (k % 4 == 1)
            reads.push_back({"bones", 42, 54, 0});
        if (k % 4 == 2)
        {
            reads.push_back({"wind", 26, 16, 0});
            reads.push_back({"leaf corners", 43, 34, 0});
            reads.push_back({"leaf group", 10, 6, 0});
        }
        vertex.push_back(shaders.Add(v, reads, Packing::Close, error));
        pixel.push_back(
            shaders.Add(p, {{"ambient light", 1, 1, 0}, {"light colour", 2, 1, 0}, {"material switches", 7, 1, 0}},
                        Packing::Close, error));
    }
    const auto name = [&](Stage stage, const char* text) { return shaders.Name(stage, text); };
    const std::uint32_t toScreen = name(v, "object to screen"), toShadow = name(v, "object to shadow"),
                        light = name(v, "light place"), fog = name(v, "fog distances"),
                        fogColour = name(v, "fog colour"), eye = name(v, "eye place"), bones = name(v, "bones"),
                        wind = name(v, "wind"), corners = name(v, "leaf corners"), group = name(v, "leaf group"),
                        ambient = name(p, "ambient light"), colour = name(p, "light colour"),
                        switches = name(p, "material switches");

    Numbers numbers(shaders);
    std::vector<float> values(4 * 64, 0.5f);
    double best = 1e9;
    long long bytes = 0;
    unsigned sum = 0;
    for (int round = 0; round < ROUNDS; ++round)
    {
        bytes = 0;
        const double begin = Now();
        for (int i = 0; i < DRAWS; ++i)
        {
            const int object = i / 2, look = i / 10; // Two draws for an object, ten for a look.
            const auto give = [&](Stage stage, std::uint32_t number, std::uint32_t rows, int what)
            {
                for (std::uint32_t r = 0; r < rows; ++r)
                    values[r * 4] = static_cast<float>(what);
                numbers.Set(stage, number, values.data(), rows);
            };
            const std::size_t kind = static_cast<std::size_t>(look) % KINDS;
            give(v, toScreen, 4, object + round);
            give(v, toShadow, 3, object + round);
            give(v, light, 1, object / 8);
            give(v, eye, 1, object / 8);
            give(v, fog, 1, look % 8);
            give(v, fogColour, 1, 1);
            give(p, ambient, 1, object / 8);
            give(p, colour, 1, look % 4);
            give(p, switches, 1, look % 3);
            if (kind % 4 == 1)
                give(v, bones, 54, object + round);
            if (kind % 4 == 2)
            {
                give(v, wind, 16, look % 2);
                give(v, corners, 34, look % 5);
                give(v, group, 6, object);
            }
            for (const Block& b : {numbers.Draw(vertex[kind]), numbers.Draw(pixel[kind])})
            {
                for (std::uint32_t c = 0; c < b.changes; ++c)
                    bytes += b.changed[c].bytes;
                sum += b.data[0];
            }
        }
        best = std::min(best, Now() - begin);
    }
    std::printf("%d draws: %.3f ms, %.0f ns a draw, all numbers given again for each; %.0f new bytes a draw (%u)\n",
                DRAWS, best * 1e3, best * 1e9 / DRAWS, static_cast<double>(bytes) / DRAWS, sum % 10);
    return 0;
}
