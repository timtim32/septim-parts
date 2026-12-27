#include "Check.h"

#include "Made.h"
#include "septim/moving-models/Moving.h"

#include <cmath>
#include <limits>

using namespace septim;
using namespace septim::moving_models;
using namespace septim::moving_models::made;
using Why = LeftOut::Why;

namespace
{
bool Near(const core::Point3& a, float x, float y, float z)
{
    return std::fabs(a.x - x) < 1e-4f && std::fabs(a.y - y) < 1e-4f && std::fabs(a.z - z) < 1e-4f;
}
std::uint32_t CountOf(const Report& report, const std::string& kind, Why why)
{
    for (const LeftOut& one : report.leftOut)
        if (one.kind == kind && one.why == why)
            return one.count;
    return 0;
}
// A frame, and a lid of which the knob hangs 5 further.
struct Chest : Made
{
    Node& scene = AddNode("Scene", {1, 3});
    Node& lid = AddNode("Lid", {2}, {10, 0, 0});
    Node& knob = AddNode("Knob", {}, {0, 5, 0});
    Node& same = AddNode("lid", {}, {0, 0, 7}); // A name that differs in capitals only.
};
} // namespace

TEST_CASE("moving-models: a lid that opens and closes, with all that hangs on it")
{
    Chest m;
    const std::int32_t up = m.Place({0, 10, 0, 0, 2, 10, 0, 20}), down = m.Place({0, 10, 0, 20, 2, 10, 0, 0});
    const std::int32_t open = m.NamedOne("Open", 2, 2, {Made::Target("Lid", up)});
    TextKeys& texts = m.Add<TextKeys>(Kind::NiTextKeyExtraData);
    texts.keys = m.List<TextKey>({{0, "start"}, {1, "Sound: creak"}, {2, "end"}});
    const_cast<Sequence&>(static_cast<const Sequence&>(*m.blocks[static_cast<std::size_t>(open)])).textKeys =
        Made::To<TextKeys>(m.Last());
    const std::int32_t close = m.NamedOne("Close", 2, 2, {Made::Target("Lid", down)});
    m.Manage(m.scene, {open, close});

    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->named);
    CHECK(report.IsWhole() && report.leftOut.empty());
    CHECK(!moving->movers && moving->values.empty());
    CHECK_EQ(moving->named->Count(), 2u);
    REQUIRE(moving->layout.bones.size() == 4);
    CHECK_EQ(moving->layout.bones[1], "Lid");
    CHECK_EQ(moving->layout.bones[3], "lid#3");

    animation::Thing chest(moving->named);
    CHECK(Near(PlacesOf(*moving, &chest)[2].move, 10, 5, 0));
    REQUIRE(chest.Play("open"));
    CHECK(chest.Step(100));
    CHECK(chest.Step(101));
    REQUIRE(chest.Passed().size() == 1);
    CHECK_EQ(moving->named->At(0).TextKeys()[chest.Passed()[0].key].text, "Sound: creak");
    std::vector<core::Placement> places = PlacesOf(*moving, &chest);
    REQUIRE(places.size() == 4);
    CHECK(Near(places[0].move, 0, 0, 0));
    CHECK(Near(places[1].move, 10, 0, 10));
    CHECK(Near(places[2].move, 10, 5, 10));
    CHECK(Near(places[3].move, 0, 0, 7)); // The other one of that name stays.
    CHECK(chest.Step(103));
    CHECK_EQ(chest.Ended().size(), 1u);
    CHECK(Near(PlacesOf(*moving, &chest)[2].move, 10, 5, 20));
    CHECK(Near(PlacesOf(*moving, static_cast<const animation::Thing*>(nullptr))[2].move, 10, 5, 0));
}

TEST_CASE("moving-models: the list of the file says which node a name is")
{
    Chest m;
    m.lid.name = "Part";
    m.same.name = "Part";
    ObjectPalette& palette = m.Add<ObjectPalette>(Kind::NiDefaultAVObjectPalette);
    palette.objects = m.List<PaletteEntry>({{"Part", Made::To<Placed>(3)}, {"Other name", Made::To<Placed>(2)}});
    const std::int32_t list = m.Last();
    const std::int32_t a = m.Place({0, 1, 0, 0}), b = m.Place({0, 0, 0, 3});
    m.Manage(m.scene, {m.NamedOne("Idle", 1, 0, {Made::Target("Part", a), Made::Target("Other name", b)})}, list);
    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->named);
    CHECK(report.IsWhole());
    animation::Thing thing(moving->named);
    thing.Play("Idle");
    thing.Step(0);
    const auto places = PlacesOf(*moving, &thing);
    CHECK(Near(places[1].move, 10, 0, 0));
    CHECK(Near(places[2].move, 10, 0, 3));
    CHECK(Near(places[3].move, 1, 0, 0));
}

