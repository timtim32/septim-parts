// What the records of races, classes, skills, birth signs, global numbers, worlds, their ground and their water say.
//
//     World world;
//     if (Read(game, game.FindNamed("Tamriel"), world, error))
//         ...
//     Id number;
//     Land land;
//     if (game.FindLand(world.id, 3, -7, number, error) && Read(game, number, land, error))
//         Raise(land.heights);
//
// Every Read gives false, with the reason in `error`, when there is no such form, when it is of another kind, or when
// its bytes are damaged. A field that is left out has the value that stands here. Any other kind can be asked as bytes:
// Records::ReadFields. The settings of the game are in Records::Settings.
#ifndef SEPTIM_RECORDS_KINDS_H
#define SEPTIM_RECORDS_KINDS_H

#include "septim/records/Records.h"

namespace septim::records
{
enum Attribute : std::uint8_t
{
    STRENGTH,
    INTELLIGENCE,
    WILLPOWER,
    AGILITY,
    SPEED,
    ENDURANCE,
    PERSONALITY,
    LUCK
};
enum SkillNumber : std::uint8_t
{
    ARMORER = 12,
    ATHLETICS,
    BLADE,
    BLOCK,
    BLUNT,
    HAND_TO_HAND,
    HEAVY_ARMOUR,
    ALCHEMY,
    ALTERATION,
    CONJURATION,
    DESTRUCTION,
    ILLUSION,
    MYSTICISM,
    RESTORATION,
    ACROBATICS,
    LIGHT_ARMOUR,
    MARKSMAN,
    MERCANTILE,
    SECURITY,
    SNEAK,
    SPEECHCRAFT,
    NO_SKILL = 0xFF
};
enum class Way : std::uint8_t
{
    Combat,
    Magic,
    Stealth
};

// GLOB. The value of a new game: in play it changes.
struct Global
{
    Id id = 0;
    std::string editorName;
    char type = 's'; // s short, l long, f with a point. The value has a point for all three.
    float value = 0;
};

// Where two stand, the first is of a man and the second of a woman.
template <class T> using OfBoth = std::array<T, 2>;

// RACE.
struct Race
{
    struct Liking
    {
        Id whom; // Another race, or a group of people.
        std::int32_t much;
    };
    struct Bonus
    {
        std::uint8_t skill; // SkillNumber.
        std::int8_t much;
    };
    struct Part
    {
        std::string model, picture;
    };
    enum FacePart
    {
        HEAD,
        EAR_OF_MAN,
        EAR_OF_WOMAN,
        MOUTH,
        LOWER_TEETH,
        UPPER_TEETH,
        TONGUE,
        LEFT_EYE,
        RIGHT_EYE,
        FACE_PARTS
    };
    enum BodyPart
    {
        UPPER_BODY,
        LEGS,
        HANDS,
        FEET,
        TAIL, // The only one with a model.
        BODY_PARTS
    };

    Id id = 0;
    std::string editorName, name, text;
    std::vector<Id> spells;
    std::vector<Liking> likings;
    std::vector<Bonus> bonuses;
    OfBoth<float> height{1, 1}, weight{1, 1};
    bool playable = false;
    OfBoth<std::array<std::uint8_t, 8>> attributes{};
    OfBoth<Id> voice{}; // The race whose voice they have. 0: their own.
    OfBoth<Id> hair{};  // To begin with. 0: none is named.
    std::uint8_t hairColour = 0;
    // How far the shape of a face may go: PNAM and UNAM. In the game's files they are 5 and 3.
    float faceMost = 5, faceMostOther = 3;
    std::array<Part, FACE_PARTS> face;
    OfBoth<std::array<Part, BODY_PARTS>> body;
    std::vector<Id> hairs, eyes;                        // To choose from. All of them are there.
    std::vector<float> faceShape, faceUneven, faceTone; // The middle face: FGGS, FGGA and FGTS, for the faces part.
};

// CLAS.
struct Class
{
    Id id = 0;
    std::string editorName, name, text, picture;
    std::array<std::uint32_t, 2> attributes{}; // The favoured ones.
    Way way = Way::Combat;
    std::array<std::uint32_t, 7> skills{}; // The major ones.
    bool playable = false, guard = false;
    std::uint32_t services = 0; // What such a person buys, sells and does, one bit each.
    std::uint8_t teaches = 0;   // SkillNumber, and up to which level. 0: nothing, as no skill has that number.
    std::uint8_t teachesUpTo = 0;
};

// SKIL.
struct Skill
{
    Id id = 0;
    std::string editorName, text, picture;
    std::uint32_t skill = 0, attribute = 0;
    Way way = Way::Combat;
    std::array<float, 2> uses{};      // How much it grows by one use, and by a second way of use.
    std::array<std::string, 4> ranks; // The texts for an apprentice, a journeyman, an expert and a master.
};

// BSGN.
struct BirthSign
{
    Id id = 0;
    std::string editorName, name, text, picture;
    std::vector<Id> spells;
};

// LTEX.
struct GroundKind
{
    Id id = 0;
    std::string editorName;
    std::string picture; // Below "textures\landscape\".
    std::uint8_t material = 2, rough = 30, bounce = 30;
    std::uint8_t shine = 30;
    std::vector<Id> grasses;
};

// LAND. The points run from west to east, and the first row is the south.
struct Land
{
    static constexpr std::size_t SIDE = 33, POINTS = SIDE * SIDE; // 128 apart.
    static constexpr std::size_t PART_SIDE = 17, PART_POINTS = PART_SIDE * PART_SIDE;
    static constexpr float FLAT = -2048; // The height without a LAND, or with one that has no heights.

