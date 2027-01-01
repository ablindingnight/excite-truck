// At startup LoadOptionsFile reads default.opt (version 2) and registers the whole settings table
// as version 6 of the OPTs save chunk.
// The file supplies 50 settings in GAME, GLOBAL, GX and SOUND. A setting keeps boolean, integer, float and
// text forms. Lookup matches the section and the first 19 name characters, ignoring case.
// The sync functions read a match or store the caller's starting value. At the 500-item limit a missing
// key gives the setter the first item instead. Its name and section stay put while its type and value change.
// Loading the chunk replaces the table before calling registered listeners. Changing one setting does not
// call them. Before saving, the handler sorts by section and name. Clearing a profile removes its
// player section (PLAYER0 to PLAYER3, section number 12 + slot). Race resets and replays keep the table.
// Unused: patching up a loaded table (the count stays zero) and reloading just SOUND through the old
// options screen. Shutdown checks for leftover callbacks before freeing the table.
// Talks to: app, res, mcsys, ident, mixer, musicplr, mrender, opsound.
#include "game/ident.h"
#include "game/mem.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/mcsys.h"
#include "game/options.h"
#include "game/res.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <ctype.h>
#include "game/mcchunk.h"

#define OPT_SECTION_NONE 18
#define OPT_MAX_ITEMS 500
#define OPT_MAX_CALLBACKS 8

struct OptValue {
    // One setting in four forms; setters fill all. ParseOptionsFile copies s with no length check.
    bool b;       // offset 0x0
    s32 i;        // offset 0x4
    f32 f;        // offset 0x8
    char s[16];   // offset 0xC
};

struct OptItem {
    s32 type;        // offset 0x0 (0 file, 1 bool, 2 int, 3 string, 4 float)
    // Section number; 18 (OPT_SECTION_NONE) is no section.
    s32 section;     // offset 0x4
    OptValue value;  // offset 0x8
    // Cut to 19 characters; matched ignoring case.
    char name[20];   // offset 0x24
};

struct OptionsFile {
    // Never set or read.
    u32 unk0;
    s32 count;                     // offset 0x4
    OptItem items[OPT_MAX_ITEMS];  // offset 0x8
};

struct OptCallback {
    // Used in the panic messages only: a save load calls every callback.
    const char* name;
    // 0 marks a free slot.
    void (*fn)(void);
};

void RemoveOptionSection(int section);
void HandleOptionEvent(int event);
void HandleIdentityClear(int slot, int cleared);
int ParseOptionsFile(const char* name, int anyVersion, int section);
const char* GetSectionName(int section);
int FindOrCreateOptionItem(OptItem** out, int section, const char* name);
bool ParseOptionBool(const char* text);
s32 ParseOptionInt(const char* text);
f32 ParseOptionFloat(const char* text);


// Unused: stripped save helper. The live save goes through the OPTs chunk.
void OptionsSave(void) { DebugPrint("options.dat"); }

const char* gDefaultOptionsFileName = "default.opt";
s32 gOptionsInitialized;           // initialised
OptionsFile* gOptionsFilePtr;
s32 gOptionPatchUpCount;           // patch-up count: LoadOptionsFile sets it to 0 and nothing raises it
OptItem gOptionPatchUps[8];    // patch-ups copied over the options after a save loads; nothing fills them
OptCallback gOptionCallbacks[OPT_MAX_CALLBACKS];

// Tests for an options file object before display setting writes and render callback setup or removal.
int AreOptionsLoaded(void) { return gOptionsFilePtr != 0; }

// Makes the options table, clears the callbacks, loads the default options file (not finding it is fatal), adds the
// 'OPTs' memory card chunk and hooks up the identity clear handler.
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

// Unused: stripped load helper. LoadOptionsFile reads the defaults directly.
void OptionsLoadFile(const char* name) { GamePanic("Couldn't load %s", name); }

// Unused: the old sound menu's default button would reload just SOUND (section 4).
void OptionsDefault(int section) {
    if (!ParseOptionsFile(gDefaultOptionsFileName, 0, section)) {
        GamePanic("OptionsDefault: can't load %s", GetSectionName(section));
    }
}

