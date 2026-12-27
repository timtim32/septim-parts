// Draws a made-up world with the shadows of people, and writes it as a picture (PPM), to be looked at:
//   shadows_people <file> [width height]
// It also tells what one shadow costs on the card.
#include "PeopleScene.h"

#include <cstdlib>
#include <fstream>

using namespace people;

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf("shadows_people <file> [width height]\n");
        return 2;
    }
    std::string error;
    const std::unique_ptr<card::Card> card = card::Card::Find(SHADERS_COMPILED, error);
    if (!card)
    {
        std::printf("%s\n", error.c_str());
        return 1;
    }
    World w;
    w.width = argc > 3 ? static_cast<std::uint32_t>(std::atoi(argv[2])) : 1280;
    w.height = argc > 3 ? static_cast<std::uint32_t>(std::atoi(argv[3])) : 720;
    w.eye[0] = 0, w.eye[1] = -560, w.eye[2] = 330;
    w.down = 27;
    w.high = 48;
    w.himself = true;
    w.fog = true;
    w.fogFrom = 350;
    w.fogTo = 2600;
    Shine(w, 250, 45);

    Piece ground, rock, wall, steps, trunk, leaf;
    ground.mark = MARK_GROUND;
    ground.colour = {0.55f, 0.5f, 0.35f};
    const auto height = [](float x, float y) { return 6 * std::sin(x / 70) * std::cos(y / 90); };
    for (int i = -30; i < 30; ++i)
        for (int k = -20; k < 40; ++k)
        {
            const float x = static_cast<float>(i) * 40, y = static_cast<float>(k) * 40;
            ground.Flat({x, y, height(x, y)}, {x + 40, y, height(x + 40, y)}, {x + 40, y + 40, height(x + 40, y + 40)},
                        {x, y + 40, height(x, y + 40)});
        }
    rock.colour = {0.5f, 0.5f, 0.52f};
    rock.Ball({-95, -120, -20}, {80, 60, 55}, 32);
    wall.colour = {0.7f, 0.65f, 0.6f};
    wall.Box({250, 60, -20}, {265, 420, 190});
    steps.colour = {0.6f, 0.6f, 0.65f};
    for (int i = 0; i < 4; ++i)
        steps.Box({60, 60 + 25 * static_cast<float>(i), -20}, {170, 170, 10 * static_cast<float>(i + 1)});
    trunk.colour = {0.4f, 0.3f, 0.2f};
    for (int i = 0; i < 24; ++i)
    {
        const auto at = [&](int n, float z)
        {
            const float a = 15 * DEGREE * static_cast<float>(n);
            return Three{-130 + 22 * std::cos(a), 190 + 22 * std::sin(a), z};
        };
        trunk.Flat(at(i, -20), at(i + 1, -20), at(i + 1, 400), at(i, 400));
    }
    w.pieces = {ground, rock, wall, steps, trunk};
    Stand(w, -215, -165, 0, {0.6f, 0.2f, 0.2f}); // Half on the rock.
    Stand(w, 60, -120, 0, {0.2f, 0.3f, 0.6f});   // One behind another.
    Stand(w, 125, -90, 0, {0.2f, 0.5f, 0.3f});
    Stand(w, 40, 60, 0, {0.6f, 0.5f, 0.2f});          // On the steps.
    Stand(w, 200, 190, 0, {0.5f, 0.2f, 0.5f});        // At the wall.
    Stand(w, -230, 150, 0, {0.3f, 0.4f, 0.3f}, 1.4f); // A large one, before the trunk.
    Piece cloak;                                      // One can see through it.
    cloak.person = 1;
    cloak.veil = 0.5f;
    cloak.Flat({60, -128, 100}, {60, -128, 15}, {60, -170, 15}, {60, -135, 100});
    w.pieces.push_back(cloak);

    const Picture p = DrawWorld(*card, w);
    if (!p.good)
        return 1;
    std::ofstream file(argv[1], std::ios::binary);
    file << "P6\n" << w.width << ' ' << w.height << "\n255\n";
    for (const Three& c : p.after)
        for (const float part : c)
            file.put(static_cast<char>(std::lround(255 * std::pow(std::min(std::max(part, 0.0f), 1.0f), 1 / 1.6f))));
    std::printf("%zu shadows, %s\n", p.thrown.size(), file ? "written" : "not written");

    // What it costs, by the depth of this picture and with an outline that hides everything.
    const card::Picture world = made::PictureOf(w.width, w.height, p.deep);
    const card::Picture outline = made::PictureOf(1024, 1024, std::vector<Four>(1024 * 1024));
    const card::Mesh three = ThreeCorners();
    float toScreen[4][4];
    SetView(toScreen, w);
    for (const float softness : {0.0f, 1.0f})
    {
        double all = 0;
        for (const Thrown& t : p.thrown)
        {
            std::vector<float> memory(256);
            PersonRows rows(memory.data(), memory.size() * 4);
            Look look;
            look.softness = softness;
            PersonNumbers numbers{};
            numbers.shadow = rows.Put(ShadowOf(t, toScreen, look));
            numbers.light = NONE;
            card::Draw d;
            d.vertex = "person.vert";
            d.pixel = "person.frag";
            d.mesh = &three;
            d.numbers = made::BytesOf(numbers);
            d.rows = memory;
            d.pictures = {&world, &outline};
            double time = 0;
            if (!card->Time(w.width, w.height, d, true, time, error))
                return 1;
            all += time / 1e6;
        }
        std::printf("softness %g: %.3f ms for one shadow in this picture\n", static_cast<double>(softness),
                    all / static_cast<double>(p.thrown.size()));
    }
    return 0;
}
