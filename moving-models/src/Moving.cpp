#include "septim/moving-models/Moving.h"

#include "Tracks.h"

#include "septim/core/Turn.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace septim::moving_models
{
using namespace models;
namespace
{
// Controller::flags, see FORMAT.md.
constexpr std::uint16_t FLAG_SINCE_START = 0x1, FLAG_ON = 0x8, FLAG_LED = 0x20;
constexpr std::uint16_t AT_END_SHIFT = 1, AT_END_MASK = 3;
constexpr std::uint16_t FLAGS_KNOWN = 0x2F;
constexpr std::uint32_t OFTEN = 0, TO_AND_FRO = 1; // Sequence::cycle, and the same in the flags.

using Why = LeftOut::Why;

// As `animation` compares names.
std::string Lowered(std::string text)
{
    for (char& c : text)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return text;
}
std::string KeyOf(const animation::Target& target)
{
    std::string key;
    for (const std::string* part : {&target.node, &target.property, &target.controller, &target.which, &target.part})
        key += Lowered(*part) + '\0';
    return key;
}
std::string Quoted(Text name) { return "\"" + std::string(name) + "\""; }

bool IsPose(const animation::Track& track)
{
    return std::holds_alternative<animation::PoseTrack>(track) || std::holds_alternative<animation::PathTrack>(track);
}
bool Fits(Steers steers, const animation::Track& track)
{
    const bool yesNo = std::holds_alternative<animation::YesNoTrack>(track);
    const bool number = std::holds_alternative<animation::Channel<float>>(track);
    switch (steers)
    {
    case Steers::Shown:
        return yesNo;
    case Steers::Colour:
        return std::holds_alternative<animation::Channel<animation::Vec3>>(track);
    case Steers::Particles:
        return yesNo || number;
    default:
        return number;
    }
}

// The frame of an animation, without its tracks. False for one that this part does not take.
bool TakeFrame(const Model& model, const Sequence& from, animation::AnimationData& to, Report& report)
{
    // Those say neither where they begin and end nor how they go on.
    if (model.version <= Version(10, 1, 0, 0))
    {
        report.Add(NameOf(from.kind), Why::NotTaken);
        return false;
    }
    to.name = std::string(from.name);
    to.begin = from.start;
    to.end = from.stop;
    to.speed = from.frequency;
    to.loops = from.cycle == OFTEN || from.cycle == TO_AND_FRO;
    if (from.cycle == TO_AND_FRO)
        report.Add("NiControllerSequence that goes to and fro", Why::NotTaken);
    to.root = std::string(from.rootName);
    if (const TextKeys* texts = model.Get(from.textKeys))
        for (const TextKey& key : texts->keys)
            to.textKeys.push_back({key.time, std::string(key.text)});
    return true;
}

// The track of one target. Nothing when it has none, and the report says why.
std::optional<animation::Track> Take(const Model& model, const Sequence& sequence, const SequenceTarget& target,
                                     Report& report)
{
    const Interpolator* const from = model.Get(target.interpolator);
    animation::Track track;
    switch (TrackOf(model, from, track))
    {
    case Taken::Yes:
        return track;
    case Taken::NoValue:
        report.Add(from ? NameOf(from->kind) : target.controllerKind, Why::HoldsNoValue);
        break;
    case Taken::NotTaken:
        report.Add(NameOf(from->kind), Why::NotTaken);
        break;
    case Taken::Damaged:
        report.faults.push_back(Quoted(sequence.name) + ", " + Quoted(target.node) + ": a curve that is not whole");
        break;
    }
    return std::nullopt;
}

std::shared_ptr<const animation::Animation> Make(const animation::AnimationData& data, const std::string& name,
                                                 Report& report)
{
    std::string error;
    if (std::optional<animation::Animation> made = animation::Animation::Make(data, error))
        return std::make_shared<const animation::Animation>(std::move(*made));
    report.faults.push_back(name + ": " + error);
    return nullptr;
}

// Puts a MovingModel together.
class Maker
{
public:
    Maker(const Model& m, MovingModel& to, Report& r) : model(m), made(to), report(r) {}

    void All()
    {
        made.tree = TreeOf(model);
        NameBones();
        for (std::uint32_t n = 0; n < made.tree.nodes.size(); ++n)
        {
            const Placed& placed = *made.tree.nodes[n].placed;
            Chain(placed, n);
            for (const LinkTo<Property> link : placed.properties)
                if (const Property* property = model.Get(link))
                    Chain(*property, n);
        }
        // They name the values, so all of those have to be there.
        std::vector<std::shared_ptr<const animation::Animation>> named;
        for (const ControllerManager* manager : managers)
            for (const LinkTo<Sequence> link : manager->sequences)
                if (const Sequence* sequence = model.Get(link))
                    if (auto animation = NamedOne(*sequence, model.Get(manager->palette)))
                        named.push_back(std::move(animation));
        if (!named.empty())
            made.named = animation::NamedAnimations::Make(named, made.layout);
        MakeMovers();
    }

private:
    void NameBones()
    {
        std::unordered_set<std::string> used;
        for (std::uint32_t n = 0; n < made.tree.nodes.size(); ++n)
        {
            std::string name = made.tree.nodes[n].name;
            if (name.empty() || !used.insert(Lowered(name)).second)
            {
                name += "#" + std::to_string(n);
                while (!used.insert(Lowered(name)).second)
                    name += "#";
            }
            numbers.emplace(Lowered(name), n);
            made.layout.bones.push_back(std::move(name));
        }
    }

    // ---- What the controllers of a node or property change ----

    void Chain(const Named& on, std::uint32_t node)
    {
        for (const Controller* c = model.Get(on.controller); c && seen.insert(c).second; c = model.Get(c->next))
            One(*c, on, node);
    }

    void One(const Controller& c, const Named& on, std::uint32_t node)
    {
        if (const auto* manager = As<ControllerManager>(&c))
            return managers.push_back(manager);
        if (const auto* morphs = As<MorphController>(&c))
            return Shares(*morphs, on, node);
        if (const auto* emitter = As<EmitterController>(&c))
        {
            Value(c, on, node, Steers::Particles, 0, 0, std::string(emitter->modifier), "BirthRate", emitter);
            animation::Track track;
            const Taken taken = TrackOf(model, model.Get(emitter->visibility), track);
            return Value(c, on, node, Steers::Particles, 0, 0, std::string(emitter->modifier), "EmitterActive", taken,
                         std::move(track));
        }
        if (const auto* particles = As<ParticleController>(&c))
            return Value(c, on, node, Steers::Particles, 0, 0, std::string(particles->modifier), "", particles);
        const auto* const single = As<SingleController>(&c);
        switch (c.kind)
        {
        case Kind::NiTransformController:
        case Kind::NiKeyframeController:
        {
            animation::Track track;
            const Taken taken = TrackOf(model, *single, track);
            return AddMover(c, {node, NO_VALUE}, taken, std::move(track), IsPose(track));
        }
        case Kind::NiVisController:
            return Value(c, on, node, Steers::Shown, 0, 0, "", "", single);
        case Kind::NiAlphaController:
            return Value(c, on, node, Steers::SeeThrough, 0, 0, "", "", single);
        case Kind::NiMaterialColorController:
        {
            // The names are those in the animations of the game, which have none for the second.
            static constexpr std::array<const char*, 4> NAMES{"AMB", "1", "SPEC", "SELF_ILLUM"};
            const std::uint32_t part = static_cast<const ColorController&>(c).color;
            if (part < NAMES.size())
                return Value(c, on, node, Steers::Colour, part, 0, NAMES[part], "", single);
            break;
        }
        case Kind::NiTextureTransformController:
        {
            static constexpr std::array<const char*, 5> NAMES{"TT_TRANSLATE_U", "TT_TRANSLATE_V", "TT_ROTATE", "3",
                                                              "4"}; // The last two as above.
            const auto& move = static_cast<const TextureMoveController&>(c);
            if (move.operation < NAMES.size() && move.shaderMap == 0)
                return Value(c, on, node, Steers::PicturePlace, move.operation, move.slot,
                             "0-" + std::to_string(move.slot) + "-" + NAMES[move.operation], "", single);
            break;
        }
        case Kind::NiFlipController:
        {
            const auto& flip = static_cast<const FlipController&>(c);
            Value(c, on, node, Steers::Picture, 0, flip.slot, std::to_string(flip.slot), "", single);
            for (const LinkTo<SourceTexture> link : flip.textures)
            {
                const SourceTexture* const picture = model.Get(link);
                made.values.back().pictures.emplace_back(picture ? picture->file : Text());
            }
            return;
        }
        case Kind::NiMultiTargetTransformController: // Only says which nodes the named animations move.
            return;
        case Kind::NiPSysUpdateCtlr:
        case Kind::NiPSysResetOnLoopCtlr:
        case Kind::NiBSBoneLODController:
        case Kind::NiBoneLODController:
        case Kind::bhkBlendController:
            return report.Add(NameOf(c.kind), Why::HoldsNoValue);
        default:
            break;
        }
        report.Add(NameOf(c.kind), Why::NotTaken);
    }

    void Shares(const MorphController& c, const Named& on, std::uint32_t node)
    {
        const MorphData* const data = model.Get(c.data);
        const std::size_t count = std::max<std::size_t>(c.interpolators.size(), data ? data->morphs.size() : 0);
        for (std::size_t i = 0; i < count; ++i)
        {
            const Morph* const morph = data && i < data->morphs.size() ? &data->morphs[i] : nullptr;
            animation::Track track;
            Taken taken = Taken::NoValue;
            if (i < c.interpolators.size())
                taken = TrackOf(model, model.Get(c.interpolators[i]), track);
            else if (morph && morph->keys.count > 0) // Files up to 10.1.0.0.
            {
                track = NumbersOf(morph->keys);
                taken = Taken::Yes;
            }
            Value(c, on, node, Steers::ShapeShare, static_cast<std::uint32_t>(i), 0, "",
                  morph ? std::string(morph->name) : std::string(), taken, std::move(track));
        }
    }

    void Value(const Controller& c, const Named& on, std::uint32_t node, Steers steers, std::uint32_t which,
               std::uint32_t slot, std::string name, std::string part, const SingleController* single)
    {
        animation::Track track;
        const Taken taken = TrackOf(model, *single, track);
        Value(c, on, node, steers, which, slot, std::move(name), std::move(part), taken, std::move(track));
    }
    void Value(const Controller& c, const Named& on, std::uint32_t node, Steers steers, std::uint32_t which,
               std::uint32_t slot, std::string name, std::string part, Taken taken, animation::Track track)
    {
        const auto number = static_cast<std::uint32_t>(made.values.size());
        Steered& value = made.values.emplace_back();
        value.target = {made.layout.bones[node], As<Property>(&on) ? std::string(NameOf(on.kind)) : std::string(),
                        std::string(NameOf(c.kind)), std::move(name), std::move(part)};
        value.node = node;
        value.steers = steers;
        value.which = which;
        value.slot = slot;
        value.controller = c.kind;
        value.on = &on;
        made.layout.values.push_back(value.target);
        byName.emplace(KeyOf(value.target), number);
        byController.emplace(std::pair{&c, Lowered(value.target.part)}, number);
        const bool fits = Fits(steers, track);
        AddMover(c, {NO_NODE, number}, taken, std::move(track), fits);
    }

    // ---- What moves by itself ----

    void AddMover(const Controller& c, const MovingModel::Moved& moved, Taken taken, animation::Track track, bool fits)
    {
        if ((c.flags & FLAG_LED) != 0) // It does what a named animation says.
            return;
        const std::string kind(NameOf(c.kind));
        if (taken == Taken::NoValue)
            return report.Add(kind, Why::HoldsNoValue);
        if (taken == Taken::NotTaken)
            return report.Add(kind, Why::NotTaken);
        const std::uint32_t node = moved.node != NO_NODE ? moved.node : made.values[moved.value].node;
        const std::string place = kind + " of " + Quoted(made.layout.bones[node]);
        if (taken == Taken::Damaged)
            return report.faults.push_back(place + ": a curve that is not whole");
        if (!fits)
            return report.faults.push_back(place + ": a value of another sort");
        if ((c.flags & ~FLAGS_KNOWN) != 0)
            report.Add(kind + " with a flag that is not known", Why::NotTaken);

        animation::Mover mover;
        mover.controller.begin = c.start;
        mover.controller.end = c.stop;
        mover.controller.speed = c.frequency;
        mover.controller.phase = c.phase;
        const std::uint32_t atEnd = c.flags >> AT_END_SHIFT & AT_END_MASK;
        mover.controller.atEnd = atEnd == OFTEN        ? animation::AtEnd::StartAgain
                                 : atEnd == TO_AND_FRO ? animation::AtEnd::ThereAndBack
                                                       : animation::AtEnd::Stay;
        mover.sinceStart = (c.flags & FLAG_SINCE_START) != 0 || (c.flags & FLAG_ON) == 0;
        movers.push_back({std::move(mover), moved, place});
        tracks.tracks.push_back({std::move(track), {}, 0});
    }

    void MakeMovers()
    {
        if (movers.empty())
            return;
        // All values in one, and only when one of them is damaged each by itself, to know which.
        std::string error;
        std::shared_ptr<const animation::Animation> all;
        if (std::optional<animation::Animation> whole = animation::Animation::Make(tracks, error))
            all = std::make_shared<const animation::Animation>(std::move(*whole));
        std::vector<animation::Mover> list;
        for (std::uint32_t i = 0; i < movers.size(); ++i)
        {
            Waiting& one = movers[i];
            one.mover.values = all;
            one.mover.track = i;
            if (!all)
            {
                animation::AnimationData alone;
                alone.tracks.push_back(std::move(tracks.tracks[i]));
                one.mover.values = Make(alone, one.place, report);
                one.mover.track = 0;
                if (!one.mover.values)
                    continue;
            }
            // It refuses all of them for the numbers of one.
            if (!animation::MoverList::Make({one.mover}))
            {
                report.faults.push_back(one.place + ": numbers that are not finite");
                continue;
            }
            list.push_back(one.mover);
            made.moved.push_back(one.moved);
        }
        if (!list.empty())
            made.movers = animation::MoverList::Make(std::move(list));
    }

    // ---- The named animations ----

    std::shared_ptr<const animation::Animation> NamedOne(const Sequence& from, const ObjectPalette* palette)
    {
        animation::AnimationData data;
        if (!TakeFrame(model, from, data, report))
            return nullptr;
        std::unordered_map<Text, std::uint32_t> inPalette;
        if (palette)
            for (const PaletteEntry& entry : palette->objects)
                if (const std::uint32_t node = made.tree.NumberOf(model.Get(entry.object)); node != NO_NODE)
                    inPalette.emplace(entry.name, node);
        std::unordered_set<std::string> steered;
        for (const SequenceTarget& target : from.targets)
        {
            std::optional<animation::Track> track = Take(model, from, target, report);
            if (!track)
                continue;
            const bool pose = IsPose(*track);
            const std::optional<animation::Target> to =
                pose ? BoneFor(target, inPalette) : ValueFor(target, inPalette, *track);
            if (!to)
                report.Add(target.controllerKind, Why::NotThere);
            else if (!steered.insert((pose ? "p" : "v") + KeyOf(*to)).second)
                report.Add(std::string(target.controllerKind) + " for what is steered already", Why::NotTaken);
            else
                data.tracks.push_back({std::move(*track), *to, target.priority});
        }
        // The files name the top of the model here, and `animation` leaves the root out of the pose. That is right: in
        // the game's files such a track stands still, and says another turn than the model has.
        const std::optional<std::uint32_t> root = NodeFor(from.rootName, inPalette);
        data.root = root ? made.layout.bones[*root] : std::string();
        auto animation = Make(data, Quoted(from.name), report);
        if (animation && animation->RootTrack() && Moves(*animation, *animation->RootTrack()))
            report.Add("NiControllerSequence that moves the top of its model", Why::NotTaken);
        return animation;
    }

    // Whether a track of a bone has another place or turn at one of some moments. Many have keys that are all the same.
    static bool Moves(const animation::Animation& a, std::size_t track)
    {
        constexpr int MOMENTS = 32;
        constexpr float NEAR_PLACE = 0.01f,
                        NEAR_TURN = 0.00001f; // Units, and what the cosine of half the angle misses.
        const animation::Pose first = a.PoseAt(track, a.Begin());
        for (int i = 1; i <= MOMENTS; ++i)
        {
            const animation::Pose p = a.PoseAt(track, a.Begin() + (a.End() - a.Begin()) * i / MOMENTS);
            const float cosine =
                p.turn.w * first.turn.w + p.turn.x * first.turn.x + p.turn.y * first.turn.y + p.turn.z * first.turn.z;
            if (std::fabs(p.place.x - first.place.x) + std::fabs(p.place.y - first.place.y) +
                        std::fabs(p.place.z - first.place.z) >
                    NEAR_PLACE ||
                1 - std::fabs(cosine) > NEAR_TURN)
                return true;
        }
        return false;
    }

    std::optional<std::uint32_t> NodeFor(Text name, const std::unordered_map<Text, std::uint32_t>& inPalette) const
    {
        if (const auto found = inPalette.find(name); found != inPalette.end())
            return found->second;
        if (const auto found = numbers.find(Lowered(std::string(name))); found != numbers.end())
            return found->second;
        return std::nullopt;
    }
    std::optional<animation::Target> BoneFor(const SequenceTarget& target,
                                             const std::unordered_map<Text, std::uint32_t>& inPalette) const
    {
        const std::optional<std::uint32_t> node = NodeFor(target.node, inPalette);
        if (!node)
            return std::nullopt;
        return animation::Target{made.layout.bones[*node], "", "", "", ""};
    }
    std::optional<animation::Target> ValueFor(const SequenceTarget& target,
                                              const std::unordered_map<Text, std::uint32_t>& inPalette,
                                              const animation::Track& track) const
    {
        std::uint32_t number = NO_VALUE;
        const Controller* const c = model.Get(target.controller);
        const auto linked = byController.find({c, Lowered(std::string(target.variable2))});
        if (c && linked != byController.end())
            number = linked->second;
        else if (const std::optional<std::uint32_t> node = NodeFor(target.node, inPalette))
        {
            const auto named = byName.find(
                KeyOf({made.layout.bones[*node], std::string(target.property), std::string(target.controllerKind),
                       std::string(target.variable1), std::string(target.variable2)}));
            if (named != byName.end())
                number = named->second;
        }
        if (number == NO_VALUE || !Fits(made.values[number].steers, track))
            return std::nullopt;
        return made.values[number].target;
    }

    struct Waiting
    {
        animation::Mover mover;
        MovingModel::Moved moved;
        std::string place;
    };

    const Model& model;
    MovingModel& made;
    Report& report;
    std::unordered_map<std::string, std::uint32_t> numbers; // Of nodes, by their name in the layout.
    std::unordered_set<const Controller*> seen;
    std::vector<const ControllerManager*> managers;
    std::unordered_map<std::string, std::uint32_t> byName;
    std::map<std::pair<const Controller*, std::string>, std::uint32_t> byController;
    std::vector<Waiting> movers;
    animation::AnimationData tracks; // Of the movers.
};

core::Placement With(core::Placement own, const animation::Pose& pose)
{
    if (pose.hasPlace)
        own.move = {pose.place.x, pose.place.y, pose.place.z};
    if (pose.hasTurn)
        own.turn = core::ToMatrix({pose.turn.w, pose.turn.x, pose.turn.y, pose.turn.z});
    if (pose.hasSize)
        own.size = pose.size;
    return own;
}

std::vector<core::Placement> Places(const MovingModel& moving, const animation::Pose* poses,
                                    const animation::Movers* movers)
{
    const std::vector<TreeNode>& nodes = moving.tree.nodes;
    std::vector<core::Placement> places(nodes.size());
    for (std::size_t n = 0; n < nodes.size(); ++n)
        places[n] = PlacementOf(nodes[n].place);
    for (std::uint32_t m = 0; movers && m < std::min(movers->Count(), moving.moved.size()); ++m)
        if (const std::uint32_t n = moving.moved[m].node; n != NO_NODE)
            if (const animation::MoverValue& value = movers->ValueOf(m);
                value.sort == animation::MoverValue::Sort::Bone)
                places[n] = With(places[n], value.bone);
    for (std::size_t n = 0; n < nodes.size(); ++n)
    {
        if (poses)
            places[n] = With(places[n], poses[n]);
        if (nodes[n].above != NO_NODE)
            places[n] = places[nodes[n].above] * places[n];
    }
    return places;
}
} // namespace

void Report::Add(std::string_view kind, LeftOut::Why why, std::uint32_t count)
{
    const auto place = std::lower_bound(leftOut.begin(), leftOut.end(), std::pair{kind, why},
                                        [](const LeftOut& a, const std::pair<std::string_view, LeftOut::Why>& b) {
                                            return std::pair{std::string_view(a.kind), a.why} < b;
                                        });
    if (place != leftOut.end() && place->kind == kind && place->why == why)
        place->count += count;
    else
        leftOut.insert(place, {std::string(kind), why, count});
}

bool Report::IsWhole() const
{
    return faults.empty() &&
           std::all_of(leftOut.begin(), leftOut.end(), [](const LeftOut& one) { return one.why == Why::HoldsNoValue; });
}

std::shared_ptr<const MovingModel> MovingOf(const Model& model, Report& report) noexcept
{
    try
    {
        auto made = std::make_shared<MovingModel>();
        Maker(model, *made, report).All();
        return made;
    }
    catch (const std::exception&)
    {
        return nullptr;
    }
}

core::Placement PlacementOf(const Transform& from)
{
    core::Placement to{};
    std::copy(std::begin(from.rotation.m), std::end(from.rotation.m), &to.turn.m[0][0]);
    to.move = {from.translation.x, from.translation.y, from.translation.z};
    to.size = from.scale;
    return to;
}

std::vector<core::Placement> PlacesOf(const MovingModel& moving, const animation::Thing* thing,
                                      const animation::Movers* movers)
{
    std::vector<animation::Pose> poses(moving.tree.nodes.size());
    if (thing)
        thing->Poses(poses.data(), poses.size());
    return Places(moving, poses.data(), movers);
}
std::vector<core::Placement> PlacesOf(const MovingModel& moving, const animation::Pose* poses)
{
    return Places(moving, poses, nullptr);
}

std::vector<bool> SeenOf(const MovingModel& moving, const animation::Value* values, const animation::Movers* movers)
{
    const std::vector<TreeNode>& nodes = moving.tree.nodes;
    std::vector<bool> seen(nodes.size());
    for (std::size_t n = 0; n < nodes.size(); ++n)
        seen[n] = !nodes[n].hidden;
    const auto say = [&](std::uint32_t value, bool yes)
    {
        if (value < moving.values.size() && moving.values[value].steers == Steers::Shown)
            seen[moving.values[value].node] = yes;
    };
    for (std::uint32_t m = 0; movers && m < std::min(movers->Count(), moving.moved.size()); ++m)
        if (movers->ValueOf(m).sort == animation::MoverValue::Sort::YesNo)
            say(moving.moved[m].value, movers->ValueOf(m).yes);
    for (std::uint32_t v = 0; values && v < moving.values.size(); ++v)
        if (values[v].sort == animation::Value::Sort::YesNo)
            say(v, values[v].yes);
    for (std::size_t n = 0; n < nodes.size(); ++n)
        if (nodes[n].above != NO_NODE && !seen[nodes[n].above])
            seen[n] = false;
    return seen;
}

core::Placement Between(const core::Placement& from, const core::Placement& to, float share)
{
    const core::Turn a = core::FromMatrix(from.turn), b = core::FromMatrix(to.turn);
    return {core::ToMatrix(core::Between(share, a, core::Dot(a, b) < 0 ? -b : b)),
            from.move + (to.move - from.move) * share, from.size + (to.size - from.size) * share};
}

std::vector<std::shared_ptr<const animation::Animation>> AnimationsOf(const Model& file, Report& report) noexcept
{
    std::vector<std::shared_ptr<const animation::Animation>> all;
    try
    {
        for (const Block* block : file.blocks)
        {
            const auto* const sequence = As<Sequence>(block);
            animation::AnimationData data;
            if (!sequence || !TakeFrame(file, *sequence, data, report))
                continue;
            for (const SequenceTarget& target : sequence->targets)
                if (std::optional<animation::Track> track = Take(file, *sequence, target, report))
                {
                    animation::Target to{std::string(target.node), "", "", "", ""};
                    if (!IsPose(*track))
                        to = {to.node, std::string(target.property), std::string(target.controllerKind),
                              std::string(target.variable1), std::string(target.variable2)};
                    data.tracks.push_back({std::move(*track), std::move(to), target.priority});
                }
            if (auto made = Make(data, Quoted(sequence->name), report))
                all.push_back(std::move(made));
        }
    }
    catch (const std::exception&)
    {
        all.clear();
    }
    return all;
}

void CountMissing(const animation::Animation& animation, const animation::Layout& layout, Report& report)
{
    std::unordered_set<std::string> bones, values;
    for (const std::string& bone : layout.bones)
        bones.insert(Lowered(bone));
    for (const animation::Target& target : layout.values)
        values.insert(KeyOf(target));
    for (std::size_t i = 0; i < animation.TrackCount(); ++i)
    {
        const animation::Target& target = animation.TargetOf(i);
        if (animation.MovesBone(i) ? bones.count(Lowered(target.node)) == 0 : values.count(KeyOf(target)) == 0)
            report.Add(animation.MovesBone(i) ? "NiTransformController" : target.controller, Why::NotThere);
    }
}

std::shared_ptr<const animation::Shapes> SurfaceShapes(const Model& model, const Shape& shape, Report& report) noexcept
{
    try
    {
        const MorphController* controller = nullptr;
        for (const Controller* c = model.Get(shape.controller); c && !controller; c = model.Get(c->next))
            controller = As<MorphController>(c);
        const MorphData* const data = controller ? model.Get(controller->data) : nullptr;
        const ShapeData* const mesh = model.Get(shape.data);
        if (!data || !mesh || data->morphs.empty())
            return nullptr;
        if (data->relative == 0 && data->morphs.size() > 1) // Whole shapes and not differences: not seen yet.
        {
            report.Add(NameOf(data->kind), Why::NotTaken);
            return nullptr;
        }
        std::vector<std::vector<animation::Vec3>> lists;
        for (const Morph& morph : data->morphs)
        {
            std::vector<animation::Vec3>& list = lists.emplace_back();
            list.reserve(morph.vectors.size());
            for (const Vec3& v : morph.vectors)
                list.push_back(PointOf(v));
        }
        std::vector<Triangle> triangles;
        if (const auto* strips = As<StripsData>(mesh))
            triangles = TrianglesOf(strips->lengths, strips->points);
        else if (const auto* list = As<TrianglesData>(mesh))
            triangles.assign(list->triangles.begin(), list->triangles.end());
        std::vector<animation::Shapes::Triangle> corners;
        corners.reserve(triangles.size());
        for (const Triangle& t : triangles)
            corners.push_back({t.a, t.b, t.c});
        auto made =
            lists.front().size() == mesh->vertexCount ? animation::Shapes::Make(lists, std::move(corners)) : nullptr;
        if (!made)
            report.faults.push_back("the shapes of " + Quoted(shape.name) + ": they do not fit together");
        return made;
    }
    catch (const std::exception&)
    {
        return nullptr;
    }
}

} // namespace septim::moving_models