// A callback that was never removed is fatal; then deletes the options table.
void CheckForLeakedCallbacks(void) {
    for (int i = 0; i < OPT_MAX_CALLBACKS; i++) {
        if (gOptionCallbacks[i].fn) {
            GamePanic("opt: callback %s (%x) was never removed", gOptionCallbacks[i].name, gOptionCallbacks[i].fn);
        }
    }
    delete gOptionsFilePtr;
    gOptionsFilePtr = 0;
}

// Gives the option's value when it exists; otherwise creates it from *setting.
void GetOrSetOptionFloat(int section, const char* name, f32* setting) {
    OptItem* it;
    if (FindOrCreateOptionItem(&it, section, name)) {
        *setting = it->value.f;
    } else {
        SetOptionFloatValue(section, name, *setting);
    }
}

// Stores the value as a float option, with its integer, boolean and text forms.
void SetOptionFloatValue(int section, const char* name, f32 setting) {
    OptItem* it;
    FindOrCreateOptionItem(&it, section, name);
    it->value.f = setting;
    it->value.i = (int)setting;
    it->value.b = setting != 0.0f;
    sprintf(it->value.s, "%f", setting);
    it->type = 4;
}

// Gives the option's integer value when it exists; otherwise creates it from *setting.
void SyncOptionInt(int section, const char* name, s32* setting) {
    OptItem* it;
    if (FindOrCreateOptionItem(&it, section, name)) {
        *setting = it->value.i;
    } else {
        SetOptionInt(section, name, *setting);
    }
}

// Stores the value as an integer option, with its float, boolean and text forms.
void SetOptionInt(int section, const char* name, s32 setting) {
    OptItem* it;
    FindOrCreateOptionItem(&it, section, name);
    it->value.i = setting;
    it->value.f = setting;
    it->value.b = setting != 0;
    sprintf(it->value.s, "%d", setting);
    it->type = 2;
}

// Gives the option's boolean value when it exists; otherwise creates it from *setting.
void SyncOptionBool(int section, const char* name, bool* setting) {
    OptItem* it;
    if (FindOrCreateOptionItem(&it, section, name)) {
        *setting = it->value.b;
    } else {
        SetOptionBooleanValue(section, name, *setting);
    }
}

// Stores the value as a boolean option (text "yes" or "no"), with its integer and float forms.
void SetOptionBooleanValue(int section, const char* name, bool setting) {
    OptItem* it;
    FindOrCreateOptionItem(&it, section, name);
    it->value.b = setting;
    it->value.i = setting;
    it->value.f = setting;
    strcpy(it->value.s, setting ? "yes" : "no");
    it->type = 1;
}

// Copies the option's text into buf when it exists; otherwise creates it from buf.
void LoadOptionString(int section, const char* name, char* buf, int size) {
    OptItem* it;
    if (FindOrCreateOptionItem(&it, section, name)) {
        strncpy(buf, it->value.s, size);
        buf[size - 1] = 0;
    } else {
        SetOptionString(section, name, buf);
    }
}

// Store at most 15 characters plus a terminator, cutting off longer text, and parse the stored form.
void SetOptionString(int section, const char* name, const char* text) {
    OptItem* it;
    FindOrCreateOptionItem(&it, section, name);
    strncpy(it->value.s, text, sizeof(it->value.s));
    it->value.s[sizeof(it->value.s) - 1] = 0;
    it->value.i = ParseOptionInt(it->value.s);
    it->value.f = ParseOptionFloat(it->value.s);
    it->value.b = ParseOptionBool(it->value.s);
    it->type = 3;
    if (strlen(text) > 15) {
        DebugPrint("OPTIONS WARNING: truncating \"%s\" ->\"%s\"", text, it->value.s);
    }
}

// Takes the first free callback slot and returns its number; none free is fatal.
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

// Frees the callback slot; a slot that is empty or holds another function is fatal.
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

// Unused: stripped patch-up helper. No entry is added to the patch-up list.
void OptionsAddPatchup(const char* section, const char* name) {
    GamePanic("OptionsAddPatchup: can't find %s : %s", section, name);
}

