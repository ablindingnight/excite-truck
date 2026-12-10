// Localization (0x8012FAB8-0x80131588): language string tables (lang.lng inside usenglish.res /
// japanese.res), metric/imperial unit systems tunable from units.val, LocString (cached lookups
// keyed by a global version), and number/time/ordinal formatting. Names are guesses.
// Talks to: res; used by every menu and HUD screen.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/locstring.h"
#include <ctype.h>
#include "game/byteswap.h"
#include "game/strcopy.h"
#include "game/strcat.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
int strncasecmp(const char* a, const char* b, size_t n);
size_t strlen(const char* s);
char* strchr(const char* s, int c);
void* memset(void* p, int c, size_t n);
void* memcpy(void* d, const void* s, size_t n);
int atoi(const char* s);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
void* ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got);
int ReleaseResource(void* p);
void LoadResourceSetNow(const char* name);  // ResourceSetLoad
void fn_8012BF24(const char* name);  // ResourceSetUnload
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
}

extern f32 __float_max[];  // FLT_MAX (MSL)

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

struct LangInfo {
    const char* res;
    const char* name;
    const char* flag;
};

struct LangEntry {
    const char* key;
    const char* text;
};

struct LangFile {
    u8 header[0x40];
    s32 count;            // offset 0x40
    LangEntry entries[1];  // offset 0x44
};

struct LangState {
    s32 cur;          // offset 0x0
    LangFile* file;   // offset 0x4
    u8 buf[50000];    // offset 0x8
};

struct DigitGlyph {
    char c;
    const char* esc;
};

extern "C" {
const char* LookupLocalizedString(const char* key);
const char* GetLocalizedString(const char* key);
void LoadLanguageFile(int lang);
}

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
    {"Feet", "'", 1.0f / 0.305f, 2},
    {"Miles", "mi", 1.0f / 1600.0f, 1},
    {"MPH", "MPH", 2.25f, 0},
    {"Gallons", "gal", 0.264f, 2},
    {"Cubic Inches", "ci", 1.0f / (2.54f * 2.54f * 2.54f), 2},
    {"Pounds", "lbs", 1.0f / 0.4545f, 2},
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



static inline void ReadUnit(ValueNode* n, Unit* u) {
    u->name = n->GetString("name", u->name);
    u->sname = n->GetString("sname", u->name);
    u->conv = n->GetFloat("conv", u->conv);
    u->precis = n->GetInt("precis", u->precis);
}

extern "C" {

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
        ValueTable* t = LoadValueTable(valName);
        if (t) {
            int i = 0;
            ValueNode* n;
            for (n = t->GetChild(i++); n; n = t->GetChild(i++)) {
                if (!strcasecmp("s_dist", n->GetName())) {
                    ReadUnit(n, &s_custom.s_dist);
                }
                if (!strcasecmp("l_dist", n->GetName())) {
                    ReadUnit(n, &s_custom.l_dist);
                }
                if (!strcasecmp("speed", n->GetName())) {
                    ReadUnit(n, &s_custom.speed);
                }
                if (!strcasecmp("liquid_volume", n->GetName())) {
                    ReadUnit(n, &s_custom.liquid);
                }
                if (!strcasecmp("eng_disp", n->GetName())) {
                    ReadUnit(n, &s_custom.eng);
                }
                if (!strcasecmp("mass", n->GetName())) {
                    ReadUnit(n, &s_custom.mass);
                }
                if (!strcasecmp("ui_width", n->GetName())) {
                    ReadUnit(n, &s_custom.ui);
                }
            }
            FreeValueTable(t);
        }
    }
}

// Stripped from ET; only their strings remain.
void LocaleLoadGenesis(const char* name) {
    DebugPrint("Bad version on %s", name);
    DebugPrint("Can't load %s", name);
    DebugPrint("genesis.res");
}

void LocaleFormatDate(char* buf, u32 size, int d, int m, int y) {
    SafeSprintf(buf, size, "%d/%d/%d", d, m, y);
    SafeSprintf(buf, size, "%d", y);
}

void FixLanguageFileEntries(LangFile* f) {
    int i;
    SwapWord(&f->count);
    for (i = 0; i < f->count; i++) {
        SwapWord(&f->entries[i].key);
        SwapWord(&f->entries[i].text);
        f->entries[i].key += (u32)f;
        f->entries[i].text += (u32)f;
    }
}

void UnloadCurrentLanguage(void) {
    if (s_lang.cur >= 0 && s_lang.cur < sizeof(gLanguages) / sizeof(gLanguages[0])) {
        fn_8012BF24(gLanguages[s_lang.cur].res);
    }
    s_lang.cur = -1;
}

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

const char* GetLanguageResName(void) { return gLanguages[gLanguageIndex].res; }

void InitializeLanguageSettings(void) {
    gLocaleInitialized = 1;
    s_lang.cur = -1;
    LoadLanguageFile(gLanguageIndex);
    s_cur.sys = s_custom;
    s_cur.sep = s_cur.sys.metric ? ',' : '.';
}

