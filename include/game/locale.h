#ifndef GAME_LOCALE_H
#define GAME_LOCALE_H
// locale.cpp: the language file, localized strings, and the number, time and unit formatters.
#include "game/common.h"

// A UnitSystem entry with a conversion factor, display precision and two suffix names.
struct Unit {
    // Long suffix for mode 2, which no caller asks for (stats pass 1); it is also sname's default.
    const char* name;   // offset 0x0
    // Short suffix for mode 1. US distance stats append the apostrophe for feet after skipping the leading marker.
    const char* sname;  // offset 0x4
    // Formatting multiplies by this factor. The UI unit instead adds it to widths when laying out images and controls.
    f32 conv;           // offset 0x8
    // Decimal places for the converted value. Zero casts to an integer instead of rounding to a whole number.
    s32 precis;         // offset 0xC
};

// Seven unit settings and a metric flag. CurUnits holds a copy of the custom set, which starts with imperial values.
struct UnitSystem {
    // Short distance unit. The sole FormatDistanceValue call passes mode 1 for the short suffix. Mode 2 is unused.
    Unit s_dist;    // offset 0x0
    // Long distance in km or miles. US l_dist uses 1/1600 per meter. No formatter reads this field.
    Unit l_dist;    // offset 0x10
    // Speed defaults to 3.6 for km/h or 2.25 for MPH. US speed uses 2.25. No formatter reads it.
    Unit speed;     // offset 0x20
    // US liquid_volume uses 0.264 gallons per liter. No formatter reads this field.
    Unit liquid;    // offset 0x30
    // US eng_disp uses 0.061 cubic inches per cubic centimeter. No formatter reads this field.
    Unit eng;       // offset 0x40
    // US mass uses 2.2 pounds per kilogram. No formatter reads this field.
    Unit mass;      // offset 0x50
    // Adds ui_width to bar border and image widths. Aligned backgrounds use it to shift position.
    Unit ui;        // offset 0x60
    // The custom units inherit false from the imperial set, so initialization always chooses a decimal point.
    bool metric;    // offset 0x70
};

// Unit settings and separator exposed by gCurrentUnits. Setup chooses a comma for metric and a period otherwise.
struct CurUnits {
    char sep;        // offset 0x0 (decimal separator)
    u8 pad[7];
    // Copy of the custom units. The metric flag selects the decimal separator and s_dist formats short distances.
    UnitSystem sys;  // offset 0x8
};

// Language and units.
void LoadUnitAbbreviations(const char* valName);
void LocaleLoadGenesis(const char* name);
// Formatters: SafeSprintf-based ones panic after overflow; FormatIntegerWithCommas ignores size.
void LocaleFormatDate(char* buf, u32 size, int day, int month, int year);
void UnloadCurrentLanguage(void);
// Localized strings by key.
const char* LookupLocalizedString(const char* key);
const char* GetLanguageResName(void);
void InitializeLanguageSettings(void);
void ResetLanguageData(void);
void ReplacePeriodsWithSeparator(char* text);
char* FormatIntegerWithCommas(char* buf, s32 size, s32 value);
void FormatDistanceValue(char* buf, s32 size, int mode, f32 value);
char* FormatIntegerBuffer(char* buf, s32 size, s32 value);
void FormatOutOfBoundsScore(char* buf, s32 size, s32 value);
void FormatRaceTime(char* buf, s32 size, f32 secs);
void FormatTime(char* buf, s32 size, int fields, f32 secs);
void FormatIntWithPrefix(char* buf, s32 size, s32 value);
const char* GetOrdinalSuffix(int n);
void FormatOrdinal(char* buf, s32 size, int n);
void LoadLanguageFile(int lang);
const char* GetLocalizedString(const char* key);
const char* LocaleLookupString(const char* key);
const char* LocaleGetString(const char* key);
char* LocaleUnXlator(char* dst, const char* src);
void BumpLocaleVersion(void);
void SetLanguageFromString(const char* language);

extern CurUnits& gCurrentUnits;

#endif
