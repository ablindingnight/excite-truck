// Recent-damage records per car (0x801CEC80-0x801CEFAC): four slots per car that age out, copied
// into the race's per-player display data. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"

void* operator new[](size_t size, const char* tag);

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
    void Update(void) {
        int j;
        for (j = 0; j < 4; j++) {
            slots[j].Update();
        }
    }
    DmgInfoSlot slots[4];
};

struct DmgOut {
    s32 id;      // offset 0x0
    f32 age;     // offset 0x4
    f32 damage;      // offset 0x8
    f32 display_damage;      // offset 0xC
    f32 amount;  // offset 0x10
    s32 damage_state;     // offset 0x14
};

struct DmgPlayer {
    u8 pad0[0x60];
    s32 car;  // offset 0x60
    u8 pad64[0x74 - 0x64];
    DmgOut out[4];  // offset 0x74
    u8 padD4[0xE0 - 0xD4];
};

struct DmgRace {
    u8 pad0[4];
    DmgPlayer players[4];  // offset 0x4
    u8 pad384[0x394 - 0x384];
    s32 numPlayers;  // offset 0x394
};

extern "C" {
RaceCarRec* GetRaceCarRec(int id);
void FillTrailerDamageEntries(DmgRace* r);
}

DmgCar* gDamageCarInfo;

extern "C" {

void InitializeDamageSlots(void);

void InitializeDamageInfo(void) {
    gDamageCarInfo = new ("dmg_car_info") DmgCar[8];
    InitializeDamageSlots();
}

void FreeDamageInfo(void) {
    delete[] gDamageCarInfo;
    gDamageCarInfo = 0;
}

void InitializeDamageSlots(void) {
    for (int i = 0; i < 8; i++) {
        DmgCar* car_info = &gDamageCarInfo[i];
        for (int j = 0; j < 4; j++) {
            car_info->slots[j].id = -1;
            car_info->slots[j].amount = 0.0f;
            car_info->slots[j].age = 0.0f;
        }
    }
}

void UpdateDamageSlots(void) {
    for (int i = 0; i < 8; i++) {
        DmgCar* car_info = &gDamageCarInfo[i];
        for (int j = 0; j < 4; j++) {
            DmgInfoSlot* slot = &car_info->slots[j];
            if (slot->id >= 0) {
                slot->age += 0.016683351f;
                if (slot->age > 1.5f) {
                    slot->id = -1;
                } else if (slot->age > 0.5f) {
                    f32 a = slot->amount - 0.5f * 0.016683351f;
                    if (0.0f > a) {
                        a = 0.0f;
                    }
                    slot->amount = a;
                }
            }
        }
    }
}

void FillDamageInfo(DmgRace* race) {
    DmgInfoSlot* slot;
    DmgOut* out_slot;
    for (int i = 0; i < race->numPlayers; i++) {
        DmgPlayer* player = &race->players[i];
        out_slot = player->out;
        slot = gDamageCarInfo[player->car].slots;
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