TEST_CASE("moving-models: what cannot be taken is counted by its kind")
{
    Chest m;
    const std::int32_t good = m.Place({0, 1, 0, 0});
    m.Add<LookAtInterpolator>(Kind::NiLookAtInterpolator);
    const std::int32_t look = m.Last();
    m.Add<BlendTransform>(Kind::NiBlendTransformInterpolator);
    const std::int32_t blend = m.Last();
    m.Manage(m.scene, {m.NamedOne("Idle", 1, 1,
                                  {Made::Target("Lid", good), Made::Target("Lid", look), Made::Target("Knob", look),
                                   Made::Target("Knob", blend), Made::Target("Gone", good), Made::Target("LID", good),
                                   Made::Target("Lid", m.Number({0, 1}), "NiVisController")})});
    m.Control<LookAtController>(m.knob, Kind::NiLookAtController, 8);
    m.Control<Controller>(m.knob, Kind::NiPSysUpdateCtlr, 8);
    m.Control<SingleController>(m.knob, Kind::NiTransformController, 8);
    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->named);
    CHECK_EQ(moving->named->At(0).TrackCount(), 1u);
    CHECK(!report.IsWhole() && report.faults.empty());
    CHECK_EQ(CountOf(report, "NiLookAtInterpolator", Why::NotTaken), 2u);
    CHECK_EQ(CountOf(report, "NiBlendTransformInterpolator", Why::HoldsNoValue), 1u);
    CHECK_EQ(CountOf(report, "NiTransformController", Why::NotThere), 1u);
    CHECK_EQ(CountOf(report, "NiVisController", Why::NotThere), 1u);
    CHECK_EQ(CountOf(report, "NiTransformController for what is steered already", Why::NotTaken), 1u);
    CHECK_EQ(CountOf(report, "NiControllerSequence that goes to and fro", Why::NotTaken), 1u);
    CHECK_EQ(CountOf(report, "NiLookAtController", Why::NotTaken), 1u);
    CHECK_EQ(CountOf(report, "NiPSysUpdateCtlr", Why::HoldsNoValue), 1u);
    CHECK_EQ(CountOf(report, "NiTransformController", Why::HoldsNoValue), 1u);
    CHECK_EQ(report.leftOut.size(), 9u);
}

TEST_CASE("moving-models: the top of a thing keeps its own turn")
{
    for (const float far : {0.0f, 4.0f})
    {
        Chest m;
        m.Manage(m.scene, {m.NamedOne("Idle", 1, 0, {Made::Target("Scene", m.Place({0, 1, 2, 3, 1, 1 + far, 2, 3}))})});
        Report report;
        const auto moving = MovingOf(m.Done(), report);
        REQUIRE(moving && moving->named);
        animation::Thing thing(moving->named);
        thing.Play("Idle");
        thing.Step(0);
        thing.Step(0.5);
        CHECK(Near(PlacesOf(*moving, &thing)[0].move, 0, 0, 0));
        CHECK_EQ(CountOf(report, "NiControllerSequence that moves the top of its model", Why::NotTaken),
                 far > 0 ? 1u : 0u);
    }
}

