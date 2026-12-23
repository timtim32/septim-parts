// Reads an effect from the JSON of the describing side (effect.json): a Description, and the values that change over
// time.
#ifndef SEPTIM_PARTICLES_TOOLS_EFFECT_FILE_H
#define SEPTIM_PARTICLES_TOOLS_EFFECT_FILE_H

#include "Geometry.h"
#include "Json.h"
#include "septim/particles/Effect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace effect_file
{
using json::Value;
using namespace septim::particles;

inline Place PlaceOf(const Value& v)
{
    Place p;
    const Value &at = v["at"], &turned = v["turned"];
    for (std::size_t i = 0; i < 3 && i < at.list.size(); ++i)
        p.at[i] = at.list[i].number;
    for (std::size_t i = 0; i < 9 && i < turned.list.size(); ++i)
        p.turned[i] = turned.list[i].Float();
    if (v["scale"].kind == Value::Kind::Number)
        p.scale = v["scale"].Float();
    return p;
}

// A value of one system that changes. The game works these out itself; here the tool does.
struct Changing
{
    std::size_t system = 0;
    float SourceNumbers::* number = nullptr; // Of the source,
    std::vector<std::size_t> rules;          // or of these rules: the strength, or whether they are on.
    bool isSwitch = false;
    std::vector<TimedValue> values;
    double begin = 0, end = 1;
    bool once = false;

    float At(double clock) const
    {
        if (!once && end > begin)
        {
            clock = std::fmod(clock - begin, end - begin);
            clock = begin + (clock < 0 ? clock + end - begin : clock);
        }
        for (std::size_t i = values.size(); i-- > 0;)
            if (clock >= values[i].moment)
            {
                if (isSwitch || i + 1 == values.size())
                    return values[i].value;
                const TimedValue &a = values[i], &b = values[i + 1];
                return a.value + (b.value - a.value) * static_cast<float>((clock - a.moment) / (b.moment - a.moment));
            }
        return values.empty() ? 0 : values.front().value;
    }
};

// What the game tells the part before a step: NAME.told.json of the describing side.
struct Told
{
    double moment = 0; // The end of the step that it is for.
    std::size_t system = 0;
    enum class What
    {
        Timeline, // Or none, when nothing plays any more.
        SystemPlace,
        SourcePlace,
        SourceNumber,
        RulePlace,
        RuleStrength,
        RuleOn
    };
    What what = What::Timeline;
    std::vector<std::size_t> rules;
    float SourceNumbers::* number = nullptr;
    Place place;
    float value = 0;
    std::shared_ptr<const Timeline> births;
    double at = 0;
    bool byTheClock = false; // Then where it begins is up to chance.
};

struct EffectOfFile
{
    Description description;
    std::vector<Changing> changing;
    std::vector<Told> told; // In the order of time.
    std::vector<std::vector<std::vector<std::size_t>>>
        ruleNumbers; // Of each system: for each rule of the file, its own.
};

inline Vec3 VecOf(const Value& v)
{
    return v.list.size() < 3 ? Vec3() : Vec3{v.list[0].Float(), v.list[1].Float(), v.list[2].Float()};
}

// Four numbers of a list, from number `from` on.
inline Colour ColourOf(const Value& v, std::size_t from)
{
    if (v.list.size() < from + 4)
        return {};
    return {v.list[from].Float(), v.list[from + 1].Float(), v.list[from + 2].Float(), v.list[from + 3].Float()};
}

inline std::vector<TimedValue> MomentsOf(const Value& v)
{
    std::vector<TimedValue> moments;
    if (v.kind == Value::Kind::Number)
        moments.push_back({0, v.Float()});
    for (const Value& m : v.list)
        if (m.list.size() >= 2)
            moments.push_back({m.list[0].number, m.list[1].Float()});
    return moments;
}

// Adds the rule to the system: one, or for rectangles as many as there are.
inline bool AddRule(const Value& v, SystemDescription& system, std::string& error)
{
    const std::string& name = v["rule"].text;
    Rule rule;
    rule.start.on = v["off"].number == 0;
    rule.start.strength = v["strength"].Float();
    rule.start.place = PlaceOf(v["place"]);
    if (name == "end of life")
        rule.kind = EndOfLife();
    else if (name == "colour")
    {
        ColourOverLife colours;
        for (const Value& m : v["over life"].list)
            if (!m.list.empty())
                colours.moments.push_back({m.list[0].Float(), ColourOf(m, 1)});
        rule.kind = std::move(colours);
    }
    else if (name == "grow and shrink")
        rule.kind = GrowAndShrink{v["grow"].Float(), v["shrink"].Float(), v["grow generation"].Int(),
                                  v["shrink generation"].Int()};
    else if (name == "turn")
        rule.kind = Turn{v["speed"].Float(), v["speed variation"].Float(), v["angle"].Float(),
                         v["angle variation"].Float(), v["either way"].number != 0};
    else if (name == "pull")
        rule.kind = Pull{VecOf(v["axis"]), v["decay"].Float(), v["toward the node"].number != 0,
                         v["turbulence"].Float(), v["turbulence scale"].Float()};
    else if (name == "drag")
        rule.kind = Drag{VecOf(v["axis"]), v["part"].Float(), v["range"].Float(), v["falloff"].Float()};
    else if (name == "wind")
        rule.kind = Wind();
    else if (name == "push")
    {
        const int shape = v["shape"].Int(), type = v["decay type"].Int();
        rule.kind = Push{shape == 0   ? PushShape::Point
                         : shape == 1 ? PushShape::Line
                                      : PushShape::Plane,
                         type == 0   ? PushDecay::None
                         : type == 1 ? PushDecay::Straight
                                     : PushDecay::Power,
                         v["decay"].Float(), VecOf(v["axis"])};
    }
    else if (name == "bounce")
    {
        for (const Value& r : v["rectangles"].list)
        {
            if (r["leaves others"].number != 0)
            {
                error = "a rectangle where particles leave others is not built";
                return false;
            }
            rule.kind = Bounce{VecOf(r["along width"]), VecOf(r["along height"]), r["width"].Float(),
                               r["height"].Float(),     r["bounce"].Float(),      r["ends"].number != 0};
            rule.start.place = PlaceOf(r["place"]);
            system.rules.push_back(rule);
        }
        return true;
    }
    else if (name == "speed of the carrier")
        rule.kind = SpeedOfCarrier{v["part"].Float()};
    else if (name == "others")
        rule.kind = LeaveOthers{v["generations"].Int(), v["part"].Float(),          v["least"].Int(),
                                v["most"].Int(),        v["speed chaos"].Float(),   v["direction chaos"].Float(),
                                v["life"].Float(),      v["life variation"].Float()};
    else if (name == "move")
        rule.kind = Move();
    else
    {
        error = "there is no rule \"" + name + "\"";
        return false;
    }
    system.rules.push_back(std::move(rule));
    return true;
}

inline bool ShapeOf(const Value& v, Source& source, std::string& error)
{
    const std::string& shape = v["shape"].text;
    if (shape == "box")
        source.shape = Box{v["x"].Float(), v["y"].Float(), v["z"].Float()};
    else if (shape == "cylinder")
        source.shape = Cylinder{v["radius"].Float(), v["height"].Float()};
    else if (shape == "ball")
        source.shape = Ball{v["radius"].Float()};
    else if (shape == "lines")
    {
        Lines lines;
        // Pairs of points, or the same numbers in one row.
        const std::vector<Value>& all = v["lines"].list;
        for (const Value& l : all)
            if (l.list.size() == 2)
                lines.start.push_back({VecOf(l.list[0]), VecOf(l.list[1])});
        for (std::size_t i = 0; i + 6 <= all.size() && all[i].kind == Value::Kind::Number; i += 6)
            lines.start.push_back({{all[i].Float(), all[i + 1].Float(), all[i + 2].Float()},
                                   {all[i + 3].Float(), all[i + 4].Float(), all[i + 5].Float()}});
        source.shape = std::move(lines);
    }
    else if (shape == "mesh")
    {
        Mesh mesh;
        const std::string &on = v["born on"].text, &direction = v["direction"].text;
        mesh.bornOn = on == "points"            ? BornOn::Points
                      : on == "edges"           ? BornOn::Edges
                      : on == "middle of edges" ? BornOn::MiddleOfEdges
                      : on == "middle of faces" ? BornOn::MiddleOfFaces
                                                : BornOn::Faces;
        mesh.direction = direction == "axis"        ? MeshDirection::Axis
                         : direction == "by chance" ? MeshDirection::ByChance
                                                    : MeshDirection::Normals;
        mesh.axis = VecOf(v["axis"]);
        const std::vector<Value>& all = v["meshes"].list;
        // The files give a mesh its place in the model; the part takes it in the space of the source.
        if (v["place"].kind == Value::Kind::Nothing && !all.empty())
            source.place = PlaceOf(all[0]["place"]);
        for (const Value& m : all)
        {
            MeshPart part;
            for (const Value& p : m["points"].list)
                part.points.push_back(VecOf(p));
            for (const Value& n : m["normals"].list)
                part.normals.push_back(VecOf(n));
            for (const Value& t : m["triangles"].list)
                for (std::size_t k = 0; k < 3 && t.list.size() == 3; ++k)
                    part.triangles.push_back(static_cast<std::uint32_t>(t.list[k].Int()));
            part.place = detail::SeenFrom(source.place, PlaceOf(m["place"]));
            mesh.parts.push_back(std::move(part));
        }
        source.shape = std::move(mesh);
    }
    else
    {
        error = "there is no source of the shape \"" + shape + "\"";
        return false;
    }
    return true;
}

// The number of the source with that name, or none.
inline float SourceNumbers::* NumberOf(const std::string& name)
{
    const std::pair<const char*, float SourceNumbers::*> numbers[] = {
        {"speed", &SourceNumbers::speed},
        {"speed variation", &SourceNumbers::speedVariation},
        {"life", &SourceNumbers::life},
        {"life variation", &SourceNumbers::lifeVariation},
        {"size", &SourceNumbers::size},
        {"size variation", &SourceNumbers::sizeVariation},
        {"angle from up", &SourceNumbers::angleFromUp},
        {"angle from up variation", &SourceNumbers::angleFromUpVariation},
        {"angle around", &SourceNumbers::angleAround},
        {"angle around variation", &SourceNumbers::angleAroundVariation}};
    for (const auto& n : numbers)
        if (name == n.first)
            return n.second;
    return nullptr;
}

inline Births BirthsOf(const Value& v)
{
    Births births;
    births.aSecond = MomentsOf(v["a second"]);
    births.birthSwitch = MomentsOf(v["switch"]);
    births.once = v["once"].number != 0;
    if (v["round"].list.size() == 2)
    {
        births.begin = v["round"].list[0].number;
        births.end = v["round"].list[1].number;
    }
    return births;
}

// `ruleNumbers`: for each rule of the file its numbers in the description.
inline bool ChangingOf(const Value& v, std::size_t system, const std::vector<std::vector<std::size_t>>& ruleNumbers,
                       Changing& c, std::string& error)
{
    c.system = system;
    c.values = MomentsOf(v["values"]);
    c.once = v["once"].number != 0;
    if (v["round"].list.size() == 2)
    {
        c.begin = v["round"].list[0].number;
        c.end = v["round"].list[1].number;
    }
    const std::string& what = v["what"].text;
    if (what.compare(0, 7, "source ") == 0)
    {
        c.number = NumberOf(what.substr(7));
        if (c.number)
            return true;
    }
    const auto ends = [&](const std::string& with)
    { return what.size() > with.size() && what.compare(what.size() - with.size(), with.size(), with) == 0; };
    c.isSwitch = ends(" on");
    const double number = v["number"].number;
    if ((!c.isSwitch && !ends(" strength")) || !(number >= 0 && number < static_cast<double>(ruleNumbers.size())))
    {
        error = "\"" + what + "\" cannot change over time";
        return false;
    }
    c.rules = ruleNumbers[static_cast<std::size_t>(number)];
    return true;
}

inline bool Read(const Value& file, EffectOfFile& effect, std::string& error)
{
    if (file["systems"].kind != Value::Kind::List)
    {
        error = "this is no effect";
        return false;
    }
    for (const Value& v : file["systems"].list)
    {
        SystemDescription s;
        s.name = v["name"].text;
        s.room = v["room"].Int();
        s.staysInWorld = v["stays in the world"].number != 0;
        s.place = PlaceOf(v["place"]);

        const Value& source = v["source"];
        SourceNumbers& n = s.source.numbers;
        n.speed = source["speed"].Float();
        n.speedVariation = source["speed variation"].Float();
        n.angleFromUp = source["angle from up"].Float();
        n.angleFromUpVariation = source["angle from up variation"].Float();
        n.angleAround = source["angle around"].Float();
        n.angleAroundVariation = source["angle around variation"].Float();
        n.size = source["size"].Float();
        n.sizeVariation = source["size variation"].Float();
        n.life = source["life"].Float();
        n.lifeVariation = source["life variation"].Float();
        s.source.colour = ColourOf(source["colour"], 0);
        s.source.place = PlaceOf(source["place"]);
        if (!ShapeOf(source, s.source, error))
            return false;

        s.births = BirthsOf(v["births"]);
        bool leaves = false; // Said by the rule that ends a life; how, by another one.
        for (const Value& r : v["rules"].list)
            leaves = leaves || r["leaves others"].number != 0;
        std::vector<std::vector<std::size_t>> ruleNumbers;
        for (const Value& r : v["rules"].list)
        {
            const std::string& name = r["rule"].text;
            const std::size_t first = s.rules.size();
            // The box is always worked out.
            if (name != "box around all" && (name != "others" || leaves) && !AddRule(r, s, error))
                return false;
            ruleNumbers.emplace_back();
            for (std::size_t i = first; i < s.rules.size(); ++i)
                ruleNumbers.back().push_back(i);
        }
        for (const Value& o : v["over time"].list)
        {
            Changing c;
            if (!ChangingOf(o, effect.description.systems.size(), ruleNumbers, c, error))
                return false;
            effect.changing.push_back(std::move(c));
        }
        effect.description.systems.push_back(std::move(s));
        effect.ruleNumbers.push_back(std::move(ruleNumbers));
    }
    return true;
}

// `most`: births a second at most, 0 is no limit.
inline bool ReadTold(const Value& file, float most, EffectOfFile& effect, std::string& error)
{
    if (!Read(file["effect"], effect, error))
        return false;
    for (const Value& v : file["changes"].list)
    {
        Told t;
        const double system = v.list.size() == 4 ? v.list[1].number : -1;
        if (!(system >= 0 && system < static_cast<double>(effect.description.systems.size())))
        {
            error = "a change of a system that is not there";
            return false;
        }
        t.moment = std::max(0.0, v.list[0].number) / file["rate"].number;
        t.system = static_cast<std::size_t>(system);
        const std::string& what = v.list[2].text;
        const Value& values = v.list[3];
        if (values.list.size() == 13)
        {
            for (std::size_t i = 0; i < 3; ++i)
                t.place.at[i] = values.list[i].number;
            for (std::size_t i = 0; i < 9; ++i)
                t.place.turned[i] = values.list[3 + i].Float();
            t.place.scale = values.list[12].Float();
        }
        else if (values.list.size() == 1)
            t.value = values.list[0].Float();
        bool known = true;
        if (what == "play")
        {
            if (values.kind == Value::Kind::Object)
            {
                Births births = BirthsOf(values);
                births.mostASecond = most;
                t.births = Timeline::Make(births, error);
                if (!t.births)
                    return false;
                t.at = values["at"].number;
                t.byTheClock = !births.once && t.at != 0;
            }
        }
        else if (what == "place")
            t.what = Told::What::SystemPlace;
        else if (what == "source/place")
            t.what = Told::What::SourcePlace;
        else if (what.compare(0, 7, "source/") == 0)
        {
            t.what = Told::What::SourceNumber;
            t.number = NumberOf(what.substr(7));
            known = t.number != nullptr;
        }
        else if (what.compare(0, 6, "rules/") == 0)
        {
            const std::size_t slash = what.find('/', 6);
            const std::string last = slash == std::string::npos ? "" : what.substr(slash + 1);
            const std::vector<std::vector<std::size_t>>& numbers = effect.ruleNumbers[t.system];
            const std::size_t rule = static_cast<std::size_t>(std::strtoul(what.c_str() + 6, nullptr, 10));
            t.what = last == "place"      ? Told::What::RulePlace
                     : last == "strength" ? Told::What::RuleStrength
                                          : Told::What::RuleOn;
            known = rule < numbers.size() && (last == "place" || last == "strength" || last == "on");
            if (known)
                t.rules = numbers[rule];
        }
        else
            known = false;
        if (!known)
        {
            error = "the game cannot tell \"" + what + "\"";
            return false;
        }
        effect.told.push_back(std::move(t));
    }
    return true;
}

} // namespace effect_file

#endif
