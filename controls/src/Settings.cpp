#include "septim/controls/Settings.h"

#include "Sums.h"

#include <cstdint>

namespace septim::controls
{
namespace
{
constexpr std::string_view CONTROLS = "Controls", INTERFACE = "Interface";
constexpr std::string_view VERSION = "fVersion";
constexpr float GOOD_VERSION = 1.8f;
constexpr std::string_view MARK = "\xEF\xBB\xBF"; // Some programs put it before a text.

struct Number
{
    std::string_view section, name; // No section: a setting of the game, not of the ini.
    float& (*of)(Settings& settings);
};
#define NUMBER(section, name, member)                                                                                  \
    {                                                                                                                  \
        section, name, [](Settings& s) -> float& { return s.member; }                                                  \
    }
const Number NUMBERS[] = {
    NUMBER(CONTROLS, "fMouseSensitivity", mouse),
    NUMBER(CONTROLS, "bInvertYValues", invert),
    NUMBER(CONTROLS, "bUse Joystick", usePad),
    NUMBER(CONTROLS, "iLanguage", letters),
    NUMBER(CONTROLS, "iConsoleKey", consoleKey),
    NUMBER(CONTROLS, "iJoystickMoveLeftRight", walkAxisRight),
    NUMBER(CONTROLS, "iJoystickMoveFrontBack", walkAxisBack),
    NUMBER(CONTROLS, "iJoystickLookLeftRight", lookAxisRight),
    NUMBER(CONTROLS, "iJoystickLookUpDown", lookAxisDown),
    NUMBER(CONTROLS, "bSwapJoystickLookAxes", swapLookAxes),
    NUMBER(CONTROLS, "fJoystickMoveFBMult", walkTimesBack),
    NUMBER(CONTROLS, "fJoystickMoveLRMult", walkTimesRight),
    NUMBER(CONTROLS, "fJoystickLookUDMult", lookTimesDown),
    NUMBER(CONTROLS, "fJoystickLookLRMult", lookTimesRight),
    NUMBER(CONTROLS, "fJoystickLookSensitivity", stick),
    NUMBER(CONTROLS, "fJoystickLookAccelStart", stickStartsAt),
    NUMBER(CONTROLS, "fJoystickLookAccelTime", stickStartTime),
    NUMBER(CONTROLS, "bAnalogMovement", anyDirection),
    NUMBER(INTERFACE, "fKeyRepeatTime", repeatAfter),
    NUMBER(INTERFACE, "fKeyRepeatInterval", repeatEvery),
    NUMBER({}, "fPowerAttackDelay", strongStrikeAfter),
    NUMBER({}, "fVanityModeDelay", aroundAfter),
    NUMBER({}, "fVanityModeAutoDelay", byItselfAfter),
    NUMBER({}, "fVanityModeXMult", aroundRight),
    NUMBER({}, "fVanityModeYMult", aroundDown),
    NUMBER({}, "fVanityModeWheelMult", wheel),
    NUMBER({}, "fVanityModeWheelMin", nearest),
    NUMBER({}, "fVanityModeWheelMax", farthest),
    NUMBER({}, "fVanityModeWheelDeadMin", nearestDead),
    NUMBER({}, "fVanityModeForceDefault", seatDistance),
    NUMBER({}, "fVanityModeAutoXSpeed", byItselfTurns),
    NUMBER({}, "fVanityModeAutoYSpeed", byItselfSwings),
    NUMBER({}, "fVanityModeAutoYDegrees", byItselfHeight),
    NUMBER({}, "fMountedMaxLookingDown", horseDown),
    NUMBER({}, "fSittingMaxLookingDown", chairDown),
    NUMBER({}, "iHorseTurnDegreesPerSecond", horseTurns),
    NUMBER({}, "iHorseTurnDegreesRampUpPerSecond", horseTurnGrows),
    NUMBER({}, "iGFAttackOnPress", strikeRunsOn),
};
#undef NUMBER

const struct
{
    std::string_view name;
    Buttons Settings::*member;
} HOLDS[] = {
    {"MenuTransferOne", &Settings::giveOne},
    {"MenuTransferAll", &Settings::giveAll},
    {"MenuDropOne", &Settings::dropOne},
    {"MenuDropAll", &Settings::dropAll},
};

char Small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
bool Same(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (Small(a[i]) != Small(b[i]))
            return false;
    return true;
}
std::string_view Trimmed(std::string_view s)
{
    constexpr std::string_view BLANK = " \t\r";
    const std::size_t from = s.find_first_not_of(BLANK);
    return from == s.npos ? s.substr(0, 0) : s.substr(from, s.find_last_not_of(BLANK) - from + 1);
}

// ---- Numbers as text. Our own, because those of the language ask the country of the computer for the point. ----

std::optional<float> ToFloat(std::string_view s)
{
    std::size_t i = 0;
    const bool minus = !s.empty() && s[0] == '-';
    if (!s.empty() && (s[0] == '-' || s[0] == '+'))
        ++i;
    double digits = 0, below = 1;
    bool any = false, point = false;
    for (; i < s.size(); ++i)
    {
        if (s[i] == '.' && !point)
            point = true;
        else if (s[i] >= '0' && s[i] <= '9')
        {
            any = true;
            if (digits < 1e14) // More digits than that do not count, but they make the number larger.
            {
                digits = digits * 10 + (s[i] - '0');
                below *= point ? 10 : 1;
            }
            else if (!point)
                below /= 10;
        }
        else
            break;
    }
    // A remark may stand behind it.
    if (!any || (i < s.size() && s[i] != ' ' && s[i] != '\t' && s[i] != ';'))
        return {};
    const double value = digits / below;
    if (!(value <= std::numeric_limits<float>::max()))
        return {};
    return static_cast<float>(minus ? -value : value);
}
// As few digits as give the same number again, but four behind the point, as the game does.
std::string ToText(float value, bool whole)
{
    const double size = Held(std::fabs(static_cast<double>(value)), 0, 1e9);
    double times = whole ? 1 : 1e4;
    int behind = whole ? 0 : 4;
    while (!whole && behind < 12 && size * times < 1e17 &&
           static_cast<float>(std::round(size * times) / times) != static_cast<float>(size))
        times *= 10, ++behind;
    std::string digits = std::to_string(static_cast<std::uint64_t>(std::round(size * times)));
    if (digits.size() <= static_cast<std::size_t>(behind))
        digits.insert(0, static_cast<std::size_t>(behind) + 1 - digits.size(), '0');
    if (behind > 0)
        digits.insert(digits.size() - static_cast<std::size_t>(behind), 1, '.');
    return value < 0 ? "-" + digits : digits;
}
std::optional<Buttons> ToButtons(std::string_view s)
{
    std::uint32_t number = 0;
    std::size_t i = 0;
    for (; i < s.size(); ++i)
    {
        const char c = Small(s[i]);
        if (c >= '0' && c <= '9')
            number = number << 4 | static_cast<std::uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f')
            number = number << 4 | static_cast<std::uint32_t>(c - 'a' + 10);
        else
            break;
    }
    if (i != 8 || (i < s.size() && s[i] != ' ' && s[i] != '\t' && s[i] != ';'))
        return {};
    return controls::ToButtons(number);
}
std::string ToText(const Buttons& buttons)
{
    const std::uint32_t number = ToNumber(buttons);
    std::string text(8, '0');
    for (int i = 0; i < 8; ++i)
        text[static_cast<std::size_t>(i)] = "0123456789ABCDEF"[number >> (28 - 4 * i) & 15];
    return text;
}

// ---- Lines ----

struct Line
{
    std::size_t from, to, next; // `to` is before the end of the line, `next` behind it.
};
Line LineAt(std::string_view text, std::size_t from)
{
    const std::size_t end = text.find('\n', from);
    const std::size_t next = end == text.npos ? text.size() : end + 1;
    std::size_t to = end == text.npos ? text.size() : end;
    if (to > from && text[to - 1] == '\r')
        --to;
    return {from, to, next};
}

struct Found
{
    bool section = false, line = false;
    std::size_t from = 0, to = 0; // Of the value, with the blanks around it.
    std::size_t end = 0;          // Behind the last line of the section that is not empty.
};
Found Find(std::string_view text, std::string_view section, std::string_view name)
{
    Found found;
    bool inside = false, first = false; // In a section of that name; in the first one.
    std::size_t at = text.substr(0, 3) == MARK ? MARK.size() : 0;
    while (at < text.size())
    {
        const Line line = LineAt(text, at);
        const std::string_view words = Trimmed(text.substr(line.from, line.to - line.from));
        at = line.next;
        if (words.empty())
            continue;
        const bool head = words[0] == '[';
        if (head)
        {
            const std::string_view inner = words.substr(1);
            inside = Same(Trimmed(inner.substr(0, inner.find(']'))), section);
            first = inside && !found.section;
            found.section |= inside;
        }
        if (first)
            found.end = line.next;
        if (!inside || head || words[0] == ';')
            continue;
        const std::size_t is = text.find('=', line.from);
        if (is >= line.to || !Same(Trimmed(text.substr(line.from, is - line.from)), name))
            continue;
        found.line = true;
        found.from = is + 1;
        found.to = line.to;
        return found;
    }
    return found;
}
} // namespace

bool Set(Settings& settings, std::string_view name, float value) noexcept
{
    if (!std::isfinite(value))
        return false;
    for (const Number& one : NUMBERS)
        if (Same(one.name, name))
        {
            one.of(settings) = one.name[0] == 'f' ? value : std::trunc(value);
            return true;
        }
    return false;
}

std::uint8_t ConsoleKey(const Settings& settings) noexcept
{
    const float key = settings.consoleKey;
    return key >= 1 && key < NONE ? static_cast<std::uint8_t>(key) : NONE;
}

std::optional<std::string_view> IniText::Get(std::string_view section, std::string_view name) const noexcept
{
    const Found found = Find(text, section, name);
    if (!found.line)
        return {};
    return Trimmed(std::string_view(text).substr(found.from, found.to - found.from));
}

void IniText::Set(std::string_view section, std::string_view name, std::string_view value)
{
    const Found found = Find(text, section, name);
    if (found.line)
    {
        text.replace(found.from, found.to - found.from, value);
        return;
    }
    // New lines end as the others do.
    const std::size_t first = text.find('\n');
    const std::string end = first != text.npos && (first == 0 || text[first - 1] != '\r') ? "\n" : "\r\n";
    std::string line = std::string(name) + "=" + std::string(value) + end;
    std::size_t at = text.size();
    if (found.section)
        at = found.end;
    else
        line = "[" + std::string(section) + "]" + end + line;
    if (at > 0 && text[at - 1] != '\n' && text != MARK)
        line = end + line;
    text.insert(at, line);
}

Layout ReadLayout(const IniText& ini)
{
    Layout layout = StartLayout();
    const auto version = ini.Get(CONTROLS, VERSION);
    if (!version || ToFloat(*version) != GOOD_VERSION)
        return layout;
    for (std::size_t i = 0; i < layout.size(); ++i)
        if (const auto line = ini.Get(CONTROLS, NameOf(static_cast<Action>(i))))
            if (const auto buttons = ToButtons(*line))
                layout[i] = *buttons;
    return layout;
}
void WriteLayout(IniText& ini, const Layout& layout)
{
    const auto version = ini.Get(CONTROLS, VERSION);
    if (!version || ToFloat(*version) != GOOD_VERSION)
        ini.Set(CONTROLS, VERSION, ToText(GOOD_VERSION, false));
    for (std::size_t i = 0; i < layout.size(); ++i)
    {
        const char* name = NameOf(static_cast<Action>(i));
        const auto line = ini.Get(CONTROLS, name);
        const auto said = line ? ToButtons(*line) : std::nullopt;
        if (!said || *said != layout[i])
            ini.Set(CONTROLS, name, ToText(layout[i]));
    }
}

void ReadSettings(const IniText& ini, Settings& settings)
{
    for (const Number& one : NUMBERS)
        if (!one.section.empty())
            if (const auto line = ini.Get(one.section, one.name))
                if (const auto value = ToFloat(*line))
                    Set(settings, one.name, *value);
    for (const auto& one : HOLDS)
        if (const auto line = ini.Get(CONTROLS, one.name))
            if (const auto buttons = ToButtons(*line))
                settings.*one.member = *buttons;
}
void WriteSettings(IniText& ini, const Settings& settings)
{
    Settings said; // What the file says, with the start values for what it leaves out.
    ReadSettings(ini, said);
    Settings now = settings;
    for (const Number& one : NUMBERS)
        if (!one.section.empty() && one.of(said) != one.of(now) && std::isfinite(one.of(now)))
            ini.Set(one.section, one.name, ToText(one.of(now), one.name[0] != 'f'));
    for (const auto& one : HOLDS)
        if (said.*one.member != now.*one.member)
            ini.Set(CONTROLS, one.name, ToText(now.*one.member));
}

float MouseOfSlider(float slider) noexcept { return Short(0.0005 * std::pow(20, Held(slider, 0, 100) / 100)); }
float SliderOfMouse(float mouse) noexcept
{
    return Short(100 * std::log(Held(mouse, 0.0005, 0.01) / 0.0005) / std::log(20.0));
}
float StickOfSlider(float slider) noexcept { return Short(0.002 * std::pow(4, (Held(slider, 0, 100) - 50) / 50)); }
float SliderOfStick(float stick) noexcept
{
    return Short(50 + 50 * std::log(Held(stick, 0.0005, 0.008) / 0.002) / std::log(4.0));
}
} // namespace septim::controls
