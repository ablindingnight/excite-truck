// Car classes: the SUV/Truck/Featherweight/Heavyweight/Extreme classes, each bound to its table
// in carclass.val, and chassis class lookup. Called by: davmap, driver, eve, garage, mroll, unlkmenu.
#include <string.h>
#include "game/common.h"
#include "game/carclass.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"


struct CarClass {
    // Class name matched by FindCarClassByName; a null name ends the table.
    const char* name;  // offset 0x0
    // Class number, 0 to 4; the end entry's 6 means no class.
    s32 id;            // offset 0x4
    // The class's node in carclass.val, or 0 when the file has none.
    ValueNode* node;   // offset 0x8
};

ValueTable* gCarClassTable;  // carclass.val

CarClass gCarClasses[] = {
    {"SUV", 0, 0}, {"Truck", 1, 0}, {"Featherweight", 2, 0}, {"Heavyweight", 3, 0}, {"Extreme", 4, 0}, {0, 6, 0},
};

// Clears the node pointer of each named car class while preserving its name and ID.
void ClearCarClassNodes(void) {
    for (CarClass* car_class = gCarClasses; car_class->name; car_class++) {
        car_class->node = 0;
    }
}

// The class with that name (ignoring case); the end entry (id 6) when there is none.
CarClass* FindCarClassByName(const char* name) {
    CarClass* car_class;
    for (car_class = gCarClasses; car_class->name; car_class++) {
        if (!strcasecmp(name, car_class->name)) {
            break;
        }
    }
    return car_class;
}

// Finds a named class by ID. A miss returns the end entry, which
// has no name and carries ID 6.
CarClass* FindCarClassById(s32 id) {
    CarClass* car_class;
    for (car_class = gCarClasses; car_class->name; car_class++) {
        if (id == car_class->id) {
            break;
        }
    }
    return car_class;
}

// Looks up a car class record by ID, returning the nameless entry with ID 6 on a miss.
CarClass* GetCarClassInfo(s32 id) { return FindCarClassById(id); }

// Loads carclass.val and attaches each node whose name matches a class (ignoring case) to that class; other nodes are
// skipped. A missing file is a fatal error.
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

// Detaches the car class nodes before freeing the value table and clearing its pointer.
void FreeCarClassFile(void) {
    ClearCarClassNodes();
    FreeValueTable(gCarClassTable);
    gCarClassTable = 0;
}

// The class (0 to 4) whose "chassis" list holds that chassis name, or 6 when none does.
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

// Unused by shipped tracks. Converts a class name to an ID ignoring case, or returns 6 for an unknown name.
s32 GetCarClassIdByName(const char* name) { return FindCarClassByName(name)->id; }

// Unused unlock list lookup. Returns the class name for a car label or null for an unknown ID.
const char* GetCarClassNameById(s32 id) { return GetCarClassInfo(id)->name; }
