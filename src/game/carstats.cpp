// Car stats: one entry per chassis from car_stats.val, each with up to five
// numbered stat name/value pairs. "CarStatsLookup" is the engine's own name (from its message).
// Shown in the truck select and garage screens; CarStatsInit and CarStatsShutdown wrap the table.
// Called from: garage and mroll.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/carstats.h"



#define MAX_CAR_STATS 5

#include "game/carstat.h"

u8 gCarStatsInitialized;
ValueTable* gCarStatsTable;
CarStats* gCarStatsArray;
s32 gCarStatsCount;

// Reads car_stats.val: every "carstats" node with a chassis becomes an entry holding its stat_name_N and stat_value_N
// pairs (N from 1; the first missing name or value ends the list; more than 5 pairs, or none, is a fatal error).
void CarStatsInit(void) {
    int i;
    ValueNode* entry;
    CarStats* cs;

    gCarStatsInitialized = 1;
    // Load car_stats.val and count every "carstats" entry that specifies a chassis name.
    gCarStatsTable = LoadValueTable("car_stats.val");
    gCarStatsCount = 0;
    for (i = 0; (entry = gCarStatsTable->GetChild(i)) != NULL; i++) {
        if (strcasecmp(entry->GetName(), "carstats") == 0 && entry->Has("chassis")) {
            gCarStatsCount++;
        }
    }

    // Allocate gCarStatsArray; for each chassis read stat_name_N / stat_value_N from N = 1 until a pair is missing
    // (more than MAX_CAR_STATS, or none, is a fatal error).
    gCarStatsArray = new ("car_stats") CarStats[gCarStatsCount];
    int n = 0;
    for (i = 0; (entry = gCarStatsTable->GetChild(i)) != NULL; i++) {
        if (strcasecmp(entry->GetName(), "carstats") == 0 && entry->Has("chassis")) {
            u32 k;

            cs = &gCarStatsArray[n++];
            memset(cs, 0, sizeof(CarStats));
            cs->chassis = entry->GetValue("chassis");
            for (k = 0;; k++) {
                char name_key[0x14];
                char value_key[0x14];

                SafeSprintf(name_key, sizeof(name_key), "stat_name_%d", k + 1);
                SafeSprintf(value_key, sizeof(value_key), "stat_value_%d", k + 1);
                if (!entry->Has(name_key) || !entry->Has(value_key)) {
                    break;
                }
                if (k >= MAX_CAR_STATS) {
                    GamePanic("stat table for %s has too many stats (limit: %d)", cs->chassis, MAX_CAR_STATS);
                }
                cs->stats[k].name = entry->GetValue(name_key);
                cs->stats[k].value = entry->GetIntValue(value_key);
            }
            if (k == 0) {
                GamePanic("stat table for %s has no stats! (maybe you didn't number from 1)", cs->chassis);
            }
        }
    }
}

// The entry for that chassis (ignoring case); a fatal error if there is none.
CarStats* CarStatsLookup(const char* chassis) {
    for (int i = 0; i < gCarStatsCount; i++) {
        if (strcasecmp(gCarStatsArray[i].chassis, chassis) == 0) {
            return &gCarStatsArray[i];
        }
    }
    GamePanic("CarStatsLookup: no such car as %s, AFAIK", chassis);
    return NULL;
}

// MenuDoRollCall, SelectVehicleAndColor and DisplayCarUnlockScreen clear the
// car stats flag and count, delete the array and release the table.
void CarStatsShutdown(void) {
    gCarStatsInitialized = 0;
    delete[] gCarStatsArray;
    gCarStatsArray = NULL;
    gCarStatsCount = 0;
    FreeValueTable(gCarStatsTable);
}