TEST_CASE("moving-models: what each value steers, by its link and by its names")
{
    Chest m;
    MaterialProperty& material = m.GiveProperty<MaterialProperty>(m.lid, Kind::NiMaterialProperty);
    TexturingProperty& pictures = m.GiveProperty<TexturingProperty>(m.lid, Kind::NiTexturingProperty);
    const auto led = std::uint16_t{0x2C};
    m.Control<SingleController>(m.lid, Kind::NiVisController, led);
    m.Control<SingleController>(material, Kind::NiAlphaController, led);
    const std::int32_t alpha = m.Last();
    m.Control<ColorController>(material, Kind::NiMaterialColorController, led).color = 3;
    TextureMoveController& move = m.Control<TextureMoveController>(pictures, Kind::NiTextureTransformController, led);
    move.operation = 2;
    move.slot = 4;
    FlipController& flip = m.Control<FlipController>(pictures, Kind::NiFlipController, led);
    m.Add<SourceTexture>(Kind::NiSourceTexture).file = "fire1.dds";
    flip.textures = m.Links<SourceTexture>({m.Last(), -1});
    m.Control<EmitterController>(m.knob, Kind::NiPSysEmitterCtlr, led).modifier = "Box:0";
    m.Control<ParticleController>(m.knob, Kind::NiPSysGravityStrengthCtlr, led).modifier = "Pull:1";
    MorphController& morphs = m.Control<MorphController>(m.knob, Kind::NiGeomMorpherController, led);
    morphs.interpolators = m.Links<Interpolator>({-1, -1});
    m.Add<MorphData>(Kind::NiMorphData).morphs = m.List<Morph>({{"Base", {}, 0, {}}, {"Bent", {}, 0, {}}});
    morphs.data = Made::To<MorphData>(m.Last());

    m.Add<Vec3Interpolator>(Kind::NiPoint3Interpolator).value = {0.5f, 0.25f, 0};
    const std::int32_t colour = m.Last();
    SequenceTarget byLink = Made::Target("a name that is wrong", m.Number({0, 0.5f}), "NiAlphaController");
    byLink.controller = Made::To<Controller>(alpha);
    m.Manage(m.scene,
             {m.NamedOne("Idle", 1, 0,
                         {Made::Target("Lid", m.YesNo({{0, 0}}), "NiVisController"), byLink,
                          Made::Target("Lid", colour, "NiMaterialColorController", "NiMaterialProperty", "SELF_ILLUM"),
                          Made::Target("Lid", m.Number({0, 3}), "NiTextureTransformController", "NiTexturingProperty",
                                       "0-4-TT_ROTATE"),
                          Made::Target("Lid", m.Number({0, 1}), "NiFlipController", "NiTexturingProperty", "0"),
                          Made::Target("Knob", m.Number({0, 9}), "NiPSysEmitterCtlr", "", "Box:0", "BirthRate"),
                          Made::Target("Knob", m.YesNo({{0, 1}}), "NiPSysEmitterCtlr", "", "Box:0", "EmitterActive"),
                          Made::Target("Knob", m.Number({0, 8}), "NiPSysGravityStrengthCtlr", "", "Pull:1"),
                          Made::Target("Knob", m.Number({0, 0.75f}), "NiGeomMorpherController", "", "", "Bent")})});
    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->named);
    CHECK(report.IsWhole() && report.leftOut.empty() && !moving->movers);
    CHECK_EQ(moving->named->At(0).TrackCount(), 9u);
    const std::vector<Steered>& values = moving->values;
    REQUIRE(values.size() == 10 && moving->layout.values.size() == 10);
    animation::Thing thing(moving->named);
    thing.Play("Idle");
    thing.Step(0);
    std::vector<animation::Value> now(values.size());
    thing.Values(now.data(), now.size());
    struct Wanted
    {
        std::uint32_t node;
        Steers steers;
        std::uint32_t which, slot;
        float number;
        const Named* on;
    };
    const Wanted wanted[] = {{1, Steers::Shown, 0, 0, 0, &m.lid},
                             {1, Steers::SeeThrough, 0, 0, 0.5f, &material},
                             {1, Steers::Colour, COLOUR_GLOW, 0, 0, &material},
                             {1, Steers::PicturePlace, animation::PicturePlace::Turned, 4, 3, &pictures},
                             {1, Steers::Picture, 0, 0, 1, &pictures},
                             {2, Steers::Particles, 0, 0, 9, &m.knob},
                             {2, Steers::Particles, 0, 0, 0, &m.knob},
                             {2, Steers::Particles, 0, 0, 8, &m.knob},
                             {2, Steers::ShapeShare, 0, 0, 0, &m.knob},
                             {2, Steers::ShapeShare, 1, 0, 0.75f, &m.knob}};
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        CHECK_EQ(values[i].node, wanted[i].node);
        CHECK(values[i].steers == wanted[i].steers);
        CHECK_EQ(values[i].which, wanted[i].which);
        CHECK_EQ(values[i].slot, wanted[i].slot);
        CHECK(values[i].on == wanted[i].on);
        if (now[i].sort == animation::Value::Sort::Number)
            CHECK_EQ(now[i].number, wanted[i].number);
    }
    CHECK(now[0].sort == animation::Value::Sort::YesNo && !now[0].yes);
    CHECK_EQ(now[2].point.y, 0.25f);
    CHECK(now[6].yes);
    CHECK(now[8].sort == animation::Value::Sort::Nothing);
    CHECK(values[4].pictures == std::vector<std::string>({"fire1.dds", ""}));
    CHECK(values[7].controller == Kind::NiPSysGravityStrengthCtlr);
    CHECK_EQ(values[7].target.which, "Pull:1");

    // The knob hangs on the lid, so it goes with it.
    CHECK(SeenOf(*moving, nullptr) == std::vector<bool>({true, true, true, true}));
    CHECK(SeenOf(*moving, now.data()) == std::vector<bool>({true, false, false, true}));
}

