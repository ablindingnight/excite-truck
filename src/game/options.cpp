// Options (0x80133010-0x8013420C): named typed settings grouped in sections ([GLOBAL], [GX], ...,
// [PLAYER0-3]), read from text files ("version 2", "name value" lines) inside BOPT resources, kept in a
// 'OPTs' save block, with change callbacks and per-identity clearing. Names are guesses.
// Talks to: res, mcsys, ident; read by nearly every system.
#include "game/common.h"
#include "game/moduletag.h"
#include <ctype.h>
#include "game/mcchunk.h"

extern "C" {
int sprintf(char* s, const char* fmt, ...);
int sscanf(const char* s, const char* fmt, ...);
char* strcpy(char* d, const char* s);
char* strncpy(char* d, const char* s, size_t n);
char* strchr(const char* s, int c);
size_t strlen(const char* s);
int strcasecmp(const char* a, const char* b);
int strncasecmp(const char* a, const char* b, size_t n);
int atoi(const char* s);
double atof(const char* s);
void* memmove(void* d, const void* s, size_t n);
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void* ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got);
int ReleaseResource(void* p);
void AddMemCardChunk(u32 code, u32, void* buf, s32 size, void (*cb)(int));
}
void IdentRegisterCallback(void (*cb)(int slot, int event));
void* operator new(size_t size, const char* tag);

#define OPT_SECTION_NONE 18
#define OPT_MAX_ITEMS 500
#define OPT_MAX_CALLBACKS 8

struct OptValue {
    bool b;       // offset 0x0
    s32 i;        // offset 0x4
    f32 f;        // offset 0x8
    char s[16];   // offset 0xC
};

struct OptItem {
    s32 type;        // offset 0x0 (0 file, 1 bool, 2 int, 3 string, 4 float)
    s32 section;     // offset 0x4
    OptValue value;  // offset 0x8
    char name[20];   // offset 0x24
};

struct OptionsFile {
    u32 unk0;
    s32 count;                     // offset 0x4
    OptItem items[OPT_MAX_ITEMS];  // offset 0x8
};

struct OptCallback {
    const char* name;
    void (*fn)(void);
};

extern "C" {
void RemoveOptionSection(int section);
void HandleOptionEvent(int event);
void HandleIdentityClear(int slot, int cleared);
int ParseOptionsFile(const char* name, int quiet, int section);
const char* GetSectionName(int section);
int FindOrCreateOptionItem(OptItem** out, int section, const char* name);
void SetOptionFloatValue(int section, const char* name, f32 v);
void SetOptionInt(int section, const char* name, s32 v);
void SetOptionBooleanValue(int section, const char* name, bool v);
void SetOptionString(int section, const char* name, const char* s);
bool ParseOptionBool(const char* s);
s32 ParseOptionInt(const char* s);
f32 ParseOptionFloat(const char* s);
}


// Stripped from ET; only its string remains.
extern "C" void OptionsSave(void) { DebugPrint("options.dat"); }

const char* gDefaultOptionsFileName = "default.opt";
s32 gOptionsInitialized;           // initialised
OptionsFile* gOptionsFilePtr;
s32 gOptionPatchUpCount;           // patch-up count
OptItem gOptionPatchUps[8];    // patch-ups re-applied after a save loads
OptCallback gOptionCallbacks[OPT_MAX_CALLBACKS];

