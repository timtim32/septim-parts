// All files here are made up: some byte by byte, the others by filling every kind of block with numbers.
#include "Check.h"

#include "Fields.h"
#include "Memory.h"
#include "Reader.h"
#include "WriteBack.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <limits>
#include <string>
#include <thread>
#include <vector>

using namespace septim::models;

namespace
{

using Bytes = std::vector<std::uint8_t>;

// Puts a file together by hand, so that this does not lean on the description that the reader uses.
struct Hand
{
    Bytes bytes;

    Hand& Raw(const std::string& text)
    {
        bytes.insert(bytes.end(), text.begin(), text.end());
        return *this;
    }
    template <class T> Hand& Put(T value)
    {
        const auto* from = reinterpret_cast<const std::uint8_t*>(&value);
        bytes.insert(bytes.end(), from, from + sizeof(T));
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

std::unique_ptr<const Model> Read(const Bytes& bytes, std::string& error, bool guess = false)
{
    error.clear();
    ReadSettings settings;
    settings.guess = guess;
    return ReadModel(bytes.data(), bytes.size(), error, settings);
}

std::unique_ptr<const Model> Read(const Bytes& bytes, bool guess = false)
{
    std::string error;
    auto model = Read(bytes, error, guess);
    if (!model)
        std::printf("  %s\n", error.c_str());
    return model;
}

std::string ErrorOf(const Bytes& bytes, bool guess = false)
{
    std::string error;
    return Read(bytes, error, guess) ? "it was read" : error;
}

struct Dice
{
    std::uint64_t state;
    std::uint32_t Roll(std::uint32_t sides)
    {
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<std::uint32_t>(state >> 33) % sides;
    }
};

// Fills a block with numbers that a file could have, by the description. Counts are small.
class Maker
{
public:
    std::uint32_t version = 0, userVersion = 0, userVersion2 = 0;
    bool refused = false;

    Maker(Dice& dice, Memory& memory) : dice_(dice), memory_(memory) {}

    // The n-th link leads to block 0, whatever that is; the others lead nowhere. holds gets what each link may lead to.
    int wrong = -1;
    std::vector<bool (*)(Kind)> holds;

    // Links lead to these only: to earlier blocks, so that nothing contains itself, and of a kind that belongs there.
    void LinksTo(const std::vector<const Block*>& earlier) { earlier_ = &earlier; }

    template <class... T> void operator()(T&... values) { (One(values), ...); }
    void Flag(std::uint8_t& value) { value = static_cast<std::uint8_t>(dice_.Roll(2)); }
    void String(Text& text)
    {
        const std::uint32_t size = dice_.Roll(6);
        char* made = memory_.Take<char>(size);
        for (std::uint32_t i = 0; i < size; ++i)
            made[i] = static_cast<char>('a' + dice_.Roll(26));
        text = Text(made, size);
    }
    template <class T> void Many(Array<T>& array, std::uint64_t count)
    {
        T* made = Make<T>(count);
        for (std::uint64_t i = 0; i < count; ++i)
            One(made[i]);
        array = {made, static_cast<std::uint32_t>(count)};
    }
    template <class T, class... M> void Rows(Array<T>& array, std::uint64_t count, M T::*... members)
    {
        T* made = Make<T>(count);
        for (std::uint64_t i = 0; i < count; ++i)
            (One(made[i].*members), ...);
        array = {made, static_cast<std::uint32_t>(count)};
    }
    template <class T, class G> void List(Array<T>& array, std::uint64_t count, std::size_t, G fields)
    {
        T* made = Make<T>(count);
        for (std::uint64_t i = 0; i < count; ++i)
            fields(*this, made[i]);
        array = {made, static_cast<std::uint32_t>(count)};
    }
    template <class T, class G> void When(bool yes, const T*& pointer, G fields)
    {
        pointer = nullptr;
        if (!yes)
            return;
        T* made = Make<T>(1);
        fields(*this, *made);
        pointer = made;
    }
    template <class T, class G> void Maybe(const T*& pointer, G fields) { When(dice_.Roll(2) == 1, pointer, fields); }
    void Type(KeyType& type) { type = static_cast<KeyType>(1 + dice_.Roll(5)); }
    void Refuse(bool yes, const char*) { refused = refused || yes; }

private:
    template <class T> T* Make(std::uint64_t count)
    {
        T* made = memory_.Take<T>(count);
        for (std::uint64_t i = 0; i < count; ++i)
            new (made + i) T();
        return made;
    }
    template <class T> void One(T& value)
    {
        if constexpr (IsLink<T>)
        {
            value.block = static_cast<int>(holds.size()) == wrong ? 0 : -1;
            holds.push_back(&Holds<typename LinkedType<T>::Type>);
            for (std::size_t i = 0; i < earlier_->size(); ++i)
            {
                if (Holds<typename LinkedType<T>::Type>((*earlier_)[i]->kind) && dice_.Roll(3) == 0)
                    value.block = static_cast<std::int32_t>(i);
            }
        }
        else if constexpr (std::is_array_v<T>)
        {
            for (auto& one : value)
                One(one);
        }
        else if constexpr (std::is_same_v<T, std::uint16_t>)
            value = static_cast<std::uint16_t>(dice_.Roll(4) + (dice_.Roll(40) == 0 ? 0x1000 : 0)); // Tangents too.
        else if constexpr (std::is_same_v<T, std::uint8_t>)
            value = static_cast<std::uint8_t>(dice_.Roll(2));
        else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>)
            value = static_cast<T>(dice_.Roll(4));
        else if constexpr (std::is_same_v<T, Triangle>)
            value = {1, 2, 3};
        else
        {
            // From 0 to 1, so that turning keys need no other signs and come back as they were.
            float numbers[sizeof(T) / sizeof(float)];
            for (float& number : numbers)
                number = static_cast<float>(dice_.Roll(2000)) / 2048.0f;
            std::memcpy(&value, numbers, sizeof(value));
        }
    }

    Dice& dice_;
    Memory& memory_;
    const std::vector<const Block*>* earlier_ = nullptr;
};

template <class T>
const Block* MakeBlock(Kind kind, Dice& dice, Memory& memory, const Model& model,
                       const std::vector<const Block*>& earlier, int wrong, std::vector<bool (*)(Kind)>* holds)
{
    for (;;)
    {
        Maker maker(dice, memory);
        maker.version = model.version;
        maker.userVersion = model.userVersion;
        maker.userVersion2 = model.userVersion2;
        maker.LinksTo(earlier);
        maker.wrong = wrong;
        T* block = memory.Take<T>(1);
        new (block) T();
        block->kind = kind;
        Fields(maker, *block);
        if (maker.refused)
            continue;
        if (holds)
            *holds = maker.holds;
        return block;
    }
}

const Block* MakeKind(Kind kind, Dice& dice, Memory& memory, const Model& model,
                      const std::vector<const Block*>& earlier, int wrong = -1,
                      std::vector<bool (*)(Kind)>* holds = nullptr)
{
    switch (kind)
    {
#define SEPTIM_MODELS_X(name, Struct)                                                                                  \
    case Kind::name:                                                                                                   \
        return MakeBlock<Struct>(kind, dice, memory, model, earlier, wrong, holds);
        SEPTIM_MODELS_KINDS(SEPTIM_MODELS_X)
#undef SEPTIM_MODELS_X
    default:
        return nullptr;
    }
}

struct FileVersion
{
    std::uint32_t version, user, user2;
};
constexpr FileVersion VERSIONS[] = {
    {Version(20, 0, 0, 5), 11, 11}, {Version(20, 0, 0, 4), 11, 11},  {Version(20, 0, 0, 4), 10, 11},
    {Version(20, 0, 0, 5), 0, 0},   {Version(10, 4, 0, 1), 10, 9},   {Version(10, 2, 0, 0), 10, 11},
    {Version(10, 2, 0, 0), 10, 6},  {Version(10, 1, 0, 106), 10, 5}, {Version(10, 1, 0, 101), 10, 4},
    {Version(10, 1, 0, 0), 0, 0},   {Version(10, 0, 1, 2), 0, 0},    {Version(10, 0, 1, 0), 0, 0},
    {Version(4, 2, 2, 0), 0, 0},    {Version(4, 2, 1, 0), 0, 0},
};

using Extras = std::vector<std::pair<std::size_t, const Block*>>;

// A file with every kind of block. extra: blocks that are put in as they are, each at its place.
Bytes EveryKind(const FileVersion& v, std::uint64_t seed, const Extras& extra = {})
{
    Dice dice{seed};
    Model model;
    model.memory = std::make_unique<Memory>(1 << 20, std::size_t{1} << 28);
    model.version = v.version;
    model.userVersion = v.user;
    model.userVersion2 = v.user2;
    model.headLine = "Gamebryo File Format, Version made up";
    std::vector<const Block*> blocks;
    const auto putExtra = [&]
    {
        for (const auto& [place, block] : extra)
        {
            if (place == blocks.size())
                blocks.push_back(block);
        }
    };
    for (std::uint16_t kind = 1; kind < static_cast<std::uint16_t>(Kind::Count); ++kind)
    {
        putExtra();
        blocks.push_back(MakeKind(static_cast<Kind>(kind), dice, *model.memory, model, blocks));
    }
    putExtra();
    model.blocks = {blocks.data(), static_cast<std::uint32_t>(blocks.size())};
    const Link root{0};
    model.roots = {&root, 1};
    return WriteBack(model);
}

TEST_CASE("models small file by hand")
{
    Hand hand;
    hand.Start({"NiNode", "BSXFlags", "NiTriStrips", "NiTriStripsData"}, {0, 1, 2, 3});
    // A node with extra data, moved and turned.
    hand.S("Scene Root").I(1).I(1).I(-1).W(14);
    hand.F({1, 2, 3}).F({0, -1, 0, 1, 0, 0, 0, 0, 1}).F(2).I(0).I(-1).I(1).I(2).I(0);
    hand.S("BSX").I(3);
    hand.NameAndFlags("strips").Unmoved().I(0).I(-1).I(3).I(-1).B(0);
    // Four points with normals, tangents and one set of places in the picture, in two strips.
    hand.I(0).W(4).B(7).B(0).B(1).F({0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0}).W(0x1001).B(1);
    for (int i = 0; i < 4; ++i)
        hand.F({0, 0, 1});
    for (int i = 0; i < 4; ++i)
        hand.F({1, 0, 0});
    for (int i = 0; i < 4; ++i)
        hand.F({0, 1, 0});
    hand.F({0.5f, 0.5f, 0}).F(0.75f).B(0).F({0, 0, 1, 0, 0, 1, 1, 1}).W(0x4000).I(-1);
    hand.W(3).W(2).W(4).W(3).B(1).W(0).W(1).W(2).W(3).W(2).W(1).W(0);
    hand.I(1).I(0);

    const auto model = Read(hand.bytes);
    REQUIRE(model != nullptr);
    CHECK_EQ(model->version, Version(20, 0, 0, 5));
    CHECK_EQ(model->userVersion, 11u);
    CHECK(model->headLine == "Gamebryo File Format, Version 20.0.0.5");
    CHECK(model->madeBy[0] == Text("me\0", 3));
    CHECK_EQ(model->blocks.size(), 4u);
    CHECK_EQ(model->unknown, 0u);
    REQUIRE(model->roots.size() == 1);

    const Node* node = model->Get<Node>(model->roots[0]);
    REQUIRE(node != nullptr);
    CHECK(node->name == "Scene Root");
    CHECK_EQ(node->flags, 14);
    CHECK_EQ(node->translation.z, 3.0f);
    CHECK_EQ(node->rotation.m[1], -1.0f);
    CHECK_EQ(node->rotation.m[3], 1.0f);
    CHECK_EQ(node->scale, 2.0f);
    REQUIRE(node->extraData.size() == 1);
    REQUIRE(node->children.size() == 1);
    const NumberExtra* flags = model->Get<NumberExtra>(node->extraData[0]);
    REQUIRE(flags != nullptr);
    CHECK(flags->kind == Kind::BSXFlags);
    CHECK_EQ(flags->value, 3u);

    const Shape* shape = model->Get<Shape>(node->children[0]);
    REQUIRE(shape != nullptr);
    CHECK(shape->kind == Kind::NiTriStrips);
    CHECK(model->Get<Node>(node->children[0]) == nullptr);
    CHECK(model->Get<Placed>(node->children[0]) == shape);
    CHECK(model->Get<Node>(shape->skin) == nullptr);
    const StripsData* data = model->Get<StripsData>(shape->data);
    REQUIRE(data != nullptr);
    CHECK_EQ(data->vertices.size(), 4u);
    CHECK_EQ(data->vertices[1].x, 1.0f);
    CHECK_EQ(data->normals[3].z, 1.0f);
    CHECK_EQ(data->tangents[2].x, 1.0f);
    CHECK_EQ(data->bitangents[0].y, 1.0f);
    CHECK_EQ(data->UvSets(), 1u);
    CHECK_EQ(data->uvs[3].x, 1.0f);
    CHECK(data->colors.empty());
    CHECK_EQ(data->radius, 0.75f);
    CHECK_EQ(data->changes, 0x4000);
    CHECK_EQ(data->lengths.size(), 2u);
    CHECK_EQ(data->points.size(), 7u);
    CHECK_EQ(data->points[4], 2);
    const std::vector<Triangle> triangles = TrianglesOf(data->lengths, data->points);
    REQUIRE(triangles.size() == 3 && data->triangleCount == 3);
    CHECK(triangles[0].a == 0 && triangles[0].b == 1 && triangles[0].c == 2);
    CHECK(triangles[1].a == 2 && triangles[1].b == 1 && triangles[1].c == 3);
    CHECK(triangles[2].a == 2 && triangles[2].b == 1 && triangles[2].c == 0);

    CHECK(WriteBack(*model) == hand.bytes);
}

TEST_CASE("models names of a sequence come out of its palette")
{
    Hand hand;
    hand.Start({"NiControllerSequence", "NiStringPalette"}, {0, 1});
    hand.S("Idle").I(1).I(1);
    hand.I(-1).I(-1).B(30).I(1).I(0).I(-1).I(6).I(10000).I(8);
    hand.F(1).I(-1).I(0).F(1).F(0).F(2.5f).I(-1).S("Bip01").I(1);
    const std::string texts("Bip01\0A\0Bc\0", 11);
    hand.S(texts).I(11).I(1).I(0);
    const auto model = Read(hand.bytes);
    REQUIRE(model != nullptr);
    const Sequence* sequence = model->Get<Sequence>(Link{0});
    REQUIRE(sequence != nullptr);
    CHECK_EQ(sequence->stop, 2.5f);
    REQUIRE(sequence->targets.size() == 1);
    const SequenceTarget& target = sequence->targets[0];
    CHECK_EQ(target.priority, 30);
    CHECK(target.node == "Bip01");
    CHECK(target.property.empty());
    CHECK(target.controllerKind == "A");
    CHECK(target.variable1.empty()); // Past the end.
    CHECK(target.variable2 == "Bc");
    CHECK(WriteBack(*model) == hand.bytes);
}

TEST_CASE("models keys of each type")
{
    Hand hand;
    hand.Start({"NiTransformData"}, {0});
    hand.I(2).I(3).F({0, 1, 0, 0, 0, 0.1f, 0.2f, 0.3f}).F({1, 0, 1, 0, 0, 0.4f, 0.5f, 0.6f});
    hand.I(1).I(2).F({0.5f, 1, 2, 3, 4, 5, 6, 7, 8, 9});
    hand.I(2).I(1).F({0, 1}).F({2, 3});
    hand.I(1).I(0);
    const auto model = Read(hand.bytes);
    REQUIRE(model != nullptr);
    const TransformData* data = model->Get<TransformData>(Link{0});
    REQUIRE(data != nullptr);
    CHECK_EQ(data->rotations.count, 2u);
    CHECK_EQ(data->rotations.Time(1), 1.0f);
    CHECK_EQ(data->rotations.Value(1)[1], 1.0f);
    CHECK_EQ(data->rotations.More(1)[2], 0.6f);
    CHECK(data->translations.type == KeyType::Quadratic);
    CHECK_EQ(data->translations.Value(0)[2], 3.0f);
    CHECK_EQ(data->translations.More(0)[0], 4.0f);
    CHECK_EQ(data->translations.More(0)[3], 7.0f);
    CHECK_EQ(data->scales.Time(1), 2.0f);
    CHECK_EQ(data->scales.Value(1)[0], 3.0f);

    // Three lists of angles in the place of quaternions.
    Hand angles;
    angles.Start({"NiTransformData"}, {0});
    angles.I(1).I(4).I(1).I(1).F({0, 1}).I(0).I(1).I(2).F({3, 4, 5, 6}).I(0).I(0).I(1).I(0);
    const auto turned = Read(angles.bytes);
    REQUIRE(turned != nullptr);
    data = turned->Get<TransformData>(Link{0});
    REQUIRE(data != nullptr);
    CHECK_EQ(data->rotations.count, 0u);
    CHECK_EQ(data->angles[0].Value(0)[0], 1.0f);
    CHECK_EQ(data->angles[1].count, 0u);
    CHECK_EQ(data->angles[2].More(0)[1], 6.0f);
}

// What the blocks of all kinds below cannot show: that each value is what its name says.
TEST_CASE("models properties and collision by hand")
{
    Hand hand;
    hand.Start({"NiVertexColorProperty", "NiMaterialProperty", "NiStencilProperty", "bhkSphereShape", "bhkRigidBody",
                "bhkLimitedHingeConstraint", "bhkCollisionObject"},
               {0, 1, 2, 3, 4, 5, 6});
    hand.S("").I(0).I(-1).W(8).I(2).I(1);
    hand.S("").I(0).I(-1).F({1, 2, 3}).F({4, 5, 6}).F({7, 8, 9}).F({10, 11, 12}).F(13).F(14);
    hand.S("").I(0).I(-1).B(1).I(2).I(3).I(4).I(5).I(6).I(7).I(3);
    hand.I(5).F(1.5f);
    hand.I(3).B(4).B(5).W(6).I(0).I(0).I(0).I(0).I(0).B(1).B(0).W(100).W(0).W(0).B(4).B(5).W(6);
    for (int i = 0; i < 6; ++i)
        hand.W(0);
    hand.F({1, 2, 3, 0}).F({0.1f, 0.2f, 0.3f, 0.9f}).F({4, 5, 6, 0}).F({7, 8, 9, 0});
    for (int i = 0; i < 12; ++i)
        hand.F(static_cast<float>(i));
    hand.F({10, 11, 12, 0}).F({20, 21, 22, 23, 24, 25, 26, 27}).B(3).B(1).B(2).B(4).I(0).I(0).I(0).I(1).I(5).I(0);
    hand.I(1).I(4).I(1);
    for (int i = 0; i < 7; ++i)
        hand.F({static_cast<float>(i), 0, 0, 0});
    hand.F({-1, 1, 0.5f});
    hand.I(-1).W(1).I(4);
    hand.I(1).I(0);
    const auto model = Read(hand.bytes);
    REQUIRE(model != nullptr);

    const auto* colors = model->Get<VertexColorProperty>(Link{0});
    REQUIRE(colors != nullptr);
    CHECK_EQ(colors->flags, 8);
    CHECK_EQ(colors->vertexMode, 2u);
    CHECK_EQ(colors->lightingMode, 1u);
    const auto* material = model->Get<MaterialProperty>(Link{1});
    REQUIRE(material != nullptr);
    CHECK_EQ(material->ambient.r, 1.0f);
    CHECK_EQ(material->diffuse.r, 4.0f);
    CHECK_EQ(material->specular.r, 7.0f);
    CHECK_EQ(material->emissive.r, 10.0f);
    CHECK_EQ(material->glossiness, 13.0f);
    CHECK_EQ(material->alpha, 14.0f);
    const auto* stencil = model->Get<StencilProperty>(Link{2});
    REQUIRE(stencil != nullptr);
    CHECK_EQ(stencil->test, 2u);
    CHECK_EQ(stencil->mask, 4u);
    CHECK_EQ(stencil->onPass, 7u);
    CHECK_EQ(stencil->faces, 3u);

    const auto* object = model->Get<CollisionObject>(Link{6});
    REQUIRE(object != nullptr);
    const auto* body = model->Get<RigidBody>(object->body);
    REQUIRE(body != nullptr);
    CHECK_EQ(body->filter.layer, 4);
    CHECK_EQ(body->filter2.group, 6);
    CHECK_EQ(body->contactDelay, 100);
    CHECK_EQ(body->translation.z, 3.0f);
    CHECK_EQ(body->rotation.w, 0.9f);
    CHECK_EQ(body->velocity.x, 4.0f);
    CHECK_EQ(body->spin.x, 7.0f);
    CHECK_EQ(body->center.y, 11.0f);
    CHECK_EQ(body->mass, 20.0f);
    CHECK_EQ(body->friction, 23.0f);
    CHECK_EQ(body->restitution, 24.0f);
    CHECK_EQ(body->penetration, 27.0f);
    CHECK_EQ(body->motion, 3);
    CHECK_EQ(body->quality, 4);
    const auto* ball = As<RoundShape>(model->Get(body->shape));
    REQUIRE(ball != nullptr);
    CHECK_EQ(ball->material, 5u);
    CHECK_EQ(ball->radius, 1.5f);
    REQUIRE(body->constraints.size() == 1);
    const auto* hinge = As<LimitedHingeConstraint>(model->Get(body->constraints[0]));
    REQUIRE(hinge != nullptr);
    CHECK_EQ(hinge->bodies[0].block, 4);
    CHECK_EQ(hinge->hinge.axisA.x, 1.0f);
    CHECK_EQ(hinge->hinge.pivotB.x, 4.0f);
    CHECK_EQ(hinge->hinge.perpendicularB2.x, 6.0f);
    CHECK_EQ(hinge->hinge.least, -1.0f);
    CHECK_EQ(hinge->hinge.friction, 0.5f);
}

TEST_CASE("models the parts of a packed shape stand with its data")
{
    // First the shape, so that the order shows what belongs to which.
    Hand hand;
    hand.Start({"bhkPackedNiTriStripsShape", "hkPackedNiTriStripsData"}, {0, 1});
    hand.I(0).I(7).F(0.1f).I(0).F({1, 1, 1, 0, 0.1f, 1, 1, 1, 0}).I(1);
    hand.I(1).W(0).W(1).W(2).W(9).F({0, 0, 1}).I(3).F({0, 0, 0, 1, 0, 0, 0, 1, 0});
    hand.W(2).B(1).B(0).W(0).I(2).I(5).B(13).B(0).W(0).I(1).I(6);
    hand.I(1).I(0);
    const auto model = Read(hand.bytes);
    REQUIRE(model != nullptr);
    CHECK_EQ(model->blocks[0]->size, 56u);
    const PackedShape* shape = model->Get<PackedShape>(Link{0});
    REQUIRE(shape != nullptr);
    const PackedShapeData* data = model->Get(shape->data);
    REQUIRE(data != nullptr);
    REQUIRE(data->parts.size() == 2);
    CHECK_EQ(data->parts[1].filter.layer, 13);
    CHECK_EQ(data->parts[1].vertexCount, 1u);
    CHECK_EQ(data->parts[1].material, 6u);
    CHECK_EQ(data->triangles[0].welding, 9);
    CHECK_EQ(data->from, shape->from + 56);
    CHECK(WriteBack(*model) == hand.bytes);
}

TEST_CASE("models turning keys go the short way round")
{
    Hand hand;
    hand.Start({"NiTransformData"}, {0});
    // The second is the same turn as the first with all signs turned round. The third follows the second as it is then.
    hand.I(3).I(1).F({0, 1, 0, 0, 0}).F({1, -1, 0, 0, 0}).F({2, -0.6f, -0.8f, 0, 0}).I(0).I(0).I(1).I(0);
    const auto model = Read(hand.bytes);
    REQUIRE(model != nullptr);
    const TransformData* data = model->Get<TransformData>(Link{0});
    REQUIRE(data != nullptr);
    CHECK_EQ(data->rotations.Value(1)[0], 1.0f);
    CHECK_EQ(data->rotations.Value(2)[0], 0.6f);
    CHECK_EQ(data->rotations.Value(2)[1], 0.8f);
    CHECK_EQ(data->rotations.Time(2), 2.0f);
}

TEST_CASE("models a text can say that there is none")
{
    Hand hand;
    hand.Start({"NiStringExtraData"}, {0});
    hand.I(-1).S("text").I(1).I(0);
    const auto model = Read(hand.bytes);
    REQUIRE(model != nullptr);
    const TextExtra* extra = model->Get<TextExtra>(Link{0});
    REQUIRE(extra != nullptr);
    CHECK(extra->name.empty());
    CHECK(extra->text == "text");
}

TEST_CASE("models old frames")
{
    // Each block begins with its kind, and extra data forms a chain.
    Hand old;
    old.Raw("NetImmerse File Format, Version 4.2.1.0\n").I(0x04020100).I(3);
    old.S("NiNode").S("top").I(1).I(-1).W(12).Unmoved().F({0, 0, 0}).I(0).B(1).I(1).F({1, 2, 3});
    old.F({1, 0, 0, 0, 1, 0, 0, 0, 1}).F({4, 5, 6}).I(0).I(0);
    old.S("NiStringExtraData").I(2).I(5).S("one").S("NiStringExtraData").I(-1).I(5).S("two").I(1).I(0);
    const auto model = Read(old.bytes);
    REQUIRE(model != nullptr);
    const Node* node = model->Get<Node>(Link{0});
    REQUIRE(node != nullptr);
    CHECK(node->name == "top");
    REQUIRE(node->bound != nullptr);
    CHECK_EQ(node->bound->size.z, 6.0f);
    REQUIRE(node->extraData.size() == 2); // As a list, like in newer files.
    CHECK_EQ(node->extraData[1].block, 2);
    CHECK_EQ(node->from, 48u); // With its kind.
    CHECK_EQ(model->blocks[2]->from + model->blocks[2]->size + 8, old.bytes.size());
    CHECK(WriteBack(*model) == old.bytes);

    // A zero before each block, but after the shape in a block that begins with one.
    Hand shapes;
    shapes.Raw("NetImmerse File Format, Version 10.0.1.0\n").I(0x0A000100).I(2).W(2).S("bhkSphereShape");
    shapes.S("bhkConvexSweepShape").W(0).W(1).I(0);
    shapes.I(0).I(3).F(0.5f).I(0).I(0).I(9).F(0.1f).I(77).F({20, 5}).I(1).I(1);
    const auto swept = Read(shapes.bytes);
    REQUIRE(swept != nullptr);
    const SweepShape* sweep = swept->Get<SweepShape>(Link{1});
    REQUIRE(sweep != nullptr);
    CHECK_EQ(sweep->shape.block, 0);
    CHECK_EQ(sweep->material, 9u);
    CHECK_EQ(sweep->raws[1], 5.0f);
    CHECK(WriteBack(*swept) == shapes.bytes);
}

TEST_CASE("models every kind in every version comes back the same")
{
    for (const FileVersion& v : VERSIONS)
    {
        for (std::uint64_t seed = 1; seed <= 20; ++seed)
        {
            const Bytes bytes = EveryKind(v, seed);
            const auto model = Read(bytes);
            REQUIRE(model != nullptr);
            CHECK_EQ(model->blocks.size(), static_cast<std::size_t>(Kind::Count) - 1);
            CHECK_EQ(model->unknown, 0u);
            CHECK(model->rest.empty());
            CHECK(WriteBack(*model) == bytes);
            // The blocks follow each other without a gap, up to the closing list of one link.
            for (std::size_t i = 1; i < model->blocks.size(); ++i)
                CHECK_EQ(model->blocks[i]->from, model->blocks[i - 1]->from + model->blocks[i - 1]->size);
            CHECK_EQ(model->blocks[model->blocks.size() - 1]->from + model->blocks[model->blocks.size() - 1]->size + 8,
                     bytes.size());
            for (std::uint16_t kind = 1; kind < static_cast<std::uint16_t>(Kind::Count); ++kind)
                CHECK(model->blocks[kind - 1u]->kind == static_cast<Kind>(kind));
        }
    }
}

TEST_CASE("models what stands after the end is kept")
{
    Bytes bytes = EveryKind(VERSIONS[0], 1);
    const std::size_t size = bytes.size();
    bytes.insert(bytes.end(), {1, 2, 3});
    const auto model = Read(bytes);
    REQUIRE(model != nullptr);
    CHECK_EQ(model->rest.size(), 3u);
    CHECK(WriteBack(*model) == bytes);
    CHECK_EQ(bytes.size(), size + 3);
}

TEST_CASE("models unknown kinds are passed over")
{
    std::vector<std::uint8_t> content;
    for (int i = 0; i < 300; ++i)
        content.push_back(static_cast<std::uint8_t>(i * i * 7 + 3));
    UnknownBlock one, other;
    one.kindName = "NiFromAMod";
    one.bytes = {content.data(), 300};
    other.kindName = "NiOther";
    other.bytes = {content.data() + 100, 41};
    UnknownBlock longer = one; // The same kind with another length.
    longer.bytes = {content.data() + 9, 211};

    struct Try
    {
        std::vector<std::pair<std::size_t, const Block*>> extra;
        std::vector<std::pair<std::size_t, std::size_t>> found; // Place and size.
    };
    const std::size_t last = static_cast<std::size_t>(Kind::Count) - 1;
    const Try tries[] = {
        {{{50, &one}}, {{50, 300}}},
        {{{4, &one}, {60, &other}}, {{4, 300}, {60, 41}}},
        {{{last, &one}}, {{last, 300}}},
        {{{20, &one}, {90, &one}}, {{20, 300}, {90, 300}}},
        {{{20, &one}, {90, &longer}}, {{20, 300}, {90, 211}}},
        // Next to each other: the first gets the bytes of both.
        {{{70, &one}, {71, &other}}, {{70, 341}, {71, 0}}},
    };
    for (const Try& t : tries)
    {
        const Bytes bytes = EveryKind(VERSIONS[0], 5, t.extra);
        CHECK(ErrorOf(bytes).find("(NiFromAMod), byte ") != std::string::npos); // Refused if nobody asks for a guess.
        const auto model = Read(bytes, true);
        REQUIRE(model != nullptr);
        CHECK_EQ(model->unknown, t.found.size());
        CHECK_EQ(model->blocks.size(), last + t.extra.size());
        for (const auto& [place, size] : t.found)
        {
            const UnknownBlock* unknown = As<UnknownBlock>(model->blocks[place]);
            REQUIRE(unknown != nullptr);
            CHECK_EQ(unknown->bytes.size(), size);
            CHECK(unknown->kindName == (place == 71 || place == 60 ? "NiOther" : "NiFromAMod"));
        }
        CHECK(WriteBack(*model) == bytes);
    }
}

TEST_CASE("models several threads at once")
{
    const Bytes bytes = EveryKind(VERSIONS[0], 9);
    const auto shared = Read(bytes);
    REQUIRE(shared != nullptr);
    std::vector<int> good(4, 0);
    std::vector<std::thread> threads;
    for (int& mine : good)
    {
        threads.emplace_back(
            [&bytes, &shared, &mine]
            {
                for (int i = 0; i < 50; ++i)
                {
                    std::string error;
                    const auto model = ReadModel(bytes.data(), bytes.size(), error);
                    mine += model && WriteBack(*model) == bytes && WriteBack(*shared) == bytes;
                }
            });
    }
    for (std::thread& thread : threads)
        thread.join();
    for (int mine : good)
        CHECK_EQ(mine, 50);
}

// Nothing is checked here but that it can be read: how long it takes depends on the computer.
TEST_CASE("models speed, for the log")
{
    using Clock = std::chrono::steady_clock;
    const auto measure = [](const char* what, const Bytes& bytes, int times)
    {
        double best = 1e9;
        for (int i = 0; i < times; ++i)
        {
            std::string error;
            const auto start = Clock::now();
            const auto model = ReadModel(bytes.data(), bytes.size(), error);
            best = std::min(best, std::chrono::duration<double, std::milli>(Clock::now() - start).count());
            CHECK(model != nullptr);
        }
        std::printf("  %s: %.4f ms per file, %.3f ms per MB\n", what, best,
                    best * 1e6 / static_cast<double>(bytes.size()));
    };
    measure("every kind once", EveryKind(VERSIONS[0], 3), 50);

    Hand large;
    large.Start({"NiTriStripsData"}, {0});
    large.I(0).W(60000).W(0).B(1);
    large.bytes.resize(large.bytes.size() + 60000 * 12);
    large.W(1).B(1);
    large.bytes.resize(large.bytes.size() + 60000 * 12);
    large.F({0, 0, 0, 1}).B(0);
    large.bytes.resize(large.bytes.size() + 60000 * 8);
    large.W(0).I(-1).W(0).W(0).B(1).I(1).I(0);
    measure("one large shape", large.bytes, 50);
}

TEST_CASE("damaged: what is said about it")
{
    CHECK(ErrorOf({}) == "byte 0: this is not a model file");
    CHECK(ErrorOf(Hand().Raw("Gamebryo File Format, Version 20.0.0.5").bytes) == "byte 0: this is not a model file");
    CHECK(ErrorOf(Hand().Raw("Gamebryo File Format, Version 20.2.0.7\n").I(0x14020007).I(0).bytes) ==
          "byte 43: the version is too new for the game");
    CHECK(ErrorOf(Hand().Raw("NetImmerse File Format, Version 4.0.0.2\n").I(0x04000002).I(0).bytes) ==
          "byte 44: the version is too old for the game");
    // The game goes by the number, not by the text before it.
    CHECK(ErrorOf(Hand().Raw("Some File Format, whatever\n").I(0x0A000100).I(0).W(0).I(0).I(0).bytes) == "it was read");
    CHECK(ErrorOf(Hand().Raw("Gamebryo File Format, Version 20.0.0.5\n").I(0x14000005).B(1).I(12).I(0).bytes)
              .find("a user version that is too new for the game") != std::string::npos);
    Hand big;
    big.Raw("Gamebryo File Format, Version 20.0.0.5\n").I(0x14000005).B(0);
    CHECK(ErrorOf(big.bytes) == "byte 44: a file for another kind of computer");

    Hand many;
    many.Raw("Gamebryo File Format, Version 20.0.0.5\n").I(0x14000005).B(1).I(0).I(0xFFFFFFFF).I(0).I(0);
    CHECK(ErrorOf(many.bytes).find("more blocks than fit in the file") != std::string::npos);

    Hand link;
    link.Start({"NiNode"}, {0}).SmallNode("n", {7}).I(1).I(0);
    CHECK(ErrorOf(link.bytes).find("block 0 (NiNode), byte ") == 0);
    CHECK(ErrorOf(link.bytes).find("a link to a block that does not exist") != std::string::npos);

    Hand shorter;
    shorter.Start({"NiNode"}, {0}).SmallNode("n", {});
    CHECK(ErrorOf(shorter.bytes).find("the file ends too early") != std::string::npos);
    shorter.bytes.resize(shorter.bytes.size() - 6);
    CHECK(ErrorOf(shorter.bytes).find("block 0 (NiNode)") == 0);

    Hand kind;
    kind.Start({"NiNode"}, {1}).SmallNode("n", {});
    CHECK(ErrorOf(kind.bytes).find("a block of a kind that is not in the list") != std::string::npos);

    Hand unknown;
    unknown.Start({"Ni\nBad", "NiNode"}, {0, 1}).I(5);
    CHECK(ErrorOf(unknown.bytes).find("block 0 (?), byte ") == 0);
    CHECK(ErrorOf(unknown.bytes).find("a kind that is not known") != std::string::npos);
    CHECK(ErrorOf(unknown.bytes, true).find("the next block cannot be found") != std::string::npos);

    // A node cannot have a property as its child.
    Hand family;
    family.Start({"NiNode", "NiSpecularProperty"}, {0, 1}).SmallNode("n", {1}).S("").I(0).I(-1).W(0).I(1).I(0);
    CHECK(ErrorOf(family.bytes).find("a link to a block that does not belong there") != std::string::npos);
}

// Every link of every kind, led to blocks of kinds that do not belong there.
TEST_CASE("damaged: links to a wrong kind")
{
    std::size_t links = 0, tried = 0;
    for (const FileVersion& v : {VERSIONS[0], VERSIONS[4], VERSIONS[9], VERSIONS[11], VERSIONS[13]})
    {
        for (std::uint16_t k = 1; k < static_cast<std::uint16_t>(Kind::Count); ++k)
        {
            const Kind kind = static_cast<Kind>(k);
            // A file with a block of the wrong kind and one of this kind. Its n-th link is wrong; at -1 none is.
            std::vector<bool (*)(Kind)> holds;
            const auto file = [&](Kind wrongKind, int n)
            {
                Dice dice{std::uint64_t{k} * 7 + 1}, other{3};
                Model model;
                model.memory = std::make_unique<Memory>(1 << 12, std::size_t{1} << 24);
                model.version = v.version;
                model.userVersion = v.user;
                model.userVersion2 = v.user2;
                model.headLine = "Gamebryo File Format, Version made up";
                const Block* blocks[] = {MakeKind(wrongKind, other, *model.memory, model, {}),
                                         MakeKind(kind, dice, *model.memory, model, {}, n, &holds)};
                model.blocks = {blocks, 2};
                const Link root{0};
                model.roots = {&root, 1};
                return WriteBack(model);
            };
            CHECK(ErrorOf(file(Kind::NiNode, -1)) == "it was read");
            const auto all = holds;
            links += all.size();
            for (std::size_t n = 0; n < all.size(); ++n)
            {
                for (std::uint16_t w = static_cast<std::uint16_t>(1 + (n + k) % 7);
                     w < static_cast<std::uint16_t>(Kind::Count); w = static_cast<std::uint16_t>(w + 7))
                {
                    if (all[n](static_cast<Kind>(w)))
                        continue;
                    ++tried;
                    const std::string error = ErrorOf(file(static_cast<Kind>(w), static_cast<int>(n)));
                    if (!CHECK(error.find("block 1 (") == 0 &&
                               error.find("a link to a block that does not belong there") != std::string::npos))
                        std::printf("  kind %d, link %d, to kind %d: %s\n", k, static_cast<int>(n), w, error.c_str());
                }
            }
        }
    }
    CHECK(links > 2000);
    CHECK(tried > 20000);
}

TEST_CASE("damaged: the rest of the file is zeros")
{
    // The shape and its data then read as empty ones, and all their links lead to block 0.
    Hand hand;
    hand.Start({"NiNode", "NiTriShape", "NiTriShapeData"}, {0, 1, 2}).SmallNode("n", {1});
    hand.bytes.resize(hand.bytes.size() + 5000);
    CHECK(ErrorOf(hand.bytes).find("block 1 (NiTriShape)") == 0);
    CHECK(ErrorOf(hand.bytes).find("a link to a block that does not belong there") != std::string::npos);
}

TEST_CASE("damaged: turns about three axes stand there once")
{
    for (int times : {1, 2, 3, 0x7FFFFFFF})
    {
        Hand hand;
        hand.Start({"NiTransformData"}, {0});
        hand.I(times).I(4).I(0).I(0).I(0).I(0).I(0).I(1).I(0);
        CHECK((ErrorOf(hand.bytes) == "it was read") == (times == 1));
    }
}

TEST_CASE("damaged: blocks that contain themselves")
{
    Hand self;
    self.Start({"NiNode"}, {0}).SmallNode("n", {0}).I(1).I(0);
    CHECK(ErrorOf(self.bytes) == "block 0 (NiNode), it contains itself");

    Hand round;
    round.Start({"NiNode"}, {0, 0, 0});
    round.SmallNode("a", {1}).SmallNode("b", {-1, 2}).SmallNode("c", {0}).I(1).I(0);
    CHECK(ErrorOf(round.bytes).find("it contains itself") != std::string::npos);

    // The same child twice is fine, but not thirty times deep: that would be a thousand million blocks.
    for (int deep : {3, 30})
    {
        Hand twice;
        twice.Start({"NiNode"}, std::vector<int>(static_cast<std::size_t>(deep), 0));
        for (int i = 1; i < deep; ++i)
            twice.SmallNode("n", {i, i});
        twice.SmallNode("n", {}).I(1).I(0);
        const std::string error = ErrorOf(twice.bytes);
        if (deep == 3)
            CHECK(error == "it was read");
        else
            CHECK(error.find("it contains the same blocks too often") != std::string::npos);
    }

    // A long row is no problem.
    Hand row;
    row.Start({"NiNode"}, std::vector<int>(60000, 0));
    for (int i = 1; i < 60000; ++i)
        row.SmallNode("", {i});
    row.SmallNode("", {}).I(1).I(0);
    CHECK(Read(row.bytes) != nullptr);
}

TEST_CASE("damaged: cut off anywhere")
{
    for (const FileVersion& v : {VERSIONS[0], VERSIONS[7], VERSIONS[11], VERSIONS[13]})
    {
        const Bytes bytes = EveryKind(v, 2);
        // Some of these files are large, because a list in them is.
        const std::size_t step = std::max<std::size_t>(3, bytes.size() / 1500 | 1);
        for (std::size_t size = 0; size < bytes.size(); size += step)
        {
            // A copy of just this size, so that a check of the memory sees one byte too far.
            const Bytes part(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size));
            std::string error;
            CHECK(Read(part, error) == nullptr);
            CHECK(!error.empty());
        }
    }
}

TEST_CASE("damaged: extreme numbers everywhere")
{
    const std::uint32_t extremes[] = {0, 1, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x10000, 0x55555556};
    std::size_t read = 0, refused = 0;
    for (const FileVersion& v : {VERSIONS[0], VERSIONS[7], VERSIONS[11], VERSIONS[13]})
    {
        const Bytes good = EveryKind(v, 4);
        Bytes bytes = good;
        // Not every place: a mistake in the name of a kind starts a search each time, and that adds up.
        for (std::size_t at = 40 + (v.version & 7); at + 4 <= bytes.size(); at += 11)
        {
            std::memcpy(bytes.data() + at, &extremes[at % 7], 4);
            std::string error;
            ++(Read(bytes, error, at % 2 == 0) ? read : refused);
            std::memcpy(bytes.data() + at, good.data() + at, 4);
        }
    }
    CHECK(read > 0);
    CHECK(refused > 0);
}

TEST_CASE("damaged: an unknown kind that leads nowhere ends in time")
{
    // Zeros can be read as nearly anything, so this is the worst for the search.
    Hand hand;
    std::vector<int> types;
    for (int i = 0; i < 60; ++i)
        types.push_back(i % 2);
    hand.Start({"NiFromAMod", "NiNode"}, types);
    hand.bytes.resize(hand.bytes.size() + 200000);
    hand.I(5);
    const auto start = std::chrono::steady_clock::now();
    CHECK(!ErrorOf(hand.bytes, true).empty());
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(20));
}