void ResetLanguageData(void) {
    UnloadCurrentLanguage();
    s_lang.file = 0;
    memset(s_lang.buf, 0, sizeof(s_lang.buf));
    gLocaleInitialized = 0;
}

void ReplacePeriodsWithSeparator(char* s) {
    if (gCurrentUnits.sep != '.') {
        char* p;
        while ((p = strchr(s, '.')) != 0) {
            *p = gCurrentUnits.sep;
        }
    }
}

void FormatUnitValueWithSuffix(char* buf, s32 size, const Unit* u, int mode, f32 value) {
    if (u->precis == 0) {
        SafeSprintf(buf, size, "%c%d", 1, (int)(value * u->conv));
    } else {
        SafeSprintf(buf, size, "%c%.*f", 1, u->precis, value * u->conv);
    }
    switch (mode) {
    case 0:
        break;
    case 1:
        StrNCat(buf, u->sname + 1, size);
        break;
    case 2:
        StrNCat(buf, u->name + 1, size);
        break;
    }
}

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
    p = (char*)((uintptr_t)offset + (uintptr_t)buf);
    p[1] = 0;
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

void FormatDistanceValue(char* buf, s32 size, int mode, f32 value) { FormatUnitValueWithSuffix(buf, size, &gCurrentUnits.sys.s_dist, mode, value); }

char* FormatIntegerBuffer(char* buf, s32 size, s32 value) { return FormatIntegerWithCommas(buf, size, value); }

void FormatOutOfBoundsScore(char* buf, s32 size, s32 value) {
    if (value >= 1000) {
        SafeStrCopy(buf, GetLocalizedString("Locale:OUT_OF_BOUNDS_SCORE"), size);
    } else {
        FormatIntegerWithCommas(buf, size, value);
    }
}

void FormatTime(char* buf, s32 size, int fields, f32 secs);

void FormatRaceTime(char* buf, s32 size, f32 secs) { FormatTime(buf, size, 3, secs); }

void FormatTime(char* buf, s32 size, int fields, f32 secs) {
    char out[100];
    char hBuf[10];
    char mBuf[10];
    char sBuf[10];
    char tBuf[10];
    char cBuf[10];
    char sep[8];
    if (secs == -__float_max[0]) {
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
    SafeSprintf(buf, size, "%c", 1);
    {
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
}

int FormatIntWithPrefix(char* buf, s32 size, s32 value) { return SafeSprintf(buf, size, "%c%d", 1, value); }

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

int FormatOrdinal(char* buf, s32 size, int n) { return SafeSprintf(buf, size, "%d%s", n, GetOrdinalSuffix(n) + 1); }

void BumpLocaleVersion(void);

void LoadLanguageFile(int lang) {
    if (lang >= 0 && lang < sizeof(gLanguages) / sizeof(gLanguages[0])) {
        UnloadCurrentLanguage();
        BumpLocaleVersion();
        LoadResourceSetNow(gLanguages[lang].res);
        {
            const char* name = "lang.lng";
            s32 size = 0;
            u32 version;
            bool swap;
            void* data = ResourceGet(name, 'LANG', &version, &size, 0, &swap);
            if (data) {
                memcpy(s_lang.buf, data, size);
                ReleaseResource(data);
                if (version == 1) {
                    FixLanguageFileEntries((LangFile*)s_lang.buf);
                } else {
                    DebugPrint("Bad version on %s", name);
                }
                s_lang.file = (LangFile*)s_lang.buf;
            } else {
                DebugPrint("Can't load %s", name);
            }
        }
        LoadUnitAbbreviations("units.val");
        s_lang.cur = lang;
    }
}

const char* GetLocalizedString(const char* key) {
    const char* s = LookupLocalizedString(key);
    return s ? s : "???";
}

const char* LocaleLookupString(const char* key) { return LookupLocalizedString(key); }

const char* LocaleGetString(const char* key) { return GetLocalizedString(key); }

char* LocaleUnXlator(char* dst, const char* src) {
    GamePanic("LocaleUnXlator - really shouldn't use this in non-DEBUG mode");
    SafeStrCopy(dst, src, 300);
    return dst;
}

}  // extern "C"

LocString::LocString(const char* k) {
    key = k;
    text = 0;
    version = ~gLocaleVersion;
}

extern "C" {

void BumpLocaleVersion(void) { gLocaleVersion++; }

void ResolveLocString(LocString* s) {
    s->text = LookupLocalizedString(s->key);
    if (!s->text) {
        s->text = s->key;
    } else {
        s->version = gLocaleVersion;
    }
}

void SetLanguageFromString(const char* s) {
    if (isdigit(*s)) {
        gLanguageIndex = atoi(s);
    } else {
        u32 i;
        for (i = 0; i < sizeof(gLanguages) / sizeof(gLanguages[0]); i++) {
            if (!strncasecmp(s, gLanguages[i].res, strlen(s))) {
                gLanguageIndex = i;
                break;
            }
        }
    }
}

}  // extern "C"
