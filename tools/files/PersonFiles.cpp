// Works out the numbers of the persons in a main file by their level, with the part `rules`, and holds them against the
// numbers that stand in the file.
//
//     person_files "<game>/Data/Oblivion.esm" [--names]
//
// The file says of most persons that their numbers go by their level. For those with a level of their own it also has
// the numbers that were worked out once: 8 attributes but for personality, 21 skills, health, magicka and fatigue. Some
// are from before their class was changed. Nothing that this prints belongs in the repository.
#include "septim/core/Files.h"
#include "septim/records/Kinds.h"
#include "septim/rules/Values.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>

using namespace septim;

namespace
{
int Wrong(const std::string& what)
{
    std::fprintf(stderr, "error: %s\n", what.c_str());
    return 1;
}

constexpr std::size_t SKILLS = 21, NUMBERS = SKILLS + 8 + 3;
constexpr const char* NAMES[] = {"skill", "attribute", "health", "magicka", "fatigue"};
using Numbers = std::array<int, NUMBERS>; // The skills, the attributes, and the three pools.
constexpr std::size_t ATTRIBUTE = SKILLS, HEALTH = SKILLS + 8;

// What this needs of a NPC_: FORMAT.md of records does not have it yet. The sizes are those of all in the file, and
// that the numbers come out says that the places are right. [file]
struct Person
{
    std::string name;
    std::uint32_t flags = 0;
    int level = 0;
    records::Id race = 0, own = 0;
    Numbers has{};
};
enum PersonFlag : std::uint32_t
{
    WOMAN = 0x1,
    BY_LEVEL = 0x10,       // Its numbers are worked out from the level.
    LEVEL_OF_PLAYER = 0x80 // The level is that of the player and some more.
};

int Two(const std::uint8_t* at) { return at[0] | at[1] << 8; }
std::uint32_t Four(const std::uint8_t* at)
{
    return static_cast<std::uint32_t>(Two(at)) | static_cast<std::uint32_t>(Two(at + 2)) << 16;
}

bool Read(const records::Records& game, records::Id id, Person& to, std::string& error)
{
    records::FormFields fields;
    if (!game.ReadFields(id, fields, error))
        return false;
    unsigned found = 0;
    for (const records::FormFields::One& one : fields.all)
    {
        const std::uint8_t* const at = fields.bytes.data() + one.at;
        const std::string kind = records::Text(one.kind);
        if (kind == "EDID")
            to.name.assign(reinterpret_cast<const char*>(at), one.size > 0 ? one.size - 1 : 0);
        else if (kind == "ACBS" && one.size == 16)
        {
            to.flags = Four(at);
            to.has[HEALTH + 1] = Two(at + 4);
            to.has[HEALTH + 2] = Two(at + 6);
            to.level = static_cast<std::int16_t>(Two(at + 10));
            found |= 1;
        }
        else if ((kind == "RNAM" || kind == "CNAM") && one.size == 4)
        {
            (kind == "RNAM" ? to.race : to.own) = game.NumberIn(one.file, Four(at));
            found |= kind == "RNAM" ? 2 : 4;
        }
        else if (kind == "DATA" && one.size == 33)
        {
            for (std::size_t i = 0; i < SKILLS; ++i)
                to.has[i] = at[i];
            to.has[HEALTH] = Two(at + SKILLS);
            for (std::size_t i = 0; i < 8; ++i)
                to.has[ATTRIBUTE + i] = at[SKILLS + 4 + i];
            found |= 8;
        }
    }
    if (found != 15)
        error = "a person without all of its fields: " + to.name;
    return found == 15;
}

struct Skills
{
    std::array<records::Skill, SKILLS> all;
};

Numbers Work(const Person& person, const records::Race& race, const records::Class& own, const Skills& skills)
{
    const rules::Settings game;
    const auto isMain = [&](std::uint32_t skill)
    {
        for (const std::uint32_t one : own.skills)
            if (one == skill)
                return true;
        return false;
    };
    const auto& ofRace = race.attributes[(person.flags & WOMAN) != 0 ? 1 : 0];
    Numbers out{};
    std::array<rules::AttributeCase, 8> attributes;
    for (std::uint32_t i = 0; i < SKILLS; ++i)
    {
        const std::uint32_t number = records::ARMORER + i;
        const records::Skill& skill = skills.all[i];
        int bonus = 0;
        for (const records::Race::Bonus& one : race.bonuses)
            bonus += one.skill == number ? one.much : 0;
        out[i] = rules::SkillByLevel(person.level, isMain(number), skill.way == own.way, bonus, game);
        if (skill.attribute < 8)
            ++(isMain(number) ? attributes[skill.attribute].mainSkills : attributes[skill.attribute].otherSkills);
    }
    for (std::uint32_t i = 0; i < 8; ++i)
    {
        attributes[i].ofRace = ofRace[i];
        attributes[i].level = person.level;
        attributes[i].first = own.attributes[0] == i;
        attributes[i].second = own.attributes[1] == i;
        out[ATTRIBUTE + i] = rules::AttributeByLevel(attributes[i], game);
    }
    const auto of = [&](records::Attribute one) { return out[ATTRIBUTE + one]; };
    const bool enduranceIsMain = own.attributes[0] == records::ENDURANCE || own.attributes[1] == records::ENDURANCE;
    out[HEALTH] = rules::HealthByLevel(of(records::STRENGTH), of(records::ENDURANCE), person.level, enduranceIsMain,
                                       static_cast<rules::ClassKind>(own.way), game);
    out[HEALTH + 1] = rules::MagickaByLevel(of(records::INTELLIGENCE), game);
    out[HEALTH + 2] = of(records::STRENGTH) + of(records::WILLPOWER) + of(records::AGILITY) + of(records::ENDURANCE);
    return out;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2)
        return Wrong("person_files \"<game>/Data/Oblivion.esm\" [--names]");
    const bool names = argc > 2 && std::strcmp(argv[2], "--names") == 0;
    const core::DiskFile disk(argv[1]);
    const files::Source source{disk.Size(),
                               [](const void* own, std::uint64_t from, void* to, std::size_t n)
                               { return static_cast<const core::DiskFile*>(own)->ReadAt(from, to, n); },
                               &disk};
    std::string error;
    records::Order order;
    std::unique_ptr<const records::Records> game;
    if (records::FindOrder({{"main.esm", 0, source}}, {"main.esm"}, order, error))
        game = records::Records::Open(order.files, {}, error);
    if (game == nullptr)
        return Wrong(error);

