#ifndef GAME_LOCALE_H
#define GAME_LOCALE_H
// locale.cpp: the language file, localized strings, and the number, time and unit formatters. Names are guesses.
#include "game/common.h"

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
