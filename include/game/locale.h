#ifndef GAME_LOCALE_H
#define GAME_LOCALE_H
// locale.cpp: the language file, localized strings, and the number, time and unit formatters. Names are guesses.
#include "game/common.h"

struct Unit {
    const char* name;   // offset 0x0
    const char* sname;  // offset 0x4
    f32 conv;           // offset 0x8
    s32 precis;         // offset 0xC
};

struct UnitSystem {
    Unit s_dist;    // offset 0x0
    Unit l_dist;    // offset 0x10
    Unit speed;     // offset 0x20
    Unit liquid;    // offset 0x30
    Unit eng;       // offset 0x40
    Unit mass;      // offset 0x50
    Unit ui;        // offset 0x60
    bool metric;    // offset 0x70
};

struct CurUnits {
    char sep;        // offset 0x0 (decimal separator)
    u8 pad[7];
    UnitSystem sys;  // offset 0x8
};

extern CurUnits& gCurrentUnits;

#ifdef __cplusplus
extern "C" {
#endif

// Language and units.
void LoadUnitAbbreviations(const char* valName);
void LocaleLoadGenesis(const char* name);
void UnloadCurrentLanguage(void);
const char* GetLanguageResName(void);
void InitializeLanguageSettings(void);
void ResetLanguageData(void);
void LoadLanguageFile(int lang);
void SetLanguageFromString(const char* language);
void BumpLocaleVersion(void);

// Localized strings by key.
const char* LookupLocalizedString(const char* key);
const char* GetLocalizedString(const char* key);
const char* LocaleLookupString(const char* key);
const char* LocaleGetString(const char* key);
char* LocaleUnXlator(char* dst, const char* src);

// Formatters: each writes at most size bytes into buf.
void LocaleFormatDate(char* buf, u32 size, int day, int month, int year);
void ReplacePeriodsWithSeparator(char* text);
char* FormatIntegerWithCommas(char* buf, s32 size, s32 value);
char* FormatIntegerBuffer(char* buf, s32 size, s32 value);
void FormatDistanceValue(char* buf, s32 size, int mode, f32 value);
void FormatOutOfBoundsScore(char* buf, s32 size, s32 value);
void FormatRaceTime(char* buf, s32 size, f32 secs);
void FormatTime(char* buf, s32 size, int fields, f32 secs);
void FormatIntWithPrefix(char* buf, s32 size, s32 value);
const char* GetOrdinalSuffix(int n);
void FormatOrdinal(char* buf, s32 size, int n);

#ifdef __cplusplus
}
#endif

#endif
