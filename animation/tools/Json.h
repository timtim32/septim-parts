// Just enough JSON for the measurements: whole files of our own making, so an error only has to be noticed.
#ifndef SEPTIM_ANIMATION_JSON_H
#define SEPTIM_ANIMATION_JSON_H

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace json
{
struct Value
{
    enum class Sort
    {
        Null,
        Bool,
        Number,
        Text,
        List,
        Object,
    };
    Sort sort = Sort::Null;
    double number = 0; // Also 0 or 1 for a Bool.
    std::string text;
    std::vector<Value> list;                           // The values of an Object too.
    std::vector<std::string> names;                    // Of an Object.

    const Value* Find(const char* name) const
    {
        for (std::size_t i = 0; i < names.size(); ++i)
            if (names[i] == name)
                return &list[i];
        return nullptr;
    }
    float Float() const { return static_cast<float>(number); }
};

class Reader
{
public:
    // `text` must end in a zero, as a std::string does.
    explicit Reader(const std::string& text) : m_at(text.c_str()) {}

    bool Read(Value& to) { return ReadValue(to, 0) && (Skip(), *m_at == 0); }

private:
    void Skip()
    {
        while (*m_at == ' ' || *m_at == '\t' || *m_at == '\r' || *m_at == '\n')
            ++m_at;
    }
    bool Word(const char* word)
    {
        const std::size_t length = std::strlen(word);
        if (std::strncmp(m_at, word, length) != 0)
            return false;
        m_at += length;
        return true;
    }
    bool ReadText(std::string& to)
    {
        for (++m_at; *m_at != '"'; ++m_at)
        {
            if (*m_at == 0)
                return false;
            if (*m_at == '\\' && *++m_at == 0)
                return false;
            to += *m_at; // Of the escapes only \\ and \" come out right; the others do not matter here.
        }
        ++m_at;
        return true;
    }
    bool ReadValue(Value& to, int depth)
    {
        Skip();
        if (depth > 50)
            return false;
        if (*m_at == '"')
        {
            to.sort = Value::Sort::Text;
            return ReadText(to.text);
        }
        if (*m_at == '[' || *m_at == '{')
        {
            const bool isObject = *m_at == '{';
            const char close = isObject ? '}' : ']';
            to.sort = isObject ? Value::Sort::Object : Value::Sort::List;
            ++m_at;
            for (bool first = true;; first = false)
            {
                Skip();
                if (first && *m_at == close)
                    break;
                if (isObject)
                {
                    to.names.emplace_back();
                    if (*m_at != '"' || !ReadText(to.names.back()))
                        return false;
                    Skip();
                    if (*m_at++ != ':')
                        return false;
                }
                to.list.emplace_back();
                if (!ReadValue(to.list.back(), depth + 1))
                    return false;
                Skip();
                if (*m_at == close)
                    break;
                if (*m_at++ != ',')
                    return false;
            }
            ++m_at;
            return true;
        }
        if (Word("null"))
            return true;
        if (Word("true") || Word("false"))
        {
            to.sort = Value::Sort::Bool;
            to.number = m_at[-2] == 'u' ? 1 : 0;
            return true;
        }
        char* end = nullptr;
        to.number = std::strtod(m_at, &end);
        to.sort = Value::Sort::Number;
        const bool good = end != m_at;
        m_at = end;
        return good;
    }

    const char* m_at;
};
} // namespace json

#endif
