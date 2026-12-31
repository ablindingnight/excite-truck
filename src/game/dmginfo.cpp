// Recent-damage records per car: four slots per car that age out, copied
// into the race's per-player display data.
#include "game/raceopts.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/statepacket.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mathutil.h"
#include "game/dmginfo.h"


struct DmgInfoSlot {
    // An occupied damage slot fades after half a second and expires after
    // 1.5 seconds. The fade stops at zero.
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
    // The hit car, -1 when free. Nothing sets it to a car (only Reset and Update write it), so all stay free.
    s32 id;      // offset 0x0
    // Seconds in use (fades after 0.5, freed after 1.5); stays 0, as no slot is ever used.
    f32 age;     // offset 0x4
    // Fades from 0.5 s on; no code sets it above 0.
    f32 amount;  // offset 0x8
};

struct DmgCar {
    // Clears a car's four slots for InitializeDamageSlots, marking each ID unused with -1.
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

// Allocates one damage record per race car slot and resets all four entries in each record.
void InitializeDamageInfo(void) {
    gDamageCarInfo = new ("dmg_car_info") DmgCar[kRaceCarSlots];
    InitializeDamageSlots();
}

// Deletes the race's damage record array and clears gDamageCarInfo.
void FreeDamageInfo(void) {
    delete[] gDamageCarInfo;
    gDamageCarInfo = 0;
}

// Resets all four damage slots per race car to ID -1 with zero amount and age.
void InitializeDamageSlots(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        gDamageCarInfo[i].Reset();
    }
}

// Updates all four damage slots per race car slot for UpdatePhysicsTick.
void UpdateDamageSlots(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        DmgCar* car_info = &gDamageCarInfo[i];
        for (int j = 0; j < 4; j++) {
            car_info->slots[j].Update();
        }
    }
}

// Copies each view's car's four damage slots into view->hits, with the hit car's damage values for slots in use; then
// calls FillTrailerDamageEntries.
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
