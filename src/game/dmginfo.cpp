// Recent-damage records per car (0x801CEC80-0x801CEFAC): four slots per car that age out, copied
// into the race's per-player display data. Names are guesses.
#include "game/raceopts.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/statepacket.h"
#include "game/moduletag.h"
#include "game/carbody.h"


struct DmgInfoSlot {
    void Update(void) {
        if (id >= 0) {
            age += 0.016683351f;
            if (age > 1.5f) {
                id = -1;
            } else if (age > 0.5f) {
                f32 a = amount - 0.5f * 0.016683351f;
                if (0.0f > a) {
                    a = 0.0f;
                }
                amount = a;
            }
        }
    }
    s32 id;      // offset 0x0
    f32 age;     // offset 0x4
    f32 amount;  // offset 0x8
};

struct DmgCar {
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

extern "C" {

void InitializeDamageSlots(void);

void InitializeDamageInfo(void) {
    gDamageCarInfo = new ("dmg_car_info") DmgCar[kRaceCarSlots];
    InitializeDamageSlots();
}

void FreeDamageInfo(void) {
    delete[] gDamageCarInfo;
    gDamageCarInfo = 0;
}

void InitializeDamageSlots(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        gDamageCarInfo[i].Reset();
    }
}

void UpdateDamageSlots(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        DmgCar* car_info = &gDamageCarInfo[i];
        for (int j = 0; j < 4; j++) {
            car_info->slots[j].Update();
        }
    }
}

void FillDamageInfo(StatePacket* race) {
    DmgInfoSlot* slot;
    WorldHitInfo* out_slot;
    for (int i = 0; i < race->nViews; i++) {
        CarStateOut* player = &race->cars[i];
        out_slot = player->hits;
        slot = gDamageCarInfo[player->player].slots;
        for (int j = 0; j < 4; j++, slot++, out_slot++) {
            out_slot->id = slot->id;
            out_slot->age = slot->age;
            out_slot->amount = slot->amount;
            if (out_slot->id >= 0) {
                RaceCarRec* race_car = GetRaceCarRec(out_slot->id);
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

}  // extern "C"