TEST_CASE("moving-models: what moves by itself, by its flags")
{
    Chest m;
    const std::int32_t place = m.Place({0, 0, 0, 0, 2, 4, 0, 0});
    const auto control = [&](Placed& on, int flags, float phase)
    {
        SingleController& c =
            m.Control<SingleController>(on, Kind::NiTransformController, static_cast<std::uint16_t>(flags), 0, 2);
        c.interpolator = Made::To<Interpolator>(place);
        c.phase = phase;
    };
    control(m.scene, 0x8, 0.5f); // Again and again.
    control(m.lid, 0xC, 0);      // Once.
    control(m.knob, 0x5, 0);     // Once, since its start.
    control(m.same, 0xA, 0);     // To and fro.
    control(m.same, 0x2C, 0);    // Led by a named animation.
    control(m.same, 0x18, 0);    // With a flag that nobody knows.
    m.Control<SingleController>(m.same, Kind::NiVisController, 0x8, 0, 2).interpolator =
        Made::To<Interpolator>(m.YesNo({{0, 1}, {1, 0}}));
    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->movers);
    CHECK(!moving->named);
    CHECK_EQ(CountOf(report, "NiTransformController with a flag that is not known", Why::NotTaken), 1u);
    CHECK_EQ(report.leftOut.size(), 1u);
    const animation::MoverList& list = *moving->movers;
    REQUIRE(list.Count() == 6 && moving->moved.size() == 6);
    const std::uint32_t nodes[] = {0, 1, 2, 3, 3, NO_NODE};
    const animation::AtEnd ends[] = {animation::AtEnd::StartAgain, animation::AtEnd::Stay,
                                     animation::AtEnd::Stay,       animation::AtEnd::ThereAndBack,
                                     animation::AtEnd::StartAgain, animation::AtEnd::StartAgain};
    for (std::uint32_t i = 0; i < 6; ++i)
    {
        CHECK_EQ(moving->moved[i].node, nodes[i]);
        CHECK(list.At(i).controller.atEnd == ends[i]);
        CHECK_EQ(list.At(i).sinceStart, i == 2);
        CHECK_EQ(list.At(i).controller.phase, i == 0 ? 0.5 : 0.0);
    }
    CHECK_EQ(moving->moved[5].value, 0u);

    animation::Movers movers(moving->movers);
    movers.Step(3); // Own times 1.5, 2, none, 1.
    std::vector<core::Placement> places = PlacesOf(*moving, nullptr, &movers);
    CHECK(Near(places[0].move, 3, 0, 0));
    CHECK(Near(places[1].move, 7, 0, 0));
    CHECK(Near(places[2].move, 7, 5, 0)); // Not started: as the model has it.
    CHECK(!SeenOf(*moving, nullptr, &movers)[3]);
    movers.Start(2);
    movers.Step(3.5);
    movers.Step(4);
    CHECK(Near(PlacesOf(*moving, nullptr, &movers)[2].move, 1 + 4 + 1, 0, 0));
}

TEST_CASE("moving-models: a named animation counts more than what moves by itself")
{
    Chest m;
    m.Control<SingleController>(m.lid, Kind::NiTransformController, 0xC).interpolator =
        Made::To<Interpolator>(m.Place({0, 1, 1, 1}));
    m.Manage(m.scene, {m.NamedOne("Open", 1, 2, {Made::Target("Lid", m.Place({0, 2, 2, 2}))})});
    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->movers && moving->named);
    animation::Movers movers(moving->movers);
    animation::Thing thing(moving->named);
    movers.Step(0);
    CHECK(Near(PlacesOf(*moving, &thing, &movers)[1].move, 1, 1, 1));
    thing.Play("Open");
    thing.Step(0);
    CHECK(Near(PlacesOf(*moving, &thing, &movers)[1].move, 2, 2, 2));
}

