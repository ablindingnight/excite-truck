// Sets how ground affects tire forces, drag and rolling sounds. Also identifies collision materials by name.
// Track loading checks eight ground surfaces. For each it takes the track's settings if present, otherwise
// the shared settings. A surface missing from both keeps its previous settings, even across races.
// The US tracks give tire physics the default ground material, with full grip and slip and no surface drag.
// Only the water setting has drag after loading. The wheels never select it for tire forces.
// Rolling sounds use a separate ground map. Before the first track, every surface points to road2.sfx.
// The map uses just two surface numbers, 0 and 2. Either can occur on or off the road. Surface 0
// keeps road2.sfx. Canada and Fiji switch surface 2 to offroad.sfx, which can carry over to later races.
// The shared table assigns road1.sfx and offroad.sfx to two other surfaces absent from the map.
// Objects use a separate list of 13 material names, including wood and metal. An unknown name stops the game.
// Talks to: heightfld, carbody, roadsnd, trackobj, tree, mutphob, actseq, valtable.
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

// Looks for each numbered surface in trksurf.val first, then surftype.val. A matching track entry replaces
// the shared entry as a whole. Missing grip, slip, drag, wheel sound and effect values keep their old settings.
// The rolling sound defaults to the surface number for a matching entry. With no entry nothing changes.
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

// Runs but does nothing: freeing the ground clears an unread marker and leaves all eight surfaces unchanged.
void ResetSurfaceTypes(void) { gSurfaceTypesLoaded = 0; }

// Returns the requested ground settings. An out-of-range number uses the first surface.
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
