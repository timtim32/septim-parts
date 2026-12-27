#include "septim/rules/Liking.h"

#include "Sums.h"

namespace septim::rules
{
int LikingOf(const Acquaintance& of, const Settings& settings)
{
    const LikingSettings& s = settings.liking;
    const float responsibility = static_cast<float>(of.responsibility);
    float all = Cut(((s.personality * static_cast<float>(of.personality) + s.personalityBase) +
                     (s.othersPersonality * static_cast<float>(of.othersPersonality) + s.othersPersonalityBase)) /
                    2);
    if (!of.creature)
    {
        all += Cut(Held(s.fame * of.fame, -s.fameMost, s.fameMost));
        // A fault of the old game that stays: the number of the other's infamy stands where a base of -1 was meant, so
        // that a responsibility above 15 is enough to dislike infamy, and not one above 50. This part is not cut.
        all += Held((s.infamyResponsibility * responsibility + s.infamy) * (s.infamy * of.infamy), -s.infamyMost,
                    s.infamyMost);
        all += Cut(Held((s.bountyResponsibility * responsibility + s.bountyBase) * (s.bounty * of.bounty),
                        -s.bountyMost, s.bountyMost));
    }
    all += Cut(of.race * s.race);
    float groups = 0;
    for (const GroupLiking& group : of.groups)
        // A fault of the old game that stays: another number of half the size was meant for the rank, which so counts
        // twice as much.
        groups += group.likes * (s.groupBase + static_cast<float>(group.rank) * s.group);
    all += Cut(groups);
    if (of.weaponDrawn)
        all += Cut(s.weaponDrawn);
    if (of.ill)
        all += Cut(s.ill);
    all += Cut(of.own);
    return Whole(Held(Cut(all), 0, 100));
}

int MostFromTalking(int liking, int speechcraft, int his, const Settings& settings)
{
    const LikingSettings& s = settings.liking;
    const float likes = static_cast<float>(liking == 0 ? 1 : liking);
    const float most = Power(1 - likes / 100, s.talkCurve) *
                       (static_cast<float>(speechcraft) - static_cast<float>(his) + 100) * s.talk;
    return Whole(std::min(Cut(most), 100 - static_cast<float>(liking)));
}
float ShareOfTalking(Reaction reaction, Step speechcraft, const Settings& settings)
{
    const LikingSettings& s = settings.liking;
    switch (reaction)
    {
    case Reaction::Loves:
        return Out(s.loves);
    case Reaction::Likes:
        return Out(s.likes);
    case Reaction::Dislikes:
        return Out(s.dislikes);
    case Reaction::Hates:
        break;
    }
    return Out(speechcraft >= Step::Expert ? s.hatesExpert : s.hates);
}

int BribeCost(int level, int hisLevel, int speechcraft, int his, bool byMaster, const Settings& settings)
{
    const LikingSettings& s = settings.liking;
    const float skills = static_cast<float>(speechcraft) - static_cast<float>(his) - 100;
    const float cost = std::min(
        Cut(Power(s.bribeLevel * static_cast<float>(hisLevel) + static_cast<float>(level) - s.bribeSpeechcraft * skills,
                  s.bribeCostCurve) *
            s.bribeScale),
        s.bribeMost);
    return Whole(byMaster ? cost * s.bribeOfMaster : cost);
}
int BribeGives(int liking, int responsibility, int speechcraft, int his, const Settings& settings)
{
    const LikingSettings& s = settings.liking;
    return Whole(AtLeast(Power(100 - static_cast<float>(liking), s.bribeCurve) -
                             static_cast<float>(responsibility) / 10 +
                             (static_cast<float>(speechcraft) - static_cast<float>(his)) / 10,
                         0));
}

namespace
{
CrimeCosts Uncut(Crime crime, float value, const LikingSettings& s)
{
    switch (crime)
    {
    case Crime::Steal:
        return {Out(s.stealGold * (value == 0 ? 1 : value)), Out(s.stealLiking * value)};
    case Crime::PickPocket:
        return {Out(s.pocketGold), Out(s.pocketLiking)};
    case Crime::Trespass:
        return {Out(s.trespassGold), Out(s.trespassLiking)};
    case Crime::Attack:
        return {Out(s.attackGold), Out(s.attackLiking)};
    case Crime::StealHorse:
        return {Out(s.horseGold), Out(s.stealLiking * s.horseGold)};
    case Crime::Murder:
        return {Out(s.murderGold), Out(s.murderLiking)};
    }
    return {};
}
} // namespace

CrimeCosts CostsOf(Crime crime, float value, const Settings& settings)
{
    const CrimeCosts costs = Uncut(crime, value, settings.liking);
    return {costs.gold, Cut(costs.liking)};
}
bool RaisesAlarm(int liking, int responsibility, const Settings& settings)
{
    return static_cast<float>(liking) < settings.liking.alarm * static_cast<float>(responsibility);
}
float LikingOfWitness(float liking, int responsibility)
{
    return Out(liking * static_cast<float>(responsibility) / 100);
}
float LikingBackWhenPaid(float liking, int responsibility, bool victim)
{
    const float back = -LikingOfWitness(liking, responsibility);
    return Out(victim ? 2 * back : back);
}

int WishToFight(int aggression, int liking, float distance, std::optional<int> likesOther, const Settings& settings)
{
    const LikingSettings& s = settings.liking;
    if (aggression <= 0)
        return 0;
    float wish = (static_cast<float>(aggression) * s.fightAggression + s.fightBase) +
                 (s.fightLikingBase + s.fightLiking * static_cast<float>(liking)) +
                 std::min(s.fightDistanceBase + s.fightDistance * distance, 0.0f);
    if (likesOther && *likesOther > liking)
        wish += static_cast<float>(*likesOther) * s.fightFriend + s.fightFriendBase;
    return Whole(std::min(Cut(wish), 100.0f));
}
} // namespace septim::rules