namespace
{
// The one track of an animation file that holds only this interpolator.
std::shared_ptr<const animation::Animation> Alone(Made& m, std::int32_t interpolator, Report& report)
{
    m.NamedOne("It", 4, 2, {Made::Target("Bone", interpolator)}, "Root");
    const auto all = AnimationsOf(m.Done(), report);
    return all.empty() ? nullptr : all[0];
}
template <class T> T& Curve(Made& m, Kind kind, std::vector<float> floats, std::vector<std::int16_t> shorts)
{
    SplineData& data = m.Add<SplineData>(Kind::NiBSplineData);
    data.floats = m.List(std::move(floats));
    data.shorts = m.List(std::move(shorts));
    m.Add<SplineBasis>(Kind::NiBSplineBasisData).points = 4;
    T& from = m.Add<T>(kind);
    from.stop = 4;
    from.data = Made::To<SplineData>(m.Last() - 2);
    from.basis = Made::To<SplineBasis>(m.Last() - 1);
    return from;
}
} // namespace

TEST_CASE("moving-models: every form of a value")
{
    Report report;
    {
        // Packed: a place, a turn that is not there with either mark, and a size.
        for (const std::uint32_t none : {0xFFFFu, 0xFFFFFFFFu})
        {
            Made m;
            std::vector<std::int16_t> shorts{99};
            for (int i = 0; i < 4; ++i)
                shorts.insert(shorts.end(), {32767, 0, -32767});
            shorts.insert(shorts.end(), {32767, 32767, 32767, 32767});
            auto& from = Curve<PackedSplineTransform>(m, Kind::NiBSplineCompTransformInterpolator, {}, shorts);
            from.rotation = {0, 1, 0, 0};
            from.translationOffset = 1;
            from.rotationOffset = none;
            from.scaleOffset = 13;
            from.translationBias = 10;
            from.translationFactor = 2;
            from.scaleBias = 1;
            from.scaleFactor = 1;
            const auto it = Alone(m, m.Last(), report);
            REQUIRE(it && it->MovesBone(0));
            const animation::Pose pose = it->PoseAt(0, 1.7);
            CHECK(Near({pose.place.x, pose.place.y, pose.place.z}, 12, 10, 8));
            CHECK(pose.turn.x == 1 && pose.turn.w == 0);
            CHECK(std::fabs(pose.size - 2) < 1e-5f);
        }
    }
    {
        Made m;
        auto& from = Curve<SplineTransform>(m, Kind::NiBSplineTransformInterpolator,
                                            {7, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3}, {});
        from.translationOffset = 1;
        from.rotationOffset = from.scaleOffset = 0xFFFF;
        from.rotation = {Made::NOTHING, 0, 0, 0};
        from.scale = Made::NOTHING;
        const auto it = Alone(m, m.Last(), report);
        REQUIRE(it);
        const animation::Pose pose = it->PoseAt(0, 4);
        CHECK(Near({pose.place.x, pose.place.y, pose.place.z}, 1, 2, 3));
        CHECK(pose.hasPlace && !pose.hasSize);
    }
    {
        // Three angles, places with slopes, and sizes with tension, bias and continuity.
        Made m;
        TransformData& data = m.Add<TransformData>(Kind::NiTransformData);
        data.rotationCount = 1;
        data.rotationType = KeyType::Xyz;
        data.angles[2] = m.KeysOf<1>(KeyType::Linear, 2, {0, 0, 4, 3.14159265f});
        data.translations = m.KeysOf<3>(KeyType::Quadratic, 10, {0, 0, 0, 0, 9, 9, 9, 4, 0, 0, //
                                                                 4, 8, 0, 0, 4, 0, 0, 9, 9, 9});
        data.scales = m.KeysOf<1>(KeyType::Tbc, 5, {0, 1, 0, 0, 0, 1, 2, 0.5f, 0.5f, 0.25f, 4, 3, 0, 0, 0});
        TransformInterpolator& from = m.Add<TransformInterpolator>(Kind::NiTransformInterpolator);
        from.data = Made::To<TransformData>(m.Last() - 1);
        const auto it = Alone(m, m.Last(), report);
        REQUIRE(it);
        const animation::Pose pose = it->PoseAt(0, 2);
        CHECK(std::fabs(pose.turn.z - std::sqrt(0.5f)) < 1e-5f);
        CHECK(Near({pose.place.x, pose.place.y, pose.place.z}, 4, 0, 0));
        CHECK_EQ(it->PoseAt(0, 1).size, 2.0f);

        animation::AnimationData same;
        animation::PoseTrack track;
        track.size.kind = animation::KeyKind::Tcb;
        track.size.keys = {{0, 1, 0, 0, 0, 0, 0}, {1, 2, 0, 0, 0.5f, 0.25f, 0.5f}, {4, 3, 0, 0, 0, 0, 0}};
        same.end = 4;
        same.tracks.push_back({track, {"Bone", "", "", "", ""}, 0});
        std::string error;
        const auto wanted = animation::Animation::Make(same, error);
        REQUIRE(wanted.has_value());
        CHECK_EQ(it->PoseAt(0, 0.4).size, wanted->PoseAt(0, 0.4).size);
        CHECK_EQ(it->PoseAt(0, 2.4).size, wanted->PoseAt(0, 2.4).size);
    }
    {
        Made m;
        m.Add<Vec3Data>(Kind::NiPosData).keys = m.KeysOf<3>(KeyType::Linear, 4, {0, 0, 0, 0, 1, 0, 10, 0});
        m.Add<FloatData>(Kind::NiFloatData).keys = m.KeysOf<1>(KeyType::Linear, 2, {0, 0, 4, 1});
        PathInterpolator& from = m.Add<PathInterpolator>(Kind::NiPathInterpolator);
        from.path = Made::To<Vec3Data>(0);
        from.percent = Made::To<FloatData>(1);
        from.raw5 = 1;
        const auto it = Alone(m, m.Last(), report);
        REQUIRE(it && it->MovesBone(0));
        const animation::Pose pose = it->PoseAt(0, 1);
        CHECK(Near({pose.place.x, pose.place.y, pose.place.z}, 0, 2.5f, 0));
        CHECK(std::fabs(std::fabs(pose.turn.w) - 1) < 1e-5f); // Its y already points along the curve.
    }
    {
        Made m;
        auto& from = Curve<PackedSplineFloat>(m, Kind::NiBSplineCompFloatInterpolator, {}, {0, 0, 0, 0});
        from.bias = 0.5f;
        const auto it = Alone(m, m.Last(), report);
        REQUIRE(it);
        CHECK_EQ(it->NumberAt(0, 2).value_or(-1.0f), 0.5f);
        from.offset = 0xFFFF;
        from.value = 7;
        const auto fixed = AnimationsOf(m.Done(), report);
        REQUIRE(fixed.size() == 1);
        CHECK_EQ(fixed[0]->NumberAt(0, 2).value_or(-1.0f), 7.0f);
    }
    {
        Made m;
        const auto it = Alone(m, m.YesNo({}, 1), report);
        REQUIRE(it);
        CHECK(it->YesNoAt(0, 2).value_or(false));
        Made none;
        const auto nothing = Alone(none, none.YesNo({}, 2), report);
        REQUIRE(nothing);
        CHECK(!nothing->YesNoAt(0, 2).has_value());
    }
    CHECK(report.IsWhole() && report.leftOut.empty());
}

