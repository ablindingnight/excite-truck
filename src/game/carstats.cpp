// Car stats (0x8001880C-0x80018B70): one entry per chassis from car_stats.val, each with up to five
// numbered stat name/value pairs. "CarStatsLookup" is the engine's own name (from its message); the
// others are guesses.
// Shown in the truck select and garage screens; CarStatsInit and CarStatsShutdown wrap the table.
// Called from: garage and mroll.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
}

void* operator new[](size_t size, const char* tag);

#define MAX_CAR_STATS 5

#include "game/carstat.h"

u8 gCarStatsInitialized;
ValueTable* gCarStatsTable;
CarStats* gCarStatsArray;
s32 gCarStatsCount;

void CarStatsInit(void) {
    int i;
    ValueNode* entry;
    CarStats* cs;

    gCarStatsInitialized = 1;
    gCarStatsTable = LoadValueTable("car_stats.val");
    gCarStatsCount = 0;
    for (i = 0; (entry = gCarStatsTable->GetChild(i)) != NULL; i++) {
        if (strcasecmp(entry->GetName(), "carstats") == 0 && entry->Has("chassis")) {
            gCarStatsCount++;
        }
    }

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

CarStats* CarStatsLookup(const char* chassis) {
    for (int i = 0; i < gCarStatsCount; i++) {
        if (strcasecmp(gCarStatsArray[i].chassis, chassis) == 0) {
            return &gCarStatsArray[i];
        }
    }
    GamePanic("CarStatsLookup: no such car as %s, AFAIK", chassis);
    return NULL;
}

void CarStatsShutdown(void) {
    gCarStatsInitialized = 0;
    delete[] gCarStatsArray;
    gCarStatsArray = NULL;
    gCarStatsCount = 0;
    FreeValueTable(gCarStatsTable);
}
