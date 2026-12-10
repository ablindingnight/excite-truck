// Car classes (0x8013C748-0x8013C9F4): the SUV/Truck/Featherweight/Heavyweight/Extreme classes, each
// bound to its table in carclass.val, and the lookup of a chassis's class. Names are guesses.
// Used by driver and davmap when picking vehicles.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
}

struct CarClass {
    const char* name;  // offset 0x0
    s32 id;            // offset 0x4
    ValueNode* node;   // offset 0x8
};

ValueTable* gCarClassTable;  // carclass.val

CarClass gCarClasses[] = {
    {"SUV", 0, 0}, {"Truck", 1, 0}, {"Featherweight", 2, 0}, {"Heavyweight", 3, 0}, {"Extreme", 4, 0}, {0, 6, 0},
};

extern "C" {

void ClearCarClassNodes(void) {
    for (CarClass* c = gCarClasses; c->name; c++) {
        c->node = 0;
    }
}

CarClass* FindCarClassByName(const char* name) {
    CarClass* c;
    for (c = gCarClasses; c->name; c++) {
        if (!strcasecmp(name, c->name)) {
            break;
        }
    }
    return c;
}

CarClass* FindCarClassById(s32 id) {
    CarClass* c;
    for (c = gCarClasses; c->name; c++) {
        if (id == c->id) {
            break;
        }
    }
    return c;
}

CarClass* fn_8013C800(s32 id) { return FindCarClassById(id); }

void LoadCarClassFile(void) {
    ClearCarClassNodes();
    gCarClassTable = LoadValueTable("carclass.val");
    if (gCarClassTable) {
        ValueNode* n;
        for (int i = 0; (n = gCarClassTable->GetChild(i)) != 0; i++) {
            CarClass* c = FindCarClassByName(n->GetName());
            if (c->id != 6) {
                c->node = n;
            }
        }
    } else {
        GamePanic("carclass: no class file?");
    }
}

void FreeCarClassFile(void) {
    ClearCarClassNodes();
    FreeValueTable(gCarClassTable);
    gCarClassTable = 0;
}

s32 FindCarClassByChassis(const char* chassis) {
    for (int i = 0; i < 5; i++) {
        CarClass* c = fn_8013C800(i);
        ValueNode* n = c->node->FindChild("chassis");
        const char* key;
        const char* val;
        for (int j = 0; n->GetPair(j, &key, &val); j++) {
            if (!strcasecmp(val, chassis)) {
                return c->id;
            }
        }
    }
    return 6;
}

s32 GetCarClassIdByName(const char* name) { return FindCarClassByName(name)->id; }

const char* GetCarClassNameById(s32 id) { return fn_8013C800(id)->name; }

}  // extern "C"