extern "C" {

int AreOptionsLoaded(void) { return gOptionsFilePtr != 0; }

void LoadOptionsFile(void) {
    gOptionsInitialized = 1;
    gOptionsFilePtr = new ("OptionsFile") OptionsFile;
    gOptionsFilePtr->count = 0;
    gOptionPatchUpCount = 0;
    for (int i = 0; i < OPT_MAX_CALLBACKS; i++) {
        gOptionCallbacks[i].fn = 0;
    }
    if (!ParseOptionsFile(gDefaultOptionsFileName, 0, OPT_SECTION_NONE)) {
        GamePanic("Can't load %s", gDefaultOptionsFileName);
    }
    AddMemCardChunk('OPTs', 6, gOptionsFilePtr, sizeof(OptionsFile), HandleOptionEvent);
    IdentRegisterCallback(HandleIdentityClear);
}

// Stripped from ET; only its string remains.
void OptionsLoadFile(const char* name) { GamePanic("Couldn't load %s", name); }

void OptionsDefault(int section) {
    if (!ParseOptionsFile(gDefaultOptionsFileName, 0, section)) {
        GamePanic("OptionsDefault: can't load %s", GetSectionName(section));
    }
}

void CheckForLeakedCallbacks(void) {
    for (int i = 0; i < OPT_MAX_CALLBACKS; i++) {
        if (gOptionCallbacks[i].fn) {
            GamePanic("opt: callback %s (%x) was never removed", gOptionCallbacks[i].name, gOptionCallbacks[i].fn);
        }
    }
    delete gOptionsFilePtr;
    gOptionsFilePtr = 0;
}

void GetOrSetOptionFloat(int section, const char* name, f32* v) {
    OptItem* it;
    if (FindOrCreateOptionItem(&it, section, name)) {
        *v = it->value.f;
    } else {
        SetOptionFloatValue(section, name, *v);
    }
}

void SetOptionFloatValue(int section, const char* name, f32 v) {
    OptItem* it;
    FindOrCreateOptionItem(&it, section, name);
    it->value.f = v;
    it->value.i = (int)v;
    it->value.b = 0.0f != v;
    sprintf(it->value.s, "%f", v);
    it->type = 4;
}

void SyncOptionInt(int section, const char* name, s32* v) {
    OptItem* it;
    if (FindOrCreateOptionItem(&it, section, name)) {
        *v = it->value.i;
    } else {
        SetOptionInt(section, name, *v);
    }
}

void SetOptionInt(int section, const char* name, s32 v) {
    OptItem* it;
    FindOrCreateOptionItem(&it, section, name);
    it->value.i = v;
    it->value.f = v;
    it->value.b = v != 0;
    sprintf(it->value.s, "%d", v);
    it->type = 2;
}

void SyncOptionBool(int section, const char* name, bool* v) {
    OptItem* it;
    if (FindOrCreateOptionItem(&it, section, name)) {
        *v = it->value.b;
    } else {
        SetOptionBooleanValue(section, name, *v);
    }
}

void SetOptionBooleanValue(int section, const char* name, bool v) {
    OptItem* it;
    FindOrCreateOptionItem(&it, section, name);
    it->value.b = v;
    it->value.i = v;
    it->value.f = v;
    strcpy(it->value.s, v ? "yes" : "no");
    it->type = 1;
}

void LoadOptionString(int section, const char* name, char* buf, int size) {
    OptItem* it;
    if (FindOrCreateOptionItem(&it, section, name)) {
        strncpy(buf, it->value.s, size);
        buf[size - 1] = 0;
    } else {
        SetOptionString(section, name, buf);
    }
}

void SetOptionString(int section, const char* name, const char* s) {
    OptItem* it;
    FindOrCreateOptionItem(&it, section, name);
    strncpy(it->value.s, s, sizeof(it->value.s));
    it->value.s[sizeof(it->value.s) - 1] = 0;
    it->value.i = ParseOptionInt(it->value.s);
    it->value.f = ParseOptionFloat(it->value.s);
    it->value.b = ParseOptionBool(it->value.s);
    it->type = 3;
    if (strlen(s) > 15) {
        DebugPrint("OPTIONS WARNING: truncating \"%s\" ->\"%s\"", s, it->value.s);
    }
}

int RegisterOptionCallback(const char* name, void (*fn)(void)) {
    for (int i = 0; i < OPT_MAX_CALLBACKS; i++) {
        if (!gOptionCallbacks[i].fn) {
            gOptionCallbacks[i].fn = fn;
            gOptionCallbacks[i].name = name;
            return i;
        }
    }
    GamePanic("opt: too many callbacks (%s)", name);
    return -1;
}

void RemoveOptionCallback(int i, void (*fn)(void)) {
    if (!gOptionCallbacks[i].fn) {
        GamePanic("opt: removing non-existent callback %d", i);
    }
    if (gOptionCallbacks[i].fn != fn) {
        GamePanic("opt: removing callback that doesn't match %s (%p != %p)", gOptionCallbacks[i].name,
                    gOptionCallbacks[i].fn, fn);
    }
    gOptionCallbacks[i].fn = 0;
}

// Stripped from ET; only its string remains.
void OptionsAddPatchup(const char* section, const char* name) {
    GamePanic("OptionsAddPatchup: can't find %s : %s", section, name);
}

int CompareOptionItems(const void* a, const void* b) {
    const OptItem* x = (const OptItem*)a;
    const OptItem* y = (const OptItem*)b;
    int d = x->section - y->section;
    if (!d) {
        return strncasecmp(x->name, y->name, 19);
    }
    return d;
}

void SortOptionItems(void) { qsort(gOptionsFilePtr->items, gOptionsFilePtr->count, sizeof(OptItem), CompareOptionItems); }

const char* SkipWhitespace(const char* s) {
    while (*s && isspace(*s)) {
        s++;
    }
    return s;
}

bool ParseOptionBool(const char* s) {
    s = SkipWhitespace(s);
    if (isdigit(*s)) {
        return atoi(s) != 0;
    }
    return !strcasecmp(s, "yes");
}

s32 ParseOptionInt(const char* s) {
    s = SkipWhitespace(s);
    if (isdigit(*s) || *s == '-') {
        return atoi(s);
    }
    return ParseOptionBool(s);
}

f32 ParseOptionFloat(const char* s) {
    s = SkipWhitespace(s);
    if (isdigit(*s) || *s == '-' || *s == '.') {
        return atof(s);
    }
    return ParseOptionBool(s);
}

int ReadOptionsLine(const char** pp, s32 avail, char* buf, s32 size) {
    const char* p = *pp;
    char* start = buf;
    const char* end = p + avail;
    char* last = buf + size - 1;
    while (p < end && isspace(*p)) {
        p++;
    }
    while (p < end && buf < last && *p != '\r' && *p != '\n') {
        *buf++ = *p++;
    }
    *buf = 0;
    *pp = p;
    return buf != start;
}

const char* GetSectionName(int section) {
    const char* names[] = {
        "GLOBAL",   "GX",       "AI",       "MULTI",   "SOUND",   "GAME",    "PHYSICS", "TRKEDIT", "CONTROL",
        "CONTROL1", "CONTROL2", "CONTROL3", "PLAYER0", "PLAYER1", "PLAYER2", "PLAYER3", "PLAYER_CAREER",
    };
    return names[section];
}

int FindOptionSectionIndex(const char* name) {
    for (int i = 0; i < 17; i++) {
        if (!strcasecmp(name, GetSectionName(i))) {
            return i;
        }
    }
    DebugPrint("Can't get section for %s", name);
    return OPT_SECTION_NONE;
}

int ParseOptionsFile(const char* name, int quiet, int section) {
    s32 size = 0;
    u32 info;
    s32 version;
    const char* cur;
    char line[0x100];
    OptItem* it;
    const char* data = (const char*)ResourceGet(name, 'BOPT', &info, &size, 0, 0);
    int ok = 0;
    if (data) {
        int curSection;
        cur = data;
        int versionOk = 0;
        ok = 1;
        curSection = 0;
        while (ok && ReadOptionsLine(&cur, size - (cur - data), line, sizeof(line))) {
            if (line[0] == '[') {
                char* close = strchr(line, ']');
                int sec = OPT_SECTION_NONE;
                if (close) {
                    *close = 0;
                    sec = FindOptionSectionIndex(line + 1);
                }
                if (sec != OPT_SECTION_NONE) {
                    curSection = sec;
                } else {
                    DebugPrint("opt: bad section on line %d", cur);
                }
            } else if (line[0] == ';' || line[0] == 0 || line[0] == '#') {
            } else if (versionOk) {
                if (gOptionsFilePtr->count < OPT_MAX_ITEMS) {
                    char* sp = strchr(line, ' ');
                    if (sp && *sp) {
                        *sp = 0;
                        if (section == OPT_SECTION_NONE || section == curSection) {
                            FindOrCreateOptionItem(&it, curSection, line);
                            strcpy(it->value.s, sp + 1);
                            it->value.i = ParseOptionInt(it->value.s);
                            it->value.f = ParseOptionFloat(it->value.s);
                            it->value.b = ParseOptionBool(it->value.s);
                            it->type = 0;
                        }
                    } else {
                        DebugPrint("Item %s:%s has no value", GetSectionName(curSection), line);
                    }
                }
            } else if ((sscanf(line, "version %d", &version) == 1 && version == 2) || quiet) {
                versionOk = 1;
            } else {
                DebugPrint("%s: Wrong version", name);
                ok = 0;
            }
        }
        ReleaseResource((void*)data);
    } else {
        DebugPrint("Couldn't open options file: %s", name);
    }
    return ok;
}

int FindOrCreateOptionItem(OptItem** out, int section, const char* name) {
    for (int i = 0; i < gOptionsFilePtr->count; i++) {
        OptItem* it = &gOptionsFilePtr->items[i];
        if (section == it->section && !strncasecmp(name, it->name, 19)) {
            *out = &gOptionsFilePtr->items[i];
            return 1;
        }
    }
    if (gOptionsFilePtr->count < OPT_MAX_ITEMS) {
        OptItem* it = &gOptionsFilePtr->items[gOptionsFilePtr->count];
        gOptionsFilePtr->count++;
        it->section = section;
        strncpy(it->name, name, sizeof(it->name));
        it->name[sizeof(it->name) - 1] = 0;
        if (strlen(name) >= sizeof(it->name)) {
            DebugPrint("OPTIONS WARNING: truncating option name \"%s\" to \"%s\"", name, it->name);
        }
        it->value.s[0] = 0;
        it->value.b = 0;
        it->value.i = 0;
        it->value.f = 0.0f;
        *out = it;
    } else {
        *out = gOptionsFilePtr->items;
    }
    return 0;
}

void RemoveOptionSection(int section) {
    for (int i = 0; i < gOptionsFilePtr->count; i++) {
        if (gOptionsFilePtr->items[i].section == section) {
            gOptionsFilePtr->count--;
            memmove(&gOptionsFilePtr->items[i], &gOptionsFilePtr->items[i] + 1,
                    (gOptionsFilePtr->count - i) * sizeof(OptItem));
            i--;
        }
    }
}

void HandleOptionEvent(int event) {
    if (event == kChunkLoaded) {
        for (int k = 0; k < gOptionPatchUpCount; k++) {
            OptItem* p = &gOptionPatchUps[k];
            for (int i = 0; i < gOptionsFilePtr->count; i++) {
                OptItem* it = &gOptionsFilePtr->items[i];
                if (p->section == it->section && !strcasecmp(p->name, it->name)) {
                    *it = *p;
                }
            }
        }
        for (int k = 0; k < OPT_MAX_CALLBACKS; k++) {
            if (gOptionCallbacks[k].fn) {
                gOptionCallbacks[k].fn();
            }
        }
    } else if (event == 2) {
        DebugPrint("opt: loading error not handled!");
    }
    if (event == 3) {
        SortOptionItems();
    }
}

void HandleIdentityClear(int slot, int cleared) {
    switch (cleared) {
    case 0:
        DebugPrint("Opt: Identity called to say that %d was cleared", slot);
        RemoveOptionSection(slot + 12);
        break;
    }
}

}  // extern "C"
