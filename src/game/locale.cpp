// Menus and race displays get English text and formatted numbers here. The US game starts with
// usenglish.res. It names a Japanese resource set but ships no Japanese language table.
// Startup copies lang.lng into a local buffer and turns the stored offsets into pointers within that copy.
// A lookup takes the first key matching without regard to case. On a miss LookupLocalizedString returns
// null and GetLocalizedString returns "???". LocString returns the key itself and tries again next time.
// Successful LocString lookups stay cached until the language version changes.
// The active units start with the imperial settings and take overrides from units.val. Distances in the
// stats display use 3.279 feet per metre with two decimal places. The decimal separator stays a period.
// The race time formatter drops leading zero hours and minutes and truncates to tenths. The shared clock
// formatter shows whole seconds or tenths in digit-font characters, with a dash for a missing time.
// English supplies place endings for first through sixth (st, nd, rd, th, th, th), chosen by the last digit.
// Unused: the clock formatter could add hundredths. Places 10 through 19 would all request the missing
// tenth-place ending and get "???".
// Talks to: app, res, valtable, locstring.h, stats, racing, betarace, tutorial, times, rmemcard.
#include <stdlib.h>
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/locstring.h"
#include <ctype.h>
#include "game/byteswap.h"
#include "game/strcopy.h"
#include "game/strcat.h"
#include "game/units.h"






struct LangInfo {
    // Resource set holding the language's lang.lng (entry 0 English, 1 Japanese).
    const char* res;
    // name and flag are never read.
    const char* name;
    const char* flag;
};

// Offsets from the file's start, byte-swapped and made pointers on load.
struct LangEntry {
    const char* key;
    const char* text;
};

struct LangFile {
    // Never read.
    u8 header[0x40];
    s32 count;            // offset 0x40
    // count entries follow; the 1 is a placeholder.
    LangEntry entries[1];  // offset 0x44
};

struct LangState {
    // Loaded language's index in gLanguages, -1 none.
    s32 cur;          // offset 0x0
    // Points at language once a file is loaded, else 0.
    LangFile* file;   // offset 0x4
    union {           // offset 0x8
        // lang.lng is copied here whole; its size is not checked against these 50000 bytes.
        u8 buf[50000];
        LangFile language;
    };
};

struct DigitGlyph {
    // A character of the time string and the digit font escape that replaces it.
    char c;
    const char* esc;
};


u32 gLocaleVersion;  // localization version
u8 gLocaleInitialized;    // initialised
s32 gLanguageIndex;   // language index
static CurUnits s_cur;
CurUnits& gCurrentUnits = s_cur;
static LangState s_lang;

const LangInfo gLanguages[] = {
    {"usenglish.res", "English (US)", "flag_usa.art"},
    {"japanese.res", "Japanese", "flag_jp.art"},
};

UnitSystem gMetricUnits = {
    {"Meters", "m", 1.0f, 2},
    {"Kilometers", "km", 0.001f, 1},
    {"Kilometers/Hr", "km/h", 3.6f, 0},
    {"Liters", "L", 1.0f, 2},
    {"Cubic Centimeters", "cc", 1.0f, 2},
    {"Kilograms", "kg", 1.0f, 2},
    {"UI_UNITS", "uiW", 50.0f, 0},
    true,
};

UnitSystem gImperialUnits = {
    {"Feet", "'", 1.0f / kFoot, 2},
    {"Miles", "mi", 1.0f / 1600.0f, 1},
    {"MPH", "MPH", 2.25f, 0},
    {"Gallons", "gal", 0.264f, 2},
    {"Cubic Inches", "ci", 1.0f / (2.54f * 2.54f * 2.54f), 2},
    {"Pounds", "lbs", 1.0f / kPound, 2},
    {"UI_UNITS", "uiW", 0.0f, 0},
    false,
};

static LocString s_metersAbbr("Units:MetersAbbreviation");
static LocString s_kmAbbr("Units:KilometersAbbreviation");
static LocString s_kmhAbbr("Units:KilometersPerHourAbbreviation");
static LocString s_litersAbbr("Units:LitersAbbreviation");
static LocString s_ccAbbr("Units:CubicCentimetersAbbreviation");
static LocString s_kgAbbr("Units:KilogramsAbbreviation");
static LocString s_feetAbbr("Units:FeetAbbreviation");
static LocString s_milesAbbr("Units:MilesAbbreviation");
static LocString s_mphAbbr("Units:MilesPerHourAbbreviation");
static LocString s_gallonsAbbr("Units:GallonsAbbreviation");
static LocString s_ciAbbr("Units:CubicInchesAbbreviation");
static LocString s_lbsAbbr("Units:PoundsAbbreviation");

