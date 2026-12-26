// scene_time: how long a pass takes over a made-up world, by how many things move. The quickest of the passes.
#include "septim/scene/Thing.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace septim::scene;

int main()
{
    constexpr int GROUPS = 100, MODELS = 100, PARTS = 9; // 100,000 things and some.
    const Held<Thing> world = Thing::Make();
    std::vector<Held<Thing>> models;
    for (int g = 0; g < GROUPS; ++g)
    {
        const Held<Thing> group = Thing::Make();
        for (int m = 0; m < MODELS; ++m)
        {
            const Held<Thing> model = Thing::Make();
            model->SetPlace({septim::core::AboutZ(0.1f * m), {4096.0f * g, 40.0f * m, 0}, 1});
            for (int p = 0; p < PARTS; ++p)
            {
                const Held<Thing> part = Thing::Make();
                part->SetPlace({septim::core::Identity(), {10.0f * p, 0, 5}, 1});
                part->SetBall({{0, 0, 0}, 10});
                model->Hang(part);
            }
            group->Hang(model);
            models.push_back(model);
        }
        world->Hang(group);
    }
    using Clock = std::chrono::steady_clock;
    const auto pass = [&](std::size_t moved, int rounds)
    {
        double best = 1e30;
        for (int i = 1; i <= rounds; ++i)
        {
            for (std::size_t k = 0; k < moved; ++k) // Spread over all groups.
            {
                Thing& model = *models[k * models.size() / moved];
                septim::core::Placement to = model.Place();
                to.move.z = static_cast<float>(i);
                model.SetPlace(to);
            }
            const Clock::time_point from = Clock::now();
            Update(*world, {static_cast<float>(i)});
            best = std::min(best, std::chrono::duration<double, std::micro>(Clock::now() - from).count());
        }
        return best;
    };
    std::printf("a thing takes %zu bytes, without its row\n", sizeof(Thing));
    std::printf("the first pass over all: %.0f microseconds\n", pass(0, 1));
    for (const std::size_t moved : {0, 1, 100, 1000, 10000})
        std::printf("%5zu models of 10 things move: %.2f microseconds\n", moved, pass(moved, 100));
    return 0;
}
