// Reads an effect from the JSON of the describing side (effect.json) into a Description.
#ifndef SEPTIM_PARTICLES_TOOLS_EFFECT_FILE_H
#define SEPTIM_PARTICLES_TOOLS_EFFECT_FILE_H

#include "Json.h"
#include "septim/particles/Description.h"

#include <cstddef>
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

inline bool RuleOf(const Value& v, Rule& rule, std::string& error)
{
    const std::string& name = v["rule"].text;
    rule.start.on = v["off"].number == 0;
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
        rule.kind = GrowAndShrink{v["grow"].Float(), v["shrink"].Float()};
    else if (name == "turn")
        rule.kind = Turn{v["speed"].Float(), v["speed variation"].Float(), v["angle"].Float(),
                         v["angle variation"].Float(), v["either way"].number != 0};
    else if (name == "pull" && v["turbulence"].number == 0)
    {
        rule.kind = Pull{VecOf(v["axis"]), v["decay"].Float(), v["toward the node"].number != 0};
        rule.start.strength = v["strength"].Float();
        rule.start.place = PlaceOf(v["place"]);
    }
    else if (name == "move")
        rule.kind = Move();
    else
    {
        error = "the rule \"" + name + "\" is not built yet";
        return false;
    }
    return true;
}

inline bool Read(const std::string& text, Description& effect, std::string& error)
{
    Value file;
    if (!json::Reader::Read(text, file) || file["systems"].kind != Value::Kind::List)
    {
        error = "this is no effect in JSON";
        return false;
    }
    for (const Value& v : file["systems"].list)
    {
        SystemDescription s;
        s.name = v["name"].text;
        s.room = static_cast<int>(v["room"].number);
        s.staysInWorld = v["stays in the world"].number != 0;
        s.place = PlaceOf(v["place"]);

        const Value& source = v["source"];
        const std::string& shape = source["shape"].text;
        if (shape == "box")
            s.source.shape = Box{source["x"].Float(), source["y"].Float(), source["z"].Float()};
        else if (shape == "cylinder")
            s.source.shape = Cylinder{source["radius"].Float(), source["height"].Float()};
        else
        {
            error = "a source of the shape \"" + shape + "\" is not built yet";
            return false;
        }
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

        const Value& births = v["births"];
        s.births.aSecond = MomentsOf(births["a second"]);
        s.births.birthSwitch = MomentsOf(births["switch"]);
        s.births.once = births["once"].number != 0;
        if (births["round"].list.size() == 2)
        {
            s.births.begin = births["round"].list[0].number;
            s.births.end = births["round"].list[1].number;
        }
        for (const Value& r : v["rules"].list)
        {
            // The box is always worked out, and no particle leaves others in any file.
            if (r["rule"].text == "box around all" || (r["rule"].text == "others" && r["generations"].number == 0))
                continue;
            Rule rule;
            if (!RuleOf(r, rule, error))
                return false;
            s.rules.push_back(std::move(rule));
        }
        if (!v["over time"].list.empty())
        {
            error = "values that change over time are not built yet";
            return false;
        }
        effect.systems.push_back(std::move(s));
    }
    return true;
}
} // namespace effect_file

#endif