static UnitSystem s_custom = gImperialUnits;



// Reads a unit's name, short name (the name when absent), conversion factor and precision from the node, keeping the
// current values of the others when absent.
static inline void ReadUnit(ValueNode* node, Unit* unit) {
    unit->name = node->GetString("name", unit->name);
    unit->sname = node->GetString("sname", unit->name);
    unit->conv = node->GetFloat("conv", unit->conv);
    unit->precis = node->GetInt("precis", unit->precis);
}

// Sets the abbreviations of the metric and imperial units from their strings; then, with a file name, reads the
// custom units (distances, speed, liquid volume, engine displacement, mass, UI width) from its table.
void LoadUnitAbbreviations(const char* valName) {
    gMetricUnits.s_dist.name = s_metersAbbr.Get();
    gMetricUnits.l_dist.name = s_kmAbbr.Get();
    gMetricUnits.speed.name = s_kmhAbbr.Get();
    gMetricUnits.liquid.name = s_litersAbbr.Get();
    gMetricUnits.eng.name = s_ccAbbr.Get();
    gMetricUnits.mass.name = s_kgAbbr.Get();
    gImperialUnits.s_dist.name = s_feetAbbr.Get();
    gImperialUnits.l_dist.name = s_milesAbbr.Get();
    gImperialUnits.speed.name = s_mphAbbr.Get();
    gImperialUnits.liquid.name = s_gallonsAbbr.Get();
    gImperialUnits.eng.name = s_ciAbbr.Get();
    gImperialUnits.mass.name = s_lbsAbbr.Get();
    if (valName) {
        ValueTable* table = LoadValueTable(valName);
        if (table) {
            int i = 0;
            ValueNode* node;
            for (node = table->GetChild(i++); node; node = table->GetChild(i++)) {
                if (!strcasecmp("s_dist", node->GetName())) {
                    ReadUnit(node, &s_custom.s_dist);
                }
                if (!strcasecmp("l_dist", node->GetName())) {
                    ReadUnit(node, &s_custom.l_dist);
                }
                if (!strcasecmp("speed", node->GetName())) {
                    ReadUnit(node, &s_custom.speed);
                }
                if (!strcasecmp("liquid_volume", node->GetName())) {
                    ReadUnit(node, &s_custom.liquid);
                }
                if (!strcasecmp("eng_disp", node->GetName())) {
                    ReadUnit(node, &s_custom.eng);
                }
                if (!strcasecmp("mass", node->GetName())) {
                    ReadUnit(node, &s_custom.mass);
                }
                if (!strcasecmp("ui_width", node->GetName())) {
                    ReadUnit(node, &s_custom.ui);
                }
            }
            FreeValueTable(table);
        }
    }
}

// Stripped from ET; only their strings remain.
void LocaleLoadGenesis(const char* name) {
    DebugPrint("Bad version on %s", name);
    DebugPrint("Can't load %s", name);
    DebugPrint("genesis.res");
}

// Placeholder for a stripped date formatter. Only the format strings remain in the game.
void LocaleFormatDate(char* buf, u32 size, int day, int month, int year) {
    SafeSprintf(buf, size, "%d/%d/%d", day, month, year);
    SafeSprintf(buf, size, "%d", year);
}

// Swaps the byte order of the count and each entry's key and text offsets, and makes the offsets into addresses
// inside the file.
void FixLanguageFileEntries(LangFile* language_file) {
    int i;
    SwapWord(&language_file->count);
    for (i = 0; i < language_file->count; i++) {
        SwapWord(&language_file->entries[i].key);
        SwapWord(&language_file->entries[i].text);
        language_file->entries[i].key += (u32)language_file;
        language_file->entries[i].text += (u32)language_file;
    }
}

// Releases the current language's resources and notes that none is loaded.
void UnloadCurrentLanguage(void) {
    if (s_lang.cur >= 0 && s_lang.cur < sizeof(gLanguages) / sizeof(gLanguages[0])) {
        ResourceSetForget(gLanguages[s_lang.cur].res);
    }
    s_lang.cur = -1;
}

