// Puts a model file together by hand, for the tests.
#ifndef SEPTIM_MODELS_TESTS_HAND_H
#define SEPTIM_MODELS_TESTS_HAND_H

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace septim::models::made
{
// Puts a file together by hand, so that this does not lean on the description that the reader uses.
struct Hand
{
    std::vector<std::uint8_t> bytes;

    Hand& Raw(const std::string& text)
    {
        for (const char c : text) // One by one, for GCC 12: see common/files/tests/Made.h.
            bytes.push_back(static_cast<std::uint8_t>(c));
        return *this;
    }
    template <class T> Hand& Put(T value)
    {
        const auto* from = reinterpret_cast<const std::uint8_t*>(&value);
        for (std::size_t i = 0; i < sizeof(T); ++i)
            bytes.push_back(from[i]);
        return *this;
    }
    Hand& B(int value) { return Put(static_cast<std::uint8_t>(value)); }
    Hand& W(int value) { return Put(static_cast<std::uint16_t>(value)); }
    Hand& I(std::int64_t value) { return Put(static_cast<std::uint32_t>(value)); }
    Hand& F(float value) { return Put(value); }
    Hand& F(std::initializer_list<float> values)
    {
        for (float value : values)
            Put(value);
        return *this;
    }
    Hand& S(const std::string& text) { return I(static_cast<std::int64_t>(text.size())).Raw(text); }

    // The beginning of a file of the usual version. types: which of the names each block has.
    Hand& Start(const std::vector<std::string>& names, const std::vector<int>& types)
    {
        Raw("Gamebryo File Format, Version 20.0.0.5\n").I(0x14000005).B(1).I(11).I(static_cast<int>(types.size()));
        I(11).B(3).Raw(std::string("me\0", 3)).B(1).B(0).B(1).B(0);
        W(static_cast<int>(names.size()));
        for (const std::string& name : names)
            S(name);
        for (int type : types)
            W(type);
        return I(0);
    }
    Hand& NameAndFlags(const std::string& name) { return S(name).I(0).I(-1).W(14); }
    Hand& Unmoved() { return F({0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1}); }
    Hand& SmallNode(const std::string& name, const std::vector<int>& children)
    {
        NameAndFlags(name).Unmoved().I(0).I(-1).I(static_cast<int>(children.size()));
        for (int child : children)
            I(child);
        return I(0);
    }
};
} // namespace septim::models::made

#endif