TEST_CASE("damaged: an unknown kind before damaged blocks")
{
    // The search reads in its own way, so it gets its own damage. Copies, so that a check of the memory sees every byte
    // too far.
    std::vector<std::uint8_t> content(37, 5);
    UnknownBlock unknown;
    unknown.kindName = "NiFromAMod";
    unknown.bytes = {content.data(), 37};
    const std::uint32_t extremes[] = {0, 1, 0x7FFFFFFF, 0xFFFFFFFF, 0x10000};
    Dice dice{77};
    for (const std::size_t place : {std::size_t{10}, std::size_t{100}, std::size_t{180}})
    {
        const Bytes good = EveryKind(VERSIONS[0], 6, {{place, &unknown}});
        for (int i = 0; i < 40; ++i)
        {
            Bytes bytes = good;
            const std::size_t at = 6000 + dice.Roll(static_cast<std::uint32_t>(good.size() - 6010));
            std::memcpy(bytes.data() + at, &extremes[i % 5], 4);
            if (i % 4 == 3)
                bytes.resize(at);
            bytes.shrink_to_fit();
            std::string error;
            const auto model = Read(bytes, error, true);
            CHECK(model != nullptr || !error.empty());
        }
    }
}

TEST_CASE("damaged: small lists that ask for much memory")
{
    // Each empty texture is one byte in the file and sixteen in memory; each block two bytes and its struct.
    Hand hand;
    hand.Start({"NiTexturingProperty"}, {0});
    hand.S("").I(0).I(-1).I(2).I(7).B(0).B(0).B(0).B(0).B(0).B(0).B(0);
    const std::size_t count = 4000000;
    hand.I(static_cast<std::int64_t>(count));
    hand.bytes.resize(hand.bytes.size() + count);
    hand.I(1).I(0);
    const std::string error = ErrorOf(hand.bytes);
    CHECK(error.find("the file asks for too much memory") != std::string::npos);
}

} // namespace
