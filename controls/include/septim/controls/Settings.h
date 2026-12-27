// The numbers that the controls count with, and the lines of the ini that hold them and the buttons.
//
//     IniText ini(bytesOfTheFile);
//     Settings settings;
//     ReadSettings(ini, settings);
//     Layout layout = ReadLayout(ini);
//     ...
//     WriteLayout(ini, layout); // When he leaves the menu of the controls.
//     WriteSettings(ini, settings);
//     Save(ini.Text());
#ifndef SEPTIM_CONTROLS_SETTINGS_H
#define SEPTIM_CONTROLS_SETTINGS_H

#include "septim/controls/Actions.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace septim::controls
{
// Behind each stands its name in the ini or in the game. Angles in degrees, time in seconds, unless it says otherwise.
struct Settings
{
    // [Controls]
    float mouse = 0.002f;  // fMouseSensitivity: radian for a count.
    float invert = 0;      // bInvertYValues
    float usePad = 1;      // bUse Joystick
    float letters = 0;     // iLanguage: 0 English, 1 German, 2 French, 3 Spanish, 4 Italian. For who types.
    float consoleKey = 41; // iConsoleKey
    // Which axis of the pad does what, see Axis in Controls.h. The menu swaps both sticks by swapping these.
    float walkAxisRight = 1, walkAxisBack = 2;             // iJoystickMoveLeftRight, iJoystickMoveFrontBack
    float lookAxisRight = 3, lookAxisDown = 6;             // iJoystickLookLeftRight, iJoystickLookUpDown
    float swapLookAxes = 0;                                // bSwapJoystickLookAxes
    float walkTimesBack = 1, walkTimesRight = 1;           // fJoystickMoveFBMult, fJoystickMoveLRMult
    float lookTimesDown = 0.002f, lookTimesRight = 0.002f; // fJoystickLookUDMult, fJoystickLookLRMult
    float stick = 0.002f;                                  // fJoystickLookSensitivity
    float stickStartsAt = 0.5f, stickStartTime = 0.4f;     // fJoystickLookAccelStart, fJoystickLookAccelTime
    float anyDirection = 1;                                // bAnalogMovement
    // Held in a list of goods.
    Buttons giveOne = ToButtons(0x001DFF04), giveAll = ToButtons(0x002AFF05); // MenuTransferOne, MenuTransferAll
    Buttons dropOne = ToButtons(0x001DFF08), dropAll = ToButtons(0x0038FF05); // MenuDropOne, MenuDropAll
    // [Interface]
    float repeatAfter = 500, repeatEvery = 50; // fKeyRepeatTime, fKeyRepeatInterval, in thousandths.

    // Settings of the game, which a mod may change. [measured]
    float strongStrikeAfter = 0.3f;                       // fPowerAttackDelay
    float aroundAfter = 0.5f;                             // fVanityModeDelay
    float byItselfAfter = 120;                            // fVanityModeAutoDelay
    float aroundRight = 30, aroundDown = 10;              // fVanityModeXMult, fVanityModeYMult
    float wheel = 0.1f;                                   // fVanityModeWheelMult
    float nearest = 30, farthest = 600, nearestDead = 75; // fVanityModeWheelMin, ...Max, ...DeadMin
    float seatDistance = 300;                             // fVanityModeForceDefault
    float byItselfTurns = 7, byItselfSwings = 2;          // fVanityModeAutoXSpeed, fVanityModeAutoYSpeed
    float byItselfHeight = 22;                            // fVanityModeAutoYDegrees
    float horseDown = 40, chairDown = 40;                 // fMountedMaxLookingDown, fSittingMaxLookingDown
    float horseTurns = 45, horseTurnGrows = 80; // iHorseTurnDegreesPerSecond, iHorseTurnDegreesRampUpPerSecond
    // iGFAttackOnPress, ours: an ordinary strike runs on while he holds, and a strong one can take its place. It stands
    // in [GameFeel], where the game looks: it gives 1 only when its other conditions are true too, and may change it
    // for each picture.
    float strikeRunsOn = 0;

    // The page gives no name for these.
    float up = 89, down = 89, headAside = 90;
    float thirdFrom = 50;     // The camera when he goes from his own eyes to behind him.
    float strongFromAir = 50; // Acrobatics for a strong strike in the air.
    float strikeWaits = 0.2f; // So long an ordinary strike stands in its first picture while he holds. In the old game
                              // it is 0.1 to 0.3, by chance. [own]
};

// Any numbered setting by its name, capitals do not matter. False, and nothing changes, for a name that is not used
// here or a value that is not a number.
bool Set(Settings& settings, std::string_view name, float value) noexcept;

std::uint8_t ConsoleKey(const Settings& settings) noexcept; // NONE for a number that is no key.

// The text of an ini file. What is not asked for keeps its place and its form: remarks, unknown lines, line ends.
// Capitals do not matter in names. When a name is there twice, the first one counts.
class IniText
{
public:
    IniText() = default;
    explicit IniText(std::string text) : text(std::move(text)) {}
    const std::string& Text() const noexcept { return text; }
    // Without the blanks around it. It is good until the text changes.
    std::optional<std::string_view> Get(std::string_view section, std::string_view name) const noexcept;
    // Puts it in the place of the first one; else at the end of the section; else in a new section at the end.
    void Set(std::string_view section, std::string_view name, std::string_view value);

private:
    std::string text;
};

// The start layout, unless fVersion is exactly 1.8: then each action whose line is there and good has what it says.
Layout ReadLayout(const IniText& ini);
// Afterwards fVersion and all 29 lines are there. A line that says it already is left as it is.
void WriteLayout(IniText& ini, const Layout& layout);

// All that is there, whatever the version. A line that is no number is passed over.
void ReadSettings(const IniText& ini, Settings& settings);
// Only writes what the file does not say yet, and nothing that is as at the start and not in the file.
void WriteSettings(IniText& ini, const Settings& settings);

// The sliders of the menu, from 0 to 100.
float MouseOfSlider(float slider) noexcept;
float SliderOfMouse(float mouse) noexcept;
float StickOfSlider(float slider) noexcept;
float SliderOfStick(float stick) noexcept;
} // namespace septim::controls

#endif
