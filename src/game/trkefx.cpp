// Track effect tables: loads trkefx.val, sh_trkefx.val and race.res/efx.val
// on first use and looks entries up across them.
// Talks to: valtable and res; read by every effect subsystem.
#include "game/common.h"
#include "game/trkefx.h"
#include "game/valtable.h"
#include "game/moduletag.h"
#include "game/simplearray.h"


u8 gTrackEffectsLoaded;  // tables loaded
u8 gTrackEffectsInitialized;
FixedSimpleArray<ValueTable*, 4> gTrackEffectTables;

// Tries to load a named value table and appends a nonnull result to the track effect tables.
void RegisterValueTable(const char* name) {
    ValueTable* table = TryLoadValueTable(name);
    if (table) {
        gTrackEffectTables.Push(table);
    }
}

// Tries three effect tables and sets the loaded flag even when some or all of the tables are missing.
void LoadEffectFiles(void) {
    RegisterValueTable("trkefx.val");
    RegisterValueTable("sh_trkefx.val");
    RegisterValueTable("race.res/efx.val");
    gTrackEffectsLoaded = 1;
}

// Marks track effects initialized but not loaded and resets the effect table count to zero.
void InitTrackEffectTables(void) {
    gTrackEffectsLoaded = 0;
    gTrackEffectsInitialized = 1;
    gTrackEffectTables.count = 0;
}

// Frees the counted track effect tables and clears the count, loaded flag and initialized flag.
void FreeTrackEffectTables(void) {
    for (int i = 0; i < gTrackEffectTables.count; i++) {
        FreeValueTable(gTrackEffectTables[i]);
    }
    gTrackEffectTables.count = 0;
    gTrackEffectsLoaded = 0;
    gTrackEffectsInitialized = 0;
}

// Loads the effect tables on first use, then returns the node called name from the first table that has it, or 0.
ValueNode* FindTrackEffectNode(const char* name) {
    if (!gTrackEffectsLoaded) {
        LoadEffectFiles();
    }
    for (int i = 0; i < gTrackEffectTables.count; i++) {
        if (gTrackEffectTables[i]->HasChild(name)) {
            return gTrackEffectTables[i]->FindChild(name);
        }
    }
    return 0;
}

// Particle and mist setup enumerate the effect tables that loaded.
// The first request loads them and an out-of-range index returns null.
ValueTable* GetTrackEffectTable(int index) {
    if (!gTrackEffectsLoaded) {
        LoadEffectFiles();
    }
    if (index >= 0 && index < gTrackEffectTables.count) {
        return gTrackEffectTables[index];
    }
    return 0;
}