TEST_CASE("moving-models: one that misses nothing says what came and went")
{
    Chest m;
    m.Control<ParticleController>(m.knob, Kind::NiPSysModifierActiveCtlr, 0x2C).modifier = "Drag";
    const std::int32_t burst = m.YesNo({{0, 0}, {0.4f, 1}, {0.5f, 0}, {1, 0}}, 2, Kind::NiBoolTimelineInterpolator);
    m.Manage(m.scene,
             {m.NamedOne("Idle", 1, 2, {Made::Target("Knob", burst, "NiPSysModifierActiveCtlr", "", "Drag")})});
    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->named);
    animation::Thing thing(moving->named);
    animation::Value value;
    thing.Play("Idle");
    bool said[3];
    int i = 0;
    for (const double clock : {0.0, 0.7, 0.8})
    {
        thing.Step(clock);
        thing.Values(&value, 1);
        said[i++] = value.yes;
    }
    CHECK(!said[0] && said[1] && !said[2]);
}

TEST_CASE("moving-models: old files name the keys")
{
    Chest m;
    m.model.version = Version(4, 2, 1, 0);
    m.Add<TransformData>(Kind::NiKeyframeData).translations = m.KeysOf<3>(KeyType::Linear, 4, {0, 3, 0, 0});
    const Link pose{m.Last()};
    m.Control<SingleController>(m.lid, Kind::NiKeyframeController, 0xC).data = pose;
    m.Add<VisibilityKeys>(Kind::NiVisData).keys = m.List<ByteKey>({{0, 0}});
    const Link seen{m.Last()};
    m.Control<SingleController>(m.lid, Kind::NiVisController, 0xC).data = seen;
    m.NamedOne("Old", 1, 0, {});
    m.Manage(m.scene, {m.Last()});
    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->movers);
    CHECK(!moving->named);
    CHECK_EQ(CountOf(report, "NiControllerSequence", Why::NotTaken), 1u);
    animation::Movers movers(moving->movers);
    movers.Step(0);
    CHECK(Near(PlacesOf(*moving, nullptr, &movers)[1].move, 3, 0, 0));
    CHECK(!SeenOf(*moving, nullptr, &movers)[1]);
}