// The text for the key (compared without regard to case) in the loaded language file, or NULL.
const char* LookupLocalizedString(const char* key) {
    if (s_lang.file) {
        for (int i = 0; i < s_lang.file->count; i++) {
            if (!strcasecmp(key, s_lang.file->entries[i].key)) {
                return s_lang.file->entries[i].text;
            }
        }
    }
    return 0;
}

// Resolves the startup language placeholder using the configured index, without testing which file is loaded.
const char* GetLanguageResName(void) { return gLanguages[gLanguageIndex].res; }

// Load the English table and copy the custom units. They keep the imperial decimal point.
void InitializeLanguageSettings(void) {
    gLocaleInitialized = 1;
    s_lang.cur = -1;
    LoadLanguageFile(gLanguageIndex);
    s_cur.sys = s_custom;
    s_cur.sep = s_cur.sys.metric ? ',' : '.';
}

// Unloads the language and clears the file and buffer.
void ResetLanguageData(void) {
    UnloadCurrentLanguage();
    s_lang.file = 0;
    memset(s_lang.buf, 0, sizeof(s_lang.buf));
    gLocaleInitialized = 0;
}

// Replaces each period with the current separator, when that is not a period.
void ReplacePeriodsWithSeparator(char* text) {
    if (gCurrentUnits.sep != '.') {
        char* period;
        while ((period = strchr(text, '.')) != 0) {
            *period = gCurrentUnits.sep;
        }
    }
}

// Formats the value times the unit's conversion factor (with its precision, none for 0), after a byte 1; mode 1 adds
// the short name and mode 2 the full name.
void FormatUnitValueWithSuffix(char* buf, s32 size, const Unit* unit, int mode, f32 value) {
    if (unit->precis == 0) {
        SafeSprintf(buf, size, "%c%d", 1, (int)(value * unit->conv));
    } else {
        SafeSprintf(buf, size, "%c%.*f", 1, unit->precis, value * unit->conv);
    }
    switch (mode) {
    case 0:
        break;
    case 1:
        StrNCat(buf, unit->sname + 1, size);
        break;
    case 2:
        StrNCat(buf, unit->name + 1, size);
        break;
    }
}

// Writes the value backward from an end position worked out from its digit count, with a comma between each 3 digits
// and a minus sign (after the leading byte 1) for a negative number. Puts the byte 1 at buf[0] and returns buf.
char* FormatIntegerWithCommas(char* buf, s32 size, s32 value) {
    int offset;
    int neg = value < 0;
    s32 groups;
    s32 n;
    s32 rest;
    s32 lead;
    char* p;
    n = value < 0 ? -value : value;
    groups = 0;
    rest = n / 1000;
    while (rest > 0) {
        n = rest;
        rest /= 1000;
        groups++;
    }
    if (n < 10) {
        lead = 1;
    } else {
        lead = n < 100 ? 2 : 3;
    }
    offset = groups * 4;
    offset += lead;
    offset += neg;
    buf[offset + 1] = 0;
    p = &buf[offset];
    if (value == 0) {
        *p-- = '0';
    } else {
        n = value < 0 ? -value : value;
        while (n > 0) {
            if (n >= 1000) {
                p[0] = n % 10 + '0';
                n /= 10;
                p[-1] = n % 10 + '0';
                n /= 10;
                p[-2] = n % 10 + '0';
                n /= 10;
                p[-3] = ',';
                p -= 4;
            } else {
                *p-- = n % 10 + '0';
                n /= 10;
            }
        }
        if (neg) {
            *p-- = '-';
        }
    }
    *p = 1;
    return p;
}

// Formats the value in the current distance units with the suffix selected by mode.
void FormatDistanceValue(char* buf, s32 size, int mode, f32 value) {
    FormatUnitValueWithSuffix(buf, size, &gCurrentUnits.sys.s_dist, mode, value);
}

// Forwards to the comma formatter and returns its leading control byte pointer. The formatter ignores size.
char* FormatIntegerBuffer(char* buf, s32 size, s32 value) { return FormatIntegerWithCommas(buf, size, value); }

