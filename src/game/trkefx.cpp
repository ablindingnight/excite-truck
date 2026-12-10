// Track effect tables (0x802AE2E0-0x802AE5E0): loads trkefx.val, sh_trkefx.val and race.res/efx.val
// on first use and looks entries up across them. Names are guesses.
// Talks to: valtable and res; read by every effect subsystem.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/arrayref.h"

extern "C" {
ValueTable* TryLoadValueTable(const char* name);  // load value file, quiet
void FreeValueTable(ValueTable* t);
}

struct TableList : ArrayRef<ValueTable*> {
    TableList(void) : ArrayRef<ValueTable*>(storage, 4) {}
    ValueTable* storage[4];
};

u8 gTrackEffectsLoaded;  // tables loaded
u8 gTrackEffectsInitialized;
TableList gTrackEffectTables;

extern "C" {

void RegisterValueTable(const char* name) {
    ValueTable* t = TryLoadValueTable(name);
    if (t) {
        *gTrackEffectTables.Next() = t;
    }
}

void LoadEffectFiles(void) {
    RegisterValueTable("trkefx.val");
    RegisterValueTable("sh_trkefx.val");
    RegisterValueTable("race.res/efx.val");
    gTrackEffectsLoaded = 1;
}

void InitTrackEffectTables(void) {
    gTrackEffectsLoaded = 0;
    gTrackEffectsInitialized = 1;
    gTrackEffectTables.count = 0;
}

void FreeTrackEffectTables(void) {
    for (int i = 0; i < gTrackEffectTables.count; i++) {
        FreeValueTable(gTrackEffectTables.data[i]);
    }
    gTrackEffectTables.count = 0;
    gTrackEffectsLoaded = 0;
    gTrackEffectsInitialized = 0;
}

ValueNode* FindTrackEffectNode(const char* name) {
    if (!gTrackEffectsLoaded) {
        LoadEffectFiles();
    }
    for (int i = 0; i < gTrackEffectTables.count; i++) {
        if (gTrackEffectTables.data[i]->HasChild(name)) {
            return gTrackEffectTables.data[i]->FindChild(name);
        }
    }
    return 0;
}

ValueTable* GetTrackEffectTable(int index) {
    if (!gTrackEffectsLoaded) {
        LoadEffectFiles();
    }
    if (index >= 0 && index < gTrackEffectTables.count) {
        return gTrackEffectTables.data[index];
    }
    return 0;
}

}  // extern "C"