TEST_CASE("moving-models: damaged values are refused with the place, and the rest stays")
{
    Chest m;
    auto& curve = Curve<PackedSplineTransform>(m, Kind::NiBSplineCompTransformInterpolator, {}, {1, 2, 3, 4, 5});
    curve.rotationOffset = 0xFFFF;
    curve.scaleOffset = 0xFFFF; // The place needs 12 numbers and there are 5.
    const std::int32_t cut = m.Last();
    const std::int32_t mixed = m.Place({1, 0, 0, 0, 0, 0, 0, 0}), good = m.Place({0, 1, 0, 0});
    m.Manage(m.scene, {m.NamedOne("Bad", 1, 2, {Made::Target("Lid", mixed)}),
                       m.NamedOne("Good", 1, 2, {Made::Target("Lid", cut), Made::Target("Knob", good)})});
    for (const std::int32_t from : {cut, mixed, good})
        m.Control<SingleController>(m.same, Kind::NiTransformController, 0xC).interpolator =
            Made::To<Interpolator>(from);
    m.Control<SingleController>(m.same, Kind::NiTransformController, 0xC, 0, std::numeric_limits<float>::infinity())
        .interpolator = Made::To<Interpolator>(good);
    m.Control<SingleController>(m.same, Kind::NiVisController, 0xC).interpolator = Made::To<Interpolator>(good);
    Report report;
    const auto moving = MovingOf(m.Done(), report);
    REQUIRE(moving && moving->named && moving->movers);
    CHECK_EQ(moving->named->Count(), 1u);
    CHECK_EQ(moving->named->At(0).Name(), "Good");
    CHECK_EQ(moving->named->At(0).TrackCount(), 1u);
    CHECK_EQ(moving->movers->Count(), 1u);
    CHECK_EQ(moving->moved.size(), 1u);
    CHECK(!report.IsWhole());
    const char* const faults[] = {"NiTransformController of \"lid#3\": a curve that is not whole",
                                  "NiVisController of \"lid#3\": a value of another sort",
                                  "\"Bad\": track 0: ",
                                  "\"Good\", \"Lid\": a curve that is not whole",
                                  "NiTransformController of \"lid#3\": track 0: ",
                                  "NiTransformController of \"lid#3\": numbers that are not finite"};
    REQUIRE(report.faults.size() == 6);
    for (std::size_t i = 0; i < 6; ++i)
        if (report.faults[i].compare(0, std::string(faults[i]).size(), faults[i]) != 0)
            CHECK_EQ(report.faults[i], faults[i]);
}

TEST_CASE("moving-models: an animation file on a skeleton")
{
    Made file;
    const std::int32_t arm = file.Place({0, 1, 0, 0, 1, 3, 0, 0}), root = file.Place({0, 0, 0, 0, 1, 0, 50, 0});
    const std::int32_t mouth = file.Number({0, 0.25f});
    file.NamedOne("Forward", 1, 0,
                  {Made::Target("Bip01", root), Made::Target("Arm", arm), Made::Target("Tail", arm),
                   Made::Target("Head", mouth, "NiGeomMorpherController", "", "", "Open"),
                   Made::Target("Head", mouth, "NiGeomMorpherController", "", "", "Bite")},
                  "Bip01");
    Report report;
    const auto all = AnimationsOf(file.Done(), report);
    REQUIRE(all.size() == 1);
    CHECK(report.IsWhole());

    Made skeleton;
    skeleton.AddNode("Bip01", {1});
    skeleton.AddNode("Arm");
    Report ofSkeleton, ofHead;
    const auto bones = MovingOf(skeleton.Done(), ofSkeleton);
    Made face;
    Node& head = face.AddNode("Head");
    MorphController& morphs = face.Control<MorphController>(head, Kind::NiGeomMorpherController, 0x2C);
    face.Add<MorphData>(Kind::NiMorphData).morphs = face.List<Morph>({{"Base", {}, 0, {}}, {"Open", {}, 0, {}}});
    morphs.data = Made::To<MorphData>(face.Last());
    const auto parts = MovingOf(face.Done(), ofHead);
    REQUIRE(bones && parts);

    animation::Layout layout = bones->layout;
    layout.values.insert(layout.values.end(), parts->layout.values.begin(), parts->layout.values.end());
    Report missing;
    CountMissing(*all[0], layout, missing);
    CHECK_EQ(CountOf(missing, "NiTransformController", Why::NotThere), 1u);
    CHECK_EQ(CountOf(missing, "NiGeomMorpherController", Why::NotThere), 1u);
    CHECK_EQ(missing.leftOut.size(), 2u);

    animation::Player player;
    const animation::Id walk = player.Add(animation::Bind(all[0], layout));
    player.Start(walk);
    player.Step(0);
    player.Step(0.5);
    CHECK(std::fabs(player.TakeRoot().y - 25) < 1e-4f);
    std::vector<animation::Pose> poses(layout.bones.size());
    player.Poses(poses.data(), poses.size());
    CHECK(Near(PlacesOf(*bones, poses.data())[1].move, 2, 0, 0));
}