    Skills skills;
    for (const records::Id id : game->OfKind(records::Letters("SKIL")))
    {
        records::Skill one;
        if (!records::Read(*game, id, one, error))
            return Wrong(error);
        if (one.skill >= records::ARMORER && one.skill < records::ARMORER + SKILLS)
            skills.all[one.skill - records::ARMORER] = one;
    }

    int persons = 0, byLevel = 0, ownLevel = 0, exact = 0;
    std::map<int, int> off;              // How many numbers are other ones, and with how many persons.
    std::map<std::string, int> kindsOff; // Among those with few.
    for (const records::Id id : game->OfKind(records::Letters("NPC_")))
    {
        ++persons;
        Person person;
        if (!Read(*game, id, person, error))
            return Wrong(error);
        if ((person.flags & BY_LEVEL) == 0)
            continue;
        ++byLevel;
        if ((person.flags & LEVEL_OF_PLAYER) != 0)
            continue;
        ++ownLevel;
        records::Race race;
        records::Class own;
        if (!records::Read(*game, person.race, race, error) || !records::Read(*game, person.own, own, error))
            return Wrong(error);
        const Numbers out = Work(person, race, own, skills);
        int other = 0;
        std::string where;
        for (std::size_t i = 0; i < NUMBERS; ++i)
        {
            if (i == ATTRIBUTE + records::PERSONALITY || out[i] == person.has[i])
                continue;
            ++other;
            const std::size_t kind = i < ATTRIBUTE ? 0 : i < HEALTH ? 1 : i - HEALTH + 2;
            where += " " + std::string(NAMES[kind]) + " " + std::to_string(i < ATTRIBUTE ? i : i - ATTRIBUTE) + ": " +
                     std::to_string(out[i]) + " and " + std::to_string(person.has[i]) + ";";
            ++kindsOff[NAMES[kind]];
        }
        exact += other == 0;
        ++off[other];
        if (names && other > 0)
            std::printf("%s, level %d:%s\n", person.name.c_str(), person.level, where.c_str());
    }
    std::printf("%d persons, %d by their level, %d of them with a level of their own\n", persons, byLevel, ownLevel);
    std::printf("%d have all of their 31 numbers so\n", exact);
    for (const auto& [count, times] : off)
        std::printf("  %d numbers are other ones: %d persons\n", count, times);
    for (const auto& [kind, times] : kindsOff)
        std::printf("  %s: %d\n", kind.c_str(), times);
    return 0;
}
