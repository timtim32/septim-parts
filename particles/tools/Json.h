// A small reader for JSON, for the tools of this part. The library itself reads no files.
#ifndef SEPTIM_PARTICLES_TOOLS_JSON_H
#define SEPTIM_PARTICLES_TOOLS_JSON_H

#include <cstddef>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace json
{
struct Value
{
    enum class Kind
    {
        Nothing,
        Truth,
        Number,
        Text,
        List,
        Object
    };
    Kind kind = Kind::Nothing;
    double number = 0; // 1 and 0 for true and false.
    std::string text;
    std::vector<Value> list;        // Also the values of an object,
    std::vector<std::string> names; // whose names stand here in the same order.

    // The member of that name, or a value of kind Nothing.
    const Value& operator[](const std::string& name) const
    {
        static const Value nothing;
        for (std::size_t i = 0; i < names.size(); ++i)
            if (names[i] == name)
                return list[i];
        return nothing;
    }
    float Float() const { return static_cast<float>(number); }
    int Int() const { return number > -2e9 && number < 2e9 ? static_cast<int>(number) : 0; }
};

class Reader
{
public:
    // False when the text is no JSON.
    static bool Read(const std::string& text, Value& value)
    {
        Reader r(text);
        if (!r.One(value, 0))
            return false;
        r.Space();
        return r.at == text.size();
    }

private:
    explicit Reader(const std::string& t) : text(t) {}

    void Space()
    {
        while (at < text.size() && (text[at] == ' ' || text[at] == '\n' || text[at] == '\r' || text[at] == '\t'))
            ++at;
    }
    bool Take(char c)
    {
        Space();
        if (at >= text.size() || text[at] != c)
            return false;
        ++at;
        return true;
    }
    bool Word(const char* word)
    {
        const std::string w = word;
        if (text.compare(at, w.size(), w) != 0)
            return false;
        at += w.size();
        return true;
    }
    bool Text(std::string& out)
    {
        if (!Take('"'))
            return false;
        while (at < text.size() && text[at] != '"')
        {
            char c = text[at++];
            if (c == '\\')
            {
                if (at >= text.size())
                    return false;
                c = text[at++];
                if (c == 'u') // Only names hold these, and no name is looked up by them.
                {
                    at += 4;
                    c = '?';
                }
                else if (c == 'n')
                    c = '\n';
                else if (c == 't')
                    c = '\t';
            }
            out += c;
        }
        return Take('"');
    }
    bool One(Value& v, int depth)
    {
        Space();
        if (at >= text.size() || depth > 50)
            return false;
        const char c = text[at];
        if (c == '{' || c == '[')
        {
            const bool object = c == '{';
            const char close = object ? '}' : ']';
            v.kind = object ? Value::Kind::Object : Value::Kind::List;
            ++at;
            if (Take(close))
                return true;
            do
            {
                if (object)
                {
                    v.names.emplace_back();
                    if (!Text(v.names.back()) || !Take(':'))
                        return false;
                }
                v.list.emplace_back();
                if (!One(v.list.back(), depth + 1))
                    return false;
            } while (Take(','));
            return Take(close);
        }
        if (c == '"')
        {
            v.kind = Value::Kind::Text;
            return Text(v.text);
        }
        if (Word("null"))
            return true;
        if (Word("true"))
        {
            v.kind = Value::Kind::Truth;
            v.number = 1;
            return true;
        }
        if (Word("false"))
        {
            v.kind = Value::Kind::Truth;
            return true;
        }
        const char* begin = text.c_str() + at;
        char* after = nullptr;
        v.kind = Value::Kind::Number;
        v.number = std::strtod(begin, &after);
        at += static_cast<std::size_t>(after - begin);
        return after != begin;
    }

    const std::string& text;
    std::size_t at = 0;
};
} // namespace json

#endif