TEST_CASE("moving-models: the shapes of a surface")
{
    Made m;
    Shape& shape = m.Add<Shape>(Kind::NiTriShape);
    shape.name = "Bow";
    MorphController& morphs = m.Control<MorphController>(shape, Kind::NiGeomMorpherController, 0x2C);
    TrianglesData& mesh = m.Add<TrianglesData>(Kind::NiTriShapeData);
    mesh.vertexCount = 3;
    mesh.triangles = m.List<Triangle>({{0, 1, 2}});
    shape.data = Made::To<ShapeData>(m.Last());
    MorphData& data = m.Add<MorphData>(Kind::NiMorphData);
    data.relative = 1;
    data.morphs = m.List<Morph>({{"Base", {}, 0, m.List<Vec3>({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}})},
                                 {"Bent", {}, 0, m.List<Vec3>({{0, 0, 2}, {0, 0, 0}, {0, 0, 0}})}});
    Report report;
    CHECK(!SurfaceShapes(m.Done(), shape, report)); // The controller has no data yet.
    morphs.data = Made::To<MorphData>(m.Last());
    const auto shapes = SurfaceShapes(m.Done(), shape, report);
    REQUIRE(shapes);
    CHECK(report.IsWhole() && shapes->Count() == 2 && shapes->Points() == 3);
    animation::ShapedSurface surface(shapes);
    surface.SetShare(1, 0.5f);
    animation::Vec3 points[3], ways[3];
    REQUIRE(surface.AddUp(points, ways));
    CHECK(points[0].z == 1 && points[1].x == 1);
    CHECK(ways[0].z > 0);

    data.relative = 0;
    CHECK(!SurfaceShapes(m.Done(), shape, report));
    CHECK_EQ(CountOf(report, "NiMorphData", Why::NotTaken), 1u);
    data.relative = 1;
    mesh.vertexCount = 4;
    CHECK(!SurfaceShapes(m.Done(), shape, report));
    mesh.vertexCount = 3;
    mesh.triangles = m.List<Triangle>({{0, 1, 3}});
    CHECK(!SurfaceShapes(m.Done(), shape, report));
    REQUIRE(report.faults.size() == 2);
    CHECK_EQ(report.faults[1], "the shapes of \"Bow\": they do not fit together");
}

TEST_CASE("moving-models: part of the way goes the short way round")
{
    const float half = std::sqrt(0.5f);
    const core::Placement from{core::ToMatrix({1, 0, 0, 0}), {0, 0, 0}, 1};
    const core::Placement to{core::ToMatrix({half, 0, 0, half}), {4, 8, 0}, 3};
    const core::Placement middle = Between(from, to, 0.5f);
    CHECK(Near(middle.move, 2, 4, 0));
    CHECK_EQ(middle.size, 2);
    CHECK(Near(middle.turn * core::Point3{1, 0, 0}, half, half, 0));
    CHECK(Near(Between(from, to, 1).turn * core::Point3{1, 0, 0}, 0, 1, 0));
    // From 100 degrees to -100 it goes by the far side.
    const float w = 0.6427876f, z = 0.7660444f;
    const core::Placement left{core::ToMatrix({w, 0, 0, z}), {}, 1}, right{core::ToMatrix({w, 0, 0, -z}), {}, 1};
    CHECK(Near(Between(left, right, 0.5f).turn * core::Point3{1, 0, 0}, -1, 0, 0));
}

TEST_CASE("moving-models: a model without anything is only its tree")
{
    Report report;
    const auto nothing = MovingOf(Model(), report);
    REQUIRE(nothing);
    CHECK(nothing->tree.nodes.empty() && !nothing->named && !nothing->movers && report.IsWhole());
    CHECK(PlacesOf(*nothing, static_cast<const animation::Pose*>(nullptr)).empty());
    Chest m;
    const auto still = MovingOf(m.Done(), report);
    REQUIRE(still);
    CHECK_EQ(still->tree.nodes.size(), 4u);
    CHECK(report.leftOut.empty());
}