// Orders by section, then by name (the first 19 characters, case ignored).
int CompareOptionItems(const void* a, const void* b) {
    const OptItem* x = (const OptItem*)a;
    const OptItem* y = (const OptItem*)b;
    int d = x->section - y->section;
    if (!d) {
        return strncasecmp(x->name, y->name, 19);
    }
    return d;
}

// Sorts option items by section and then by the first 19 characters of the name, ignoring case.
void SortOptionItems(void) {
    qsort(gOptionsFilePtr->items, gOptionsFilePtr->count, sizeof(OptItem), CompareOptionItems);
}

// The text after any leading white space.
const char* SkipWhitespace(const char* text) {
    while (*text && isspace(*text)) {
        text++;
    }
    return text;
}

// Text starting with a digit is true when its value is not 0; any other text is true only when it is "yes" (case
// ignored).
bool ParseOptionBool(const char* text) {
    text = SkipWhitespace(text);
    if (isdigit(*text)) {
        return atoi(text) != 0;
    }
    return !strcasecmp(text, "yes");
}

// The number when the text starts like one (a digit or minus), else the boolean value (1 or 0).
s32 ParseOptionInt(const char* text) {
    text = SkipWhitespace(text);
    if (isdigit(*text) || *text == '-') {
        return atoi(text);
    }
    return ParseOptionBool(text);
}

// The number when the text starts like one (a digit, minus or period), else the boolean value (1 or 0).
f32 ParseOptionFloat(const char* text) {
    text = SkipWhitespace(text);
    if (isdigit(*text) || *text == '-' || *text == '.') {
        return atof(text);
    }
    return ParseOptionBool(text);
}

// Skips white space, then copies the rest of the line (up to the end of data, a line break or the buffer size) into
// buf; returns whether it copied anything.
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

// The name of the option section by number (GLOBAL, GX, AI, MULTI, SOUND, GAME, PHYSICS, TRKEDIT, CONTROL, CONTROL1
// to 3, PLAYER0 to 3, PLAYER_CAREER).
const char* GetSectionName(int section) {
    const char* names[] = {
        "GLOBAL",   "GX",       "AI",       "MULTI",   "SOUND",   "GAME",    "PHYSICS", "TRKEDIT", "CONTROL",
        "CONTROL1", "CONTROL2", "CONTROL3", "PLAYER0", "PLAYER1", "PLAYER2", "PLAYER3", "PLAYER_CAREER",
    };
    return names[section];
}

// Find a section ignoring case. On a miss return the no-section number, and the parser keeps its previous section.
int FindOptionSectionIndex(const char* name) {
    for (int i = 0; i < 17; i++) {
        if (!strcasecmp(name, GetSectionName(i))) {
            return i;
        }
    }
    DebugPrint("Can't get section for %s", name);
    return OPT_SECTION_NONE;
}

// Read BOPT text starting in GLOBAL. Recognised section headers change the destination.
// Skip empty lines and comments. The first setting line must be the version 2 declaration.
// While there is room, split later settings at the first space, copy the value with no length check and derive
// its boolean, integer and float forms. Return 0 for a missing resource or a rejected version line.
// Reaching the end without a version line still returns 1 if there was no rejected line.
// Unused: bypassing the version check or filtering by section. Startup requests every section.
int ParseOptionsFile(const char* name, int anyVersion, int section) {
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
            } else if ((sscanf(line, "version %d", &version) == 1 && version == 2) || anyVersion) {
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

// Match section and the first 19 name characters ignoring case. A miss returns 0 with a new empty item,
// or with the first existing item when full. A longer new name is cut to 19 characters.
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

// Removes every option of the section from the table.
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

// After loading, call registered listeners. A failed load is not handled. Sort before saving.
// Unused: copying patch-ups over loaded settings. The patch-up count stays zero.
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

// When an identity slot is cleared (cleared 0), removes option section slot + 12.
void HandleIdentityClear(int slot, int cleared) {
    switch (cleared) {
    case 0:
        DebugPrint("Opt: Identity called to say that %d was cleared", slot);
        RemoveOptionSection(slot + 12);  // player sections start at 12
        break;
    }
}