// A score of 1000 or more gives the "Locale:OUT_OF_BOUNDS_SCORE" string; any other the number with commas.
void FormatOutOfBoundsScore(char* buf, s32 size, s32 value) {
    if (value >= 1000) {
        SafeStrCopy(buf, GetLocalizedString("Locale:OUT_OF_BOUNDS_SCORE"), size);
    } else {
        FormatIntegerWithCommas(buf, size, value);
    }
}


// Formats race seconds through tenths with digit escapes. The -FLT_MAX sentinel selects the empty time text.
void FormatRaceTime(char* buf, s32 size, f32 secs) { FormatTime(buf, size, 3, secs); }

// Formats a time (-FLT_MAX gives the "empty time" string). fields 0 to 4 gives hours, minutes, seconds, tenths and
// hundredths up to that field; hours and minutes are left out while they are 0 and nothing came before, and after the
// first field written minutes and seconds have 2 digits.
void FormatTime(char* buf, s32 size, int fields, f32 secs) {
    char out[100];
    char hBuf[10];
    char mBuf[10];
    char sBuf[10];
    char tBuf[10];
    char cBuf[10];
    char sep[8];
    if (secs == -FLT_MAX) {
        SafeStrCopy(buf, GetLocalizedString("Locale:EMPTY_TIME_STRING"), size);
        return;
    }
    s32 hundredths = (int)(100.0f * secs) % 10;
    s32 tenths = (int)(10.0f * secs) % 10;
    s32 seconds = (int)secs % 60;
    s32 minutes = (int)secs / 60 % 60;
    s32 hours = (int)secs / 3600;
    out[0] = 0;
    int started = 0;
    // Append hours, minutes, seconds, tenths, and hundredths up to the requested field depth.
    if (fields >= 0 && hours > 0) {
        SafeSprintf(hBuf, sizeof(hBuf), "%d", hours);
        StrNCat(out, hBuf, sizeof(out));
        started = 1;
    }
    if (fields >= 1 && (minutes > 0 || started)) {
        if (started) {
            SafeSprintf(mBuf, sizeof(mBuf), "%s%0*d", ":", 2, minutes);
        } else {
            SafeSprintf(mBuf, sizeof(mBuf), "%d", minutes);
        }
        StrNCat(out, mBuf, sizeof(out));
        started = 1;
    }
    if (fields >= 2) {
        if (started) {
            SafeSprintf(sBuf, sizeof(sBuf), "%s%0*d", ":", 2, seconds);
        } else {
            SafeSprintf(sBuf, sizeof(sBuf), "%d", seconds);
        }
        StrNCat(out, sBuf, sizeof(out));
        started = 1;
    }
    if (fields >= 3) {
        SafeSprintf(sep, sizeof(sep), "%c", gCurrentUnits.sep);
        if (started) {
            SafeSprintf(tBuf, sizeof(tBuf), "%s%0*d", sep, 1, tenths);
        } else {
            SafeSprintf(tBuf, sizeof(tBuf), "%d", tenths);
        }
        StrNCat(out, tBuf, sizeof(out));
        started = 1;
    }
    if (fields >= 4) {
        if (started) {
            SafeSprintf(cBuf, sizeof(cBuf), "%s%0*d", "", 1, hundredths);
        } else {
            SafeSprintf(cBuf, sizeof(cBuf), "%d", hundredths);
        }
        StrNCat(out, cBuf, sizeof(out));
        started = 1;
    }
    // Prefix the output with control byte 1 and replace digits and punctuation with glyph escapes.
    SafeSprintf(buf, size, "%c", 1);
    const DigitGlyph glyphs[] = {
        {'0', "\\d0"}, {'1', "\\d1"}, {'2', "\\d2"}, {'3', "\\d3"}, {'4', "\\d4"}, {'5', "\\d5"}, {'6', "\\d6"},
        {'7', "\\d7"}, {'8', "\\d8"}, {'9', "\\d9"}, {'-', "\\d-"}, {':', "\\d:"}, {'.', "\\d."},
    };
for (char* p = out; *p; p++) {
    int found = 0;
    u32 j;
    for (j = 0; !found && j < sizeof(glyphs) / sizeof(glyphs[0]); j++) {
        if (*p == glyphs[j].c) {
            StrNCat(buf, glyphs[j].esc, size);
            found = 1;
        }
    }
    if (!found) {
        char one[2] = "";
        one[0] = *p;
        StrNCat(buf, one, size);
    }
}
}

