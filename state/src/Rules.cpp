#include "septim/state/Rules.h"

#include <cmath>

namespace septim::state
{
Rules RulesOf(const records::Records& records)
{
    Rules rules;
    if (const records::Setting* const hours = records.FindSetting("iHoursToRespawnCell"))
        if (const auto* const value = std::get_if<std::int32_t>(&hours->value))
            rules.hoursAway = *value;
    if (const records::Setting* const times = records.FindSetting("fLeveledLockMult"))
        if (const auto* const value = std::get_if<float>(&times->value); value != nullptr && std::isfinite(*value))
            rules.lockTimes = *value;
    return rules;
}

int LevelNow(const records::Lock& lock, int level, const Rules& rules)
{
    // Also of one that opens only with its key: when it goes with his level it comes out as 99, and can be picked. A
    // fault of the old game that stays.
    if (lock.leveled)
        return static_cast<int>(
            std::clamp(static_cast<float>(lock.level) + rules.lockTimes * static_cast<float>(level), 0.0f, 99.0f));
    return std::min<int>(lock.level, ONLY_WITH_KEY);
}

std::int64_t WholeHours(std::int64_t day, float hour)
{
    return 24 * day + (std::isfinite(hour) ? static_cast<std::int64_t>(std::clamp(hour, 0.0f, 1e6f)) : 0);
}
} // namespace septim::state
