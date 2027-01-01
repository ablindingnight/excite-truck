// Finds course settings for weather, water, skid marks and other effects.
// On the first request the game tries trkefx.val, sh_trkefx.val and race.res/efx.val in that order.
// It skips missing files and keeps the tables it finds until the track closes.
// A search for a whole section name ignores letter case and stops at the first match.
// Two other searches check the beginnings of section names and require matching letter case.
// The game checks all loaded tables for names starting with "trkeffect" when preparing particles.
// Runs but does nothing: with one player the game looks for names starting with "mist" and finds none.
// With more than one player the game skips the mist search.
// Talks to: efxman, valtable, res, precip, partemit, weather, skid, waterpool.
#include "game/common.h"
#include "game/trkefx.h"
#include "game/valtable.h"
#include "game/moduletag.h"
#include "game/simplearray.h"


u8 gTrackEffectsLoaded;  // tables loaded
u8 gTrackEffectsInitialized;
FixedSimpleArray<ValueTable*, 4> gTrackEffectTables;

// Keep the table if the game finds it.
void RegisterValueTable(const char* name) {
    ValueTable* table = TryLoadValueTable(name);
    if (table) {
        gTrackEffectTables.Push(table);
    }
}

// Try all three files even if some are missing. The game will not try missing files again
// until it sets up track effects for another load.
void LoadEffectFiles(void) {
    RegisterValueTable("trkefx.val");
    RegisterValueTable("sh_trkefx.val");
    RegisterValueTable("race.res/efx.val");
    gTrackEffectsLoaded = 1;
}

// Start track setup with an empty list. The first request for effects settings adds the tables the game can find.
void InitTrackEffectTables(void) {
    gTrackEffectsLoaded = 0;
    gTrackEffectsInitialized = 1;
    gTrackEffectTables.count = 0;
}

// Release the tables and clear the list when race effects shut down.
void FreeTrackEffectTables(void) {
    for (int i = 0; i < gTrackEffectTables.count; i++) {
        FreeValueTable(gTrackEffectTables[i]);
    }
    gTrackEffectTables.count = 0;
    gTrackEffectsLoaded = 0;
    gTrackEffectsInitialized = 0;
}

// Return the first section with the requested name, ignoring letter case.
// Return no section if none of the loaded tables contains that name.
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

// Return a loaded table by its place in the list. A request outside the list returns no table.
ValueTable* GetTrackEffectTable(int index) {
    if (!gTrackEffectsLoaded) {
        LoadEffectFiles();
    }
    if (index >= 0 && index < gTrackEffectTables.count) {
        return gTrackEffectTables[index];
    }
    return 0;
}
