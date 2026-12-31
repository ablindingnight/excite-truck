// Surface types: per-surface grip/slip/drag/sound/effect, overridden from
// trksurf.val or surftype.val, and the surface-name to id lookup.
// Talks to: eve; used by carbody, roadsnd, mutphob, trackobj, tree and actseq.
#include <string.h>
#include <stdio.h>
#include "game/common.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"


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

// For each of the 8 surfaces, the "surface_N" node of trksurf.val (optional) or else of surftype.val replaces grip,
// slip, drag, sound and effect where it has the key, and sets sound_surftype (default N); a surface with no node is
// left as it is.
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
        ValueNode* node = 0;
        if (trk && trk->HasChild(key)) {
            node = trk->FindChild(key);
        } else if (def->HasChild(key)) {
            node = def->FindChild(key);
        }
        if (node) {
            s->grip = node->GetFloat("grip", s->grip);
            s->slip = node->GetFloat("slip", s->slip);
            s->drag = node->GetFloat("drag", s->drag);
            s->sound = node->GetInt("sound", s->sound);
            s->effect = node->GetInt("effect", s->effect);
            s->soundType = node->GetInt("sound_surftype", i);
        }
    }
    FreeValueTable(def);
    if (trk) {
        FreeValueTable(trk);
    }
}

// Clears the unread load flag when the heightfield is freed. All eight surface records retain their values.
void ResetSurfaceTypes(void) { gSurfaceTypesLoaded = 0; }

// Surface i; a number out of range gives surface 0.
SurfType* GetSurfType(int i) {
    if (i < 0 || i >= 8) {
        i = 0;
    }
    return &gSurfTypes[i];
}

// The id of a surface name from a fixed list of 13 (ignoring case; the ids are not in order, for example powerup is
// 1000 and magic_concrete 114); an unknown name is a fatal error.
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
