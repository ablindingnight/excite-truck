// Car classes (0x8013C748-0x8013C9F4): the SUV/Truck/Featherweight/Heavyweight/Extreme classes, each
// bound to its table in carclass.val, and the lookup of a chassis's class. Names are guesses.
// Used by driver and davmap when picking vehicles.
#include <string.h>
#include "game/common.h"
#include "game/carclass.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"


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
    for (CarClass* car_class = gCarClasses; car_class->name; car_class++) {
        car_class->node = 0;
    }
}

CarClass* FindCarClassByName(const char* name) {
    CarClass* car_class;
    for (car_class = gCarClasses; car_class->name; car_class++) {
        if (!strcasecmp(name, car_class->name)) {
            break;
        }
    }
    return car_class;
}

CarClass* FindCarClassById(s32 id) {
    CarClass* car_class;
    for (car_class = gCarClasses; car_class->name; car_class++) {
        if (id == car_class->id) {
            break;
        }
    }
    return car_class;
}

CarClass* GetCarClassInfo(s32 id) { return FindCarClassById(id); }

void LoadCarClassFile(void) {
    ClearCarClassNodes();
    gCarClassTable = LoadValueTable("carclass.val");
    if (gCarClassTable) {
        ValueNode* node;
        for (int i = 0; (node = gCarClassTable->GetChild(i)) != 0; i++) {
            CarClass* car_class = FindCarClassByName(node->GetName());
            if (car_class->id != 6) {
                car_class->node = node;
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
        CarClass* car_class = GetCarClassInfo(i);
        ValueNode* node = car_class->node->FindChild("chassis");
        const char* key;
        const char* val;
        for (int j = 0; node->GetPair(j, &key, &val); j++) {
            if (!strcasecmp(val, chassis)) {
                return car_class->id;
            }
        }
    }
    return 6;
}

s32 GetCarClassIdByName(const char* name) { return FindCarClassByName(name)->id; }

const char* GetCarClassNameById(s32 id) { return GetCarClassInfo(id)->name; }

}  // extern "C"