    struct Layer
    {
        Id ground = 0;             // An LTEX. 0: the default ground.
        std::vector<float> shares; // PART_POINTS of them, 0 to 1.
    };
    // Each of the four parts has 17 by 17 points: they share those in the middle.
    struct Part
    {
        Id ground = 0;             // Under all layers. 0: the default ground.
        std::vector<Layer> layers; // The first one lies lowest.
    };

    Id id = 0; // 0: there is none.
    bool flat = true;
    std::vector<float> heights;                // POINTS of them, always.
    std::vector<std::array<float, 3>> normals; // Of length 1. Empty when it is flat.
    std::vector<Colour> colours;               // Empty: all white.
    std::array<Part, 4> parts;                 // South-west, south-east, north-west, north-east.
};

// WATR.
struct Water
{
    // Rain on it, and something that moves in it.
    struct Waves
    {
        float force, speed, fading, damping, size;
    };

    Id id = 0;
    std::string editorName, picture;
    std::string material;     // "lava", for example.
    std::uint8_t covers = 75; // 0 to 100.
    bool hurts = false, mirrors = false;
    Id sound = 0;
    Id byDay = 0, byNight = 0, fromBelow = 0; // Other waters. 0: none.
    float windSpeed = 0.1f, windTurn = 90;
    float waveHeight = 0.5f, waveOften = 1;
    float sunStrength = 50;
    float mirror = 0.5f, mirrorFlat = 0.025f; // How much it mirrors, and how much more at a flat angle.
    std::array<float, 2> pictureMoves{};
    float fogNear = 27852.8f, fogFar = 163840;
    Colour shallow{0, 128, 128}, deep{0, 0, 25}, mirrored{255, 255, 255};
    std::uint8_t pictureMix = 50;
    Waves rain{0.1f, 0.6f, 0.985f, 2, 0.01f};
    Waves inside{0.4f, 0.6f, 0.985f, 10, 0.05f};
    std::uint16_t harm = 0;
};

// WRLD.
struct World
{
    struct Map
    {
        std::string picture;
        std::int32_t width = 0, height = 0;                   // In points.
        std::array<std::int16_t, 2> northWest{}, southEast{}; // Lands.
    };

    Id id = 0;
    std::string editorName, name;
    Id within = 0; // The world that it lies in. It has the ground and the water of that one.
    Id climate = 0;
    Id water = DEFAULT_WATER; // Also when it comes from the world around it.
    std::optional<Map> map;
    bool small = false, noTravel = false, oblivion = false, noWaterFarAway = false;
    std::array<float, 2> southWest{}, northEast{}; // The greatest that any file makes it.
    std::uint32_t music = 0;
};

// CONT, NPC_ and CREA: what such a chest, person or creature has at the start.
struct Contents
{
    struct Line
    {
        Id what = 0; // A thing, or a list from which some are drawn by lot.
        // In the game's files some are below 0: -5 here is given as 5.
        std::int32_t count = 0;
    };

    Id id = 0;
    std::vector<Line> lines;
    bool comesBack = false; // After some days it is filled anew. Read for a chest only.
};

bool Read(const Records& records, Id id, Contents& contents, std::string& error) noexcept;
bool Read(const Records& records, Id id, Global& global, std::string& error) noexcept;
bool Read(const Records& records, Id id, Race& race, std::string& error) noexcept;
bool Read(const Records& records, Id id, Class& one, std::string& error) noexcept;
bool Read(const Records& records, Id id, Skill& skill, std::string& error) noexcept;
bool Read(const Records& records, Id id, BirthSign& sign, std::string& error) noexcept;
bool Read(const Records& records, Id id, GroundKind& kind, std::string& error) noexcept;
// 0 for the number gives a flat land, as where FindLand finds none.
bool Read(const Records& records, Id id, Land& land, std::string& error) noexcept;
bool Read(const Records& records, Id id, Water& water, std::string& error) noexcept;
bool Read(const Records& records, Id id, World& world, std::string& error) noexcept;
} // namespace septim::records

#endif
