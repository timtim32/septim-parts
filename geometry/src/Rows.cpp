#include "septim/geometry/Rows.h"

#include <algorithm>
#include <cstring>

namespace septim::geometry
{
namespace
{

// What stands in the place of a value that the mesh does not have. All zeros but the colours.
constexpr float ONES[4] = {1, 1, 1, 1};
constexpr float ZEROS[4] = {0, 0, 0, 0};

const char* NameOf(Value value)
{
    switch (value)
    {
    case Value::Place:
        return "places";
    case Value::Normal:
        return "normals";
    case Value::Tangent:
    case Value::Bitangent:
        return "tangents";
    case Value::Colour:
        return "colours";
    case Value::Weights:
        return "weights";
    case Value::Bones:
        return "bone numbers";
    default:
        return value < Value::Extra0 ? "places in the picture" : "extra values";
    }
}

Groups GroupOf(Value value)
{
    switch (value)
    {
    case Value::Place:
        return PLACES;
    case Value::Normal:
    case Value::Tangent:
    case Value::Bitangent:
        return NORMALS;
    case Value::Colour:
        return COLOURS;
    case Value::Weights:
    case Value::Bones:
        return EVERYTHING & ~(PLACES | NORMALS | COLOURS | PICTURES | EXTRAS | TRIANGLES);
    default:
        return value < Value::Extra0 ? PICTURES : EXTRAS;
    }
}

const Floats& ListOf(const Mesh& mesh, Value value)
{
    switch (value)
    {
    case Value::Place:
        return mesh.place;
    case Value::Normal:
        return mesh.normal;
    case Value::Tangent:
        return mesh.tangent;
    case Value::Bitangent:
        return mesh.bitangent;
    case Value::Colour:
        return mesh.colour;
    default:
        return value < Value::Extra0 ? mesh.pictures[static_cast<int>(value) - static_cast<int>(Value::Picture0)]
                                     : mesh.extras[static_cast<int>(value) - static_cast<int>(Value::Extra0)];
    }
}

bool LongEnough(const Floats& list, std::uint32_t rows, Value value, std::string& error)
{
    if (!list.numbers)
        return true;
    if (list.width < 1 || list.width > 4)
        error = std::string("the ") + NameOf(value) + " have no numbers, or more than four";
    else if (list.size / list.width < rows)
        error = std::string("fewer ") + NameOf(value) + " than vertices";
    return error.empty();
}

template <class T> std::uint32_t Largest(const T* numbers, std::size_t count)
{
    T largest = 0;
    for (std::size_t i = 0; i < count; ++i)
        largest = std::max(largest, numbers[i]);
    return largest;
}

// A number past the last bone is fine when its own weight is 0: nothing of it is seen, and the row gets a 0. The game takes
// such meshes too.
bool BonesRight(const BodyPart& part)
{
    const std::size_t count = std::size_t{part.vertexCount} * part.bonesWidth;
    if (count == 0 || Largest(part.bones, count) < part.boneCount)
        return true;
    for (std::size_t i = 0; i < count; ++i)
    {
        if (part.bones[i] < part.boneCount)
            continue;
        const std::size_t row = i / part.bonesWidth, which = i % part.bonesWidth;
        // Without a weight nothing says that it is 0.
        if (!part.weights.numbers || which >= part.weights.width ||
            part.weights.numbers[row * part.weights.width + which] != 0)
            return false;
    }
    return true;
}

bool TrianglesRight(const Triangles& triangles, std::uint32_t vertices, std::string& error)
{
    if (triangles.size == 0)
        return true;
    if (!triangles.numbers)
        error = "triangles without numbers";
    else if (triangles.size > 0xFFFFFFFF)
        error = "too many triangles";
    else if (Largest(triangles.numbers, triangles.size) >= vertices)
        error = "a triangle with a vertex that does not exist";
    else if (!triangles.strip && triangles.size % 3 != 0)
        error = "a triangle that is not whole";
    return error.empty();
}

// ---- Writing ----

// A number between 0 and 1 in one byte. Something that is no number becomes 0.
std::uint8_t ByteOf(float number)
{
    const double n = number > 0 ? std::min(static_cast<double>(number), 1.0) : 0.0;
    return static_cast<std::uint8_t>(n * 255.0 + 0.5);
}
std::uint8_t SignedByteOf(float number)
{
    const double n = number >= -1 ? std::min(static_cast<double>(number), 1.0) : number < -1 ? -1.0 : 0.0;
    return static_cast<std::uint8_t>(static_cast<std::int8_t>(n * 127.0 + (n < 0 ? -0.5 : 0.5)));
}

// One value of every row: where it comes from and where it goes.
struct Step
{
    const std::uint8_t* from;
    std::uint32_t apart;  // Bytes from one vertex to the next. 0 for what is the same everywhere.
    std::uint32_t offset; // In the row.
    std::uint8_t copy;    // So many bytes, and so many zeros after them: then form says nothing.
    std::uint8_t zeros;
    std::uint8_t width; // Of the list.
    Form form;
    bool own; // The part's own list, in the part's order.
    std::uint32_t bones; // Only for bone numbers: those from here on become 0.
};

void Write(const Step& step, const std::uint8_t* from, std::uint8_t* to)
{
    // The sizes stand here one by one, so that each copy is one or two instructions.
    switch (step.copy)
    {
    case 4:
        std::memcpy(to, from, 4);
        break;
    case 8:
        std::memcpy(to, from, 8);
        break;
    case 12:
        std::memcpy(to, from, 12);
        break;
    case 16:
        std::memcpy(to, from, 16);
        break;
    default:
    {
        // From what the list has to four bytes, made here first so that `to` gets each byte once.
        std::uint8_t bytes[4] = {0, 0, 0, 0};
        if (step.form == Form::Numbers4)
        {
            std::memcpy(bytes, from, step.width);
            for (std::uint8_t& bone : bytes)
                bone = bone < step.bones ? bone : std::uint8_t{0};
        }
        else
        {
            float n[4] = {0, 0, 0, 0};
            std::memcpy(n, from, step.width * sizeof(float));
            if (step.form == Form::Colour4)
            {
                bytes[0] = ByteOf(n[2]);
                bytes[1] = ByteOf(n[1]);
                bytes[2] = ByteOf(n[0]);
                bytes[3] = ByteOf(n[3]);
            }
            else
            {
                for (int i = 0; i < 3; ++i)
                    bytes[i] = step.form == Form::Weights4 ? ByteOf(n[i]) : SignedByteOf(n[i]);
            }
        }
        std::memcpy(to, bytes, 4);
        return;
    }
    }
    if (step.zeros)
        std::memset(to + step.copy, 0, step.zeros);
}

} // namespace

std::uint32_t RowCount(const Mesh& mesh, const BodyPart* part) { return part ? part->vertexCount : mesh.inUse; }

bool Check(const Mesh& mesh, const BodyPart* part, std::string& error)
{
    error.clear();
    if (mesh.vertices > MOST_VERTICES || RowCount(mesh, part) > MOST_VERTICES)
        error = "too many vertices for one mesh";
    else if (mesh.inUse > mesh.vertices)
        error = "more vertices in use than there are";
    for (int v = 0; v < static_cast<int>(Value::Weights) && error.empty(); ++v)
        LongEnough(ListOf(mesh, static_cast<Value>(v)), mesh.vertices, static_cast<Value>(v), error);
    if (!error.empty())
        return false;
    if (!part)
        return TrianglesRight(mesh.triangles, mesh.vertices, error);

    const std::uint32_t rows = part->vertexCount;
    if (rows != 0 && !part->vertices)
        error = "a part without vertices";
    else if (rows != 0 && Largest(part->vertices, rows) >= mesh.vertices)
        error = "a part with a vertex that does not exist";
    else if (!LongEnough(part->weights, rows, Value::Weights, error))
        return false;
    else if (part->bones && (part->bonesWidth < 1 || part->bonesWidth > 4))
        error = "the bone numbers have no numbers, or more than four";
    else if (part->bones && part->boneNumbers / part->bonesWidth < rows)
        error = "fewer bone numbers than vertices";
    else if (part->bones && !BonesRight(*part))
        error = "a bone that does not exist, with a weight";
    return error.empty() && TrianglesRight(part->triangles, rows, error);
}

Layout LayoutWithout(const Mesh& mesh)
{
    Element elements[3 + PICTURE_SETS] = {{Value::Place, Form::Float3}};
    std::size_t count = 1;
    if (mesh.normal.numbers)
        elements[count++] = {Value::Normal, Form::Float3};
    if (mesh.colour.numbers)
        elements[count++] = {Value::Colour, Form::Colour4};
    const std::size_t before = count;
    for (int set = 0; set < PICTURE_SETS; ++set)
    {
        if (mesh.pictures[set].numbers)
            elements[count++] = {Picture(set), Form::Float2};
    }
    if (count == before)
        elements[count++] = {Value::Picture0, Form::Float2};
    std::string error;
    return *Layout::Make(elements, count, error);
}

bool WriteRows(const Mesh& mesh, const BodyPart* part, const Layout& layout, const RowsWanted& wanted,
               std::uint8_t* out, std::size_t size, std::string& error)
{
    if (!Check(mesh, part, error))
        return false;
    const std::uint32_t rows = RowCount(mesh, part);
    const std::uint32_t first = std::min(wanted.first, rows);
    const std::uint32_t count = std::min(wanted.count, rows - first);
    const std::uint32_t rowSize = layout.RowSize();
    if (std::uint64_t{count} * rowSize > size)
    {
        error = "no room for so many rows";
        return false;
    }

    Step steps[Layout::MOST];
    std::size_t stepCount = 0;
    for (const Layout::Placed& e : layout)
    {
        if ((GroupOf(e.value) & wanted.groups) == 0)
            continue;
        Step& step = steps[stepCount++];
        step = {};
        step.offset = e.offset;
        step.form = e.form;
        step.own = e.value >= Value::Weights;
        if (e.value == Value::Bones)
        {
            const bool has = part && part->bones;
            step.from = has ? part->bones : reinterpret_cast<const std::uint8_t*>(ZEROS);
            step.width = has ? part->bonesWidth : 4;
            step.apart = has ? step.width : 0;
            step.bones = has ? part->boneCount : 1;
            continue;
        }
        const Floats none;
        const Floats& list = e.value != Value::Weights ? ListOf(mesh, e.value) : part ? part->weights : none;
        const float* fill = e.value == Value::Colour ? ONES : ZEROS;
        step.from = reinterpret_cast<const std::uint8_t*>(list.numbers ? list.numbers : fill);
        step.width = list.numbers ? list.width : 4;
        step.apart = list.numbers ? step.width * 4 : 0;
        if (e.form <= Form::Float4)
        {
            step.copy = static_cast<std::uint8_t>(std::min<std::uint32_t>(SizeOf(e.form), step.width * 4));
            step.zeros = static_cast<std::uint8_t>(SizeOf(e.form) - step.copy);
        }
    }

    const std::uint16_t* which = part ? part->vertices : nullptr;
    for (std::uint32_t row = first; row < first + count; ++row, out += rowSize)
    {
        const std::size_t vertex = which ? which[row] : row;
        for (std::size_t i = 0; i < stepCount; ++i)
        {
            const Step& step = steps[i];
            Write(step, step.from + (step.own ? row : vertex) * step.apart, out + step.offset);
        }
    }
    return true;
}

ToMake WhatToMake(const Made* made, const Mesh& mesh, const BodyPart* part, const Layout& layout, Changes changes,
                  Groups changed)
{
    // Triangle numbers have a place of their own, but both are handed out together, so more of either is a new place.
    if (!made || made->layout != layout || RowCount(mesh, part) > made->rows ||
        (part ? part->triangles : mesh.triangles).size > made->triangleNumbers)
        return {EVERYTHING, true};
    if (changes == Changes::Never)
        return {};
    return {changes == Changes::EveryFrame ? EVERYTHING : changed, false};
}

Draw WhatToDraw(const Mesh& mesh, const BodyPart* part, std::uint32_t firstRow, std::uint32_t firstNumber)
{
    const Triangles& triangles = part ? part->triangles : mesh.triangles;
    Draw draw;
    draw.strip = triangles.strip;
    draw.firstRow = firstRow;
    draw.firstNumber = firstNumber;
    // Fewer than three numbers make no triangle.
    if (RowCount(mesh, part) != 0 && triangles.size >= 3)
        draw.numberCount = static_cast<std::uint32_t>(triangles.size);
    return draw;
}

} // namespace septim::geometry
