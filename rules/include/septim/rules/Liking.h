// How much somebody likes somebody, 0 to 100, and what comes of it: talking, bribes, crimes and fights.
#ifndef SEPTIM_RULES_LIKING_H
#define SEPTIM_RULES_LIKING_H

#include "septim/rules/Steps.h"

#include <optional>
#include <vector>

namespace septim::rules
{
// What a group that he is in thinks of a group, and the rank of the other in that one: -1 when he is not in it.
struct GroupLiking
{
    float likes = 0;
    int rank = -1;
};
struct Acquaintance
{
    int personality = 40, responsibility = 50; // Of him who likes or does not.
    bool creature = false;                     // He is one. Fame, infamy and bounty do not count then.
    // The other.
    int othersPersonality = 40;
    float fame = 0, infamy = 0, bounty = 0;
    bool weaponDrawn = false;
    bool ill = false; // The game never says so of anybody.
    // Between them.
    float race = 0; // What his race thinks of the other's.
    std::vector<GroupLiking> groups;
    float own = 0; // From talking, bribes, crimes and scripts.
};
int LikingOf(const Acquaintance& of, const Settings& settings);

// ---- Talking somebody round ----

// The most that one round can give.
int MostFromTalking(int liking, int speechcraft, int his, const Settings& settings);
// What he thinks of a way of talking. Which is which is fixed for each person.
enum class Reaction : unsigned char
{
    Loves,
    Likes,
    Dislikes,
    Hates,
};
// In percent of that.
float ShareOfTalking(Reaction reaction, Step speechcraft, const Settings& settings);

// ---- Bribes ----

int BribeCost(int level, int hisLevel, int speechcraft, int his, bool byMaster, const Settings& settings);
int BribeGives(int liking, int responsibility, int speechcraft, int his, const Settings& settings);

// ---- Crimes ----

enum class Crime : unsigned char
{
    Steal, // A thing.
    PickPocket,
    Trespass,
    Attack,
    StealHorse,
    Murder,
};
struct CrimeCosts
{
    float gold = 0;   // Not cut: half a coin goes to the bounty as it is.
    float liking = 0; // Of the victim, a whole number, not above 0.
};
CrimeCosts CostsOf(Crime crime, float value, const Settings& settings);
// Whether a witness raises the alarm.
bool RaisesAlarm(int liking, int responsibility, const Settings& settings);
// Of `liking` above, for a witness who is not the victim.
float LikingOfWitness(float liking, int responsibility);
// What everybody who knew of it, but for guards, gets back when the crime is paid off. A fault of the old game that
// stays: a victim with a responsibility above 50 likes the doer more than before, and one below 50 keeps a grudge.
float LikingBackWhenPaid(float liking, int responsibility, bool victim);

// ---- Starting a fight ----

// He starts one when this is above 0. `likesOther`: how much he likes the one whom the other is fighting, if any.
int WishToFight(int aggression, int liking, float distance, std::optional<int> likesOther, const Settings& settings);

} // namespace septim::rules

#endif
