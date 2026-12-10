// Surface types (0x801D02B0-0x801D0590): per-surface grip/slip/drag/sound/effect, overridden from
// trksurf.val or surftype.val, and the surface-name to id lookup. Names are guesses apart from keys.
// Talks to: eve; used by carbody, roadsnd, mutphob, trackobj, tree and actseq.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
int sprintf(char* s, const char* fmt, ...);
int strcasecmp(const char* a, const char* b);
void GamePanic(const char* fmt, ...);     // fatal: print, then exit() -> PPCHalt (never returns)
ValueTable* LoadValueTable(const char* name);  // load value file
ValueTable* TryLoadValueTable(const char* name);  // load value file, quiet
void FreeValueTable(ValueTable* t);
}

#include "game/surftype.h"

struct SurfName {
    const char* name;
    s32 id;
};

// DUMP_DATA gSurfTypes {f32,f32,f32,s8,u8,s32}
SurfType gSurfTypes[8] = {
#include "dumpdata/gSurfTypes.inc"
};

u8 gSurfaceTypesLoaded;  // loaded

extern "C" {

void LoadSurfaceTypes(void) {
    ValueTable* def;
    ValueTable* trk;
    gSurfaceTypesLoaded = 1;
    def = LoadValueTable("surftype.val");
    trk = TryLoadValueTable("trksurf.val");
    for (int i = 0; i < 8; i++) {
        SurfType* s = &gSurfTypes[i];
        char key[64];
        sprintf(key, "surface_%d", i);
        ValueNode* n = 0;
        if (trk && trk->HasChild(key)) {
            n = trk->FindChild(key);
        } else if (def->HasChild(key)) {
            n = def->FindChild(key);
        }
        if (n) {
            s->grip = n->GetFloat("grip", s->grip);
            s->slip = n->GetFloat("slip", s->slip);
            s->drag = n->GetFloat("drag", s->drag);
            s->sound = n->GetInt("sound", s->sound);
            s->effect = n->GetInt("effect", s->effect);
            s->soundType = n->GetInt("sound_surftype", i);
        }
    }
    FreeValueTable(def);
    if (trk) {
        FreeValueTable(trk);
    }
}

void ResetSurfaceTypes(void) { gSurfaceTypesLoaded = 0; }

SurfType* GetSurfType(int i) {
    if (i < 0 || i >= 8) {
        i = 0;
    }
    return &gSurfTypes[i];
}

s32 GetSurfaceTypeId(const char* name) {
    SurfName names[13] = {
        {"default", 100}, {"concrete", 101}, {"metal", 105},  {"plastic", 106},        {"rubber", 107},
        {"wood", 108},    {"wall", 110},     {"hay", 111},    {"powerup", 1000},       {"magic_concrete", 114},
        {"tree", 115},    {"tree_fragile", 116}, {"spring", 1002},
    };
    for (u32 i = 0; i < 13; i++) {
        if (!strcasecmp(name, names[i].name)) {
            return names[i].id;
        }
    }
    GamePanic("surftype: invalid surface type '%s'", name);
    return 100;
}

}  // extern "C"
