// Keeps a list of recent hits for each truck, but the game never puts a hit on the list.
// Race setup and race resets clear four entries per truck. Each view gets four empty entries
// for the truck the camera follows, so this list supplies no damage bars for other trucks.
// The game also checks for trailers, but no event uses them. Race cleanup frees the lists.
// Talks to: phystask, trailer, racing.
#include "game/raceopts.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/statepacket.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mathutil.h"
#include "game/dmginfo.h"


struct DmgInfoSlot {
    // Runs but does nothing: there is never a hit to age. After half a second the amount would fall
    // by half a unit per second down to zero. After a second and a half the entry would expire.
    void Update(void) {
        if (id >= 0) {
            age += kFrameTime;
            if (age > 1.5f) {
                id = -1;
            } else if (age > 0.5f) {
                amount = MaxF(0.0f, amount - 0.5f * kFrameTime);
            }
        }
    }
    // Every entry stays empty.
    // Unused: a filled entry would identify the truck hit.
    s32 id;      // offset 0x0
    // Seconds since the hit. Stays at zero.
    f32 age;     // offset 0x4
    // Amount left to fade. Stays at zero.
    f32 amount;  // offset 0x8
};

struct DmgCar {
    // Clears all four recent hits for one truck.
    void Reset(void) {
        int j;
        for (j = 0; j < 4; j++) {
            slots[j].id = -1;
            slots[j].amount = 0.0f;
            slots[j].age = 0.0f;
        }
    }
    DmgInfoSlot slots[4];
};


DmgCar* gDamageCarInfo;

// Makes an empty list for each of the eight possible trucks.
void InitializeDamageInfo(void) {
    gDamageCarInfo = new ("dmg_car_info") DmgCar[kRaceCarSlots];
    InitializeDamageSlots();
}

// Frees the lists when the race ends.
void FreeDamageInfo(void) {
    delete[] gDamageCarInfo;
    gDamageCarInfo = 0;
}

// Clears all the lists at race setup and when race physics restarts.
void InitializeDamageSlots(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        gDamageCarInfo[i].Reset();
    }
}

// Runs but does nothing: the check for hits finds four empty entries for each truck.
void UpdateDamageSlots(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        DmgCar* car_info = &gDamageCarInfo[i];
        for (int j = 0; j < 4; j++) {
            car_info->slots[j].Update();
        }
    }
}

// Each view gets four empty entries from the truck its camera follows. The game clears the damage
// and damage state in each entry but leaves the separate amount for the damage bar untouched.
// Unused: a filled entry would take all three values from the truck hit.
// The game then checks whether the event uses trailers. No US event does.
void FillDamageInfo(StatePacket* race) {
    DmgInfoSlot* slot;
    WorldHitInfo* out_slot;
    for (int i = 0; i < race->numViews; i++) {
        CamView* view = &race->views[i];
        out_slot = view->hits;
        slot = gDamageCarInfo[view->car].slots;
        for (int j = 0; j < 4; j++, slot++, out_slot++) {
            out_slot->id = slot->id;
            out_slot->age = slot->age;
            out_slot->amount = slot->amount;
            if (out_slot->id >= 0) {
                CarBody* race_car = GetRaceCarRec(out_slot->id);
                out_slot->damage = race_car->damage;
                out_slot->display_damage = race_car->display_damage;
                out_slot->damage_state = race_car->damage_state;
            } else {
                out_slot->damage = 0.0f;
                out_slot->damage_state = 0;
            }
        }
    }
    FillTrailerDamageEntries(race);
}
