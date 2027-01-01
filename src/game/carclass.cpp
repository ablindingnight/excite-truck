// Groups trucks by chassis name for vehicle selection. The garage and the Versus selection screen
// keep the class with the chosen truck.
// Ignore letter case and take the first matching class in this order. Check SUV, Truck, Featherweight,
// Heavyweight and Extreme. Each of the 20 base names in carclass.val shares a class with its _E version.
// For example, both versions of Boulder belong to Truck.
// Tracks default to the Truck class. That setting does not restrict which trucks can race.
// Runs but does nothing: the pre-race check finds a class for all 40 chassis names in dirt.val and
// leaves the player's choice alone. Separate race rules can change the truck later.
// Unused: a track setting would replace the default class. An old unlock screen would label trucks
// by class.
// Talks to: driver, garage, mroll, davmap, eve, unlkmenu.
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

// Unused: the game would ignore letter case when matching a track's class name.
// An unknown name would return no class, causing the game to stop with an error.
s32 GetCarClassIdByName(const char* name) { return FindCarClassByName(name)->id; }

// Unused: the old unlock list would use the name in a label such as "SUV Car".
// Asking for the name of an unknown class would return no name.
const char* GetCarClassNameById(s32 id) { return GetCarClassInfo(id)->name; }