// Formats the number after a byte 1.
void FormatIntWithPrefix(char* buf, s32 size, s32 value) { SafeSprintf(buf, size, "%c%d", 1, value); }

// The localized ordinal text for n: by its last digit (ZEROTH to NINTH), but TENTH for 10 to 19.
const char* GetOrdinalSuffix(int n) {
    const char* ords[] = {
        "Ordinal:ZEROTH", "Ordinal:FIRST",   "Ordinal:SECOND", "Ordinal:THIRD",  "Ordinal:FOURTH",
        "Ordinal:FIFTH",  "Ordinal:SIXTH",   "Ordinal:SEVENTH", "Ordinal:EIGHTH", "Ordinal:NINTH",
    };
    if (n / 10 == 1) {
        return GetLocalizedString("Ordinal:TENTH");
    }
    return GetLocalizedString(ords[n % 10]);
}

// Formats n and its ordinal suffix (the text after its first byte).
void FormatOrdinal(char* buf, s32 size, int n) { SafeSprintf(buf, size, "%d%s", n, GetOrdinalSuffix(n) + 1); }


// For an in-range index, release the old set, expire the cached lookups and load the requested set.
// Copy lang.lng when present. Only a version 1 file gets its offsets fixed, but any copied file becomes current.
// Then read the unit settings and record the language index.
void LoadLanguageFile(int lang) {
    if (lang >= 0 && lang < sizeof(gLanguages) / sizeof(gLanguages[0])) {
        UnloadCurrentLanguage();
        BumpLocaleVersion();
        LoadResourceSetNow(gLanguages[lang].res);
        const char* name = "lang.lng";
        s32 size = 0;
        u32 version;
        bool swap;
        void* data = ResourceGet(name, 'LANG', &version, &size, 0, &swap);
        if (data) {
            memcpy(s_lang.buf, data, size);
            ReleaseResource(data);
            if (version == 1) {
                FixLanguageFileEntries(&s_lang.language);
            } else {
                DebugPrint("Bad version on %s", name);
            }
            s_lang.file = &s_lang.language;
        } else {
            DebugPrint("Can't load %s", name);
        }
        LoadUnitAbbreviations("units.val");
        s_lang.cur = lang;
    }
}

// Returns the localized text for the key, or "???" if the lookup returns null.
const char* GetLocalizedString(const char* key) {
    const char* s = LookupLocalizedString(key);
    return s ? s : "???";
}

// Looks up a key without regard to case. A null result ends the loading tip count.
const char* LocaleLookupString(const char* key) { return LookupLocalizedString(key); }

// Looks up countdown text and substitutes three question marks for a missing key.
const char* LocaleGetString(const char* key) { return GetLocalizedString(key); }

// Unused because layout saves cannot create a file. Would call GamePanic before copying text back.
char* LocaleUnXlator(char* dst, const char* src) {
    GamePanic("LocaleUnXlator - really shouldn't use this in non-DEBUG mode");
    SafeStrCopy(dst, src, 300);
    return dst;
}

// Stores the key pointer and starts with no text and a stale version so the first lookup resolves the key.
LocString::LocString(const char* k) {
    key = k;
    text = 0;
    version = ~gLocaleVersion;
}

// Advances the language version after unloading and before trying to load the replacement resource set.
void BumpLocaleVersion(void) { gLocaleVersion++; }

// Refreshes text for LocString, falling back to the key and updating the version only on a successful lookup.
void ResolveLocString(LocString* localized) {
    localized->text = LookupLocalizedString(localized->key);
    if (!localized->text) {
        localized->text = localized->key;
    } else {
        localized->version = gLocaleVersion;
    }
}

// Unused: the command line is empty. The locale option would take a numeric index or match the start
// of a resource set name ignoring case. A failed name search leaves the index alone.
void SetLanguageFromString(const char* language) {
    if (isdigit(*language)) {
        gLanguageIndex = atoi(language);
    } else {
        u32 i;
        for (i = 0; i < sizeof(gLanguages) / sizeof(gLanguages[0]); i++) {
            if (!strncasecmp(language, gLanguages[i].res, strlen(language))) {
                gLanguageIndex = i;
                break;
            }
        }
    }
}
