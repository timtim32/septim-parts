#include "septim/geometry/Layout.h"

#include <initializer_list>

namespace septim::geometry
{
namespace
{

bool Fits(Value value, Form form)
{
    switch (form)
    {
    case Form::Numbers4:
        return value == Value::Bones;
    case Form::Colour4:
        return value == Value::Colour;
    case Form::Weights4:
        return value == Value::Weights;
    case Form::Direction4:
        return value == Value::Normal || value == Value::Tangent || value == Value::Bitangent ||
               (value >= Value::Extra0 && value <= Value::Extra3);
    default:
        // The fourth weight is never passed on, so there is no room for it either.
        return value == Value::Weights ? form == Form::Float3 : value < Value::Weights && form <= Form::Float4;
    }
}

constexpr Element PLACE = {Value::Place, Form::Float3}, NORMAL = {Value::Normal, Form::Float3},
                  COLOUR = {Value::Colour, Form::Float4}, PICTURE = {Value::Picture0, Form::Float2},
                  WEIGHTS = {Value::Weights, Form::Float3}, BONES = {Value::Bones, Form::Numbers4};
constexpr Element ExtraOf(int list, Form form) { return {Extra(list), form}; }

} // namespace

std::optional<Layout> Layout::Make(const Element* elements, std::size_t count, std::string& error)
{
    error.clear();
    if (count == 0)
        error = "a layout without values";
    else if (count > MOST)
        error = "a layout with too many values";
    Layout layout;
    for (std::size_t i = 0; i < count && error.empty(); ++i)
    {
        const Element& e = elements[i];
        if (e.value >= Value::Count || e.form >= Form::Count || !Fits(e.value, e.form))
            error = "value " + std::to_string(i) + " of the layout cannot be stored in that form";
        else if (layout.Find(e.value))
            error = "value " + std::to_string(i) + " stands in the layout twice";
        else
        {
            Placed& placed = layout.elements_[layout.count_++];
            placed.value = e.value;
            placed.form = e.form;
            placed.offset = static_cast<std::uint16_t>(layout.size_);
            layout.size_ += SizeOf(e.form);
        }
    }
    if (!error.empty())
        return std::nullopt;
    return layout;
}

const Layout::Placed* Layout::Find(Value value) const
{
    for (const Placed& e : *this)
    {
        if (e.value == value)
            return &e;
    }
    return nullptr;
}

bool Layout::Serves(const Layout& other) const
{
    for (const Placed& o : other)
    {
        const Placed* e = Find(o.value);
        if (!e || e->offset != o.offset)
            return false;
        // The first floats are the same, however many follow.
        const bool fewer = o.form <= Form::Float4 && e->form <= Form::Float4 && o.form < e->form;
        if (e->form != o.form && !fewer)
            return false;
    }
    return true;
}

Layout Layout::Smaller(std::uint32_t directions) const
{
    Layout smaller = *this;
    smaller.size_ = 0;
    for (std::uint32_t i = 0; i < count_; ++i)
    {
        Placed& e = smaller.elements_[i];
        const int extra = static_cast<int>(e.value) - static_cast<int>(Value::Extra0);
        if (e.value == Value::Colour && e.form == Form::Float4)
            e.form = Form::Colour4;
        else if (e.value == Value::Weights)
            e.form = Form::Weights4;
        else if (e.form == Form::Float3 && (e.value == Value::Normal || e.value == Value::Tangent ||
                                            e.value == Value::Bitangent ||
                                            (extra >= 0 && extra < EXTRA_LISTS && (directions >> extra & 1))))
            e.form = Form::Direction4;
        e.offset = static_cast<std::uint16_t>(smaller.size_);
        smaller.size_ += SizeOf(e.form);
    }
    return smaller;
}

bool Layout::operator==(const Layout& other) const
{
    if (count_ != other.count_)
        return false;
    for (std::uint32_t i = 0; i < count_; ++i)
    {
        if (elements_[i].value != other.elements_[i].value || elements_[i].form != other.elements_[i].form)
            return false;
    }
    return true;
}

Layout LayoutOf(GameLayout layout)
{
    constexpr Form F1 = Form::Float1, F3 = Form::Float3, F4 = Form::Float4;
    std::string error;
    const auto make = [&error](std::initializer_list<Element> e) { return *Layout::Make(e.begin(), e.size(), error); };
    switch (layout)
    {
    case GameLayout::Decal:
        return make({PLACE, NORMAL});
    case GameLayout::RainExtra:
        return make({ExtraOf(0, F3)});
    case GameLayout::Sky:
        return make({PLACE, COLOUR, PICTURE});
    case GameLayout::DecalOnBody:
        return make({PLACE, WEIGHTS, BONES, NORMAL});
    case GameLayout::FarTrees:
        return make({PLACE, COLOUR, PICTURE, ExtraOf(0, F1)});
    case GameLayout::OwnNormals:
        return make({PLACE, NORMAL, COLOUR, PICTURE});
    case GameLayout::Leaves:
        return make({PLACE, NORMAL, PICTURE, ExtraOf(0, F4)});
    case GameLayout::Grouped:
        return make({PLACE, NORMAL, COLOUR, PICTURE, ExtraOf(0, F1)});
    case GameLayout::Fronds:
        return make({PLACE, NORMAL, COLOUR, PICTURE, ExtraOf(0, F4)});
    case GameLayout::Common:
        return make({PLACE, NORMAL, COLOUR, PICTURE, ExtraOf(0, F3), ExtraOf(1, F3)});
    case GameLayout::Branches:
        return make({PLACE, NORMAL, PICTURE, ExtraOf(0, F3), ExtraOf(1, F3), ExtraOf(2, F4)});
    case GameLayout::CommonOnBody:
        return make({PLACE, WEIGHTS, BONES, NORMAL, COLOUR, PICTURE, ExtraOf(0, F3), ExtraOf(1, F3)});
    case GameLayout::Land:
        return make({PLACE, NORMAL, COLOUR, PICTURE, ExtraOf(0, F3), ExtraOf(1, F3), ExtraOf(2, F4), ExtraOf(3, F4)});
    default: // Plain, and the first buffer of rain.
        return make({PLACE, PICTURE});
    }
}

} // namespace septim::geometry
