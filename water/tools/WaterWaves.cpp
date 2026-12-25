// Makes one picture of waves or rings on the card and writes it down, for compare_waves.py, or tells what a pass costs.
//   water_waves waves SPEED DIRECTION HEIGHT SECONDS DOTS CHANCE OUT
//   water_waves rain PULL SPEED-TO-HEIGHT LEFT SHOW DROPS-A-SECOND OUT
//   water_waves time
// OUT: four floats per dot, row after row.
#include "Making.h"

#include <cstdlib>
#include <memory>

using namespace making;

namespace
{
int Time(Maker& maker)
{
    const std::vector<float> rows = Maker::RowsOf(Wind());
    for (const std::uint32_t dots : {128u, 256u})
    {
        const card::Draw first = maker.DrawOf("waves_across.frag", Across{0, dots, 0.1f}, {}, rows);
        const card::Picture across = PictureOf(maker.Draw(first, dots, ACROSS_HEIGHT), dots);
        const card::Draw second = maker.DrawOf("waves.frag", septim::water::Waves{dots}, {&across});
        double one = 0, two = 0;
        std::string error;
        if (!maker.card.Time(dots, ACROSS_HEIGHT, first, true, one, error) ||
            !maker.card.Time(dots, dots, second, true, two, error))
            return recording::Fail(error);
        std::printf("waves of %u dots: %.1f and %.1f microseconds\n", dots, one / 1000, two / 1000);
    }
    const card::Picture sheet = PictureOf(Dots(RINGS_DOTS * RINGS_DOTS), RINGS_DOTS);
    std::vector<float> presses(4 * 7, 100.0f);
    const card::Draw step = maker.DrawOf("rings_step.frag", RainStep(RingKind(), 0, 7), {&sheet}, presses);
    const card::Draw rings = maker.DrawOf("rings.frag", Rings{1, 1}, {&sheet, &sheet});
    double one = 0, two = 0;
    std::string error;
    if (!maker.card.Time(RINGS_DOTS, RINGS_DOTS, step, true, one, error) ||
        !maker.card.Time(RINGS_DOTS, RINGS_DOTS, rings, true, two, error))
        return recording::Fail(error);
    std::printf("rain: a step %.1f, the picture %.1f microseconds\n", one / 1000, two / 1000);
    Step goes = WadingStep(RingKind(), 0, 1);
    goes.moved[0] = 1.3f;
    goes.moved[1] = 0.4f;
    const card::Draw wades = maker.DrawOf("rings_step_wading.frag", goes, {&sheet}, {127, 127.5f, 128, 128});
    if (!maker.card.Time(RINGS_DOTS, RINGS_DOTS, wades, true, one, error))
        return recording::Fail(error);
    std::printf("who wades: a step %.1f microseconds\n", one / 1000);
    return 0;
}
} // namespace

int main(int count, char** words)
{
    std::string error;
    const std::unique_ptr<card::Card> card = card::Card::Find(SHADERS_COMPILED, error);
    if (!card)
        return recording::Fail(error);
    Maker maker(*card);
    const std::string what = count > 1 ? words[1] : "";
    const auto number = [&](int i) { return static_cast<float>(std::atof(words[i])); };
    Dots dots;
    if (what == "time")
        return Time(maker);
    if (what == "waves" && count == 9)
    {
        WaveTime time;
        time.Go(number(5), 0.7f);
        const auto rows = Maker::RowsOf({number(2), number(3), number(4)}, static_cast<std::uint32_t>(number(7)));
        dots = maker.Waves(rows, time.Now(), static_cast<std::uint32_t>(number(6)));
    }
    else if (what == "rain" && count == 8)
        dots = maker.RainOver(maker.Raining({number(2), number(3), number(4), number(5), 0.01f}, number(6), 200),
                              Dots(1, {0.5f, 0.5f, 1, 1}), 1, number(5), 1);
    else
        return recording::Fail("see the top of WaterWaves.cpp");
    if (maker.failed || !recording::Save(words[count - 1], dots))
        return recording::Fail("nothing was made or written");
    return 0;
}
