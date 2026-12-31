#ifndef GAME_CARSTATE_H
#define GAME_CARSTATE_H

#include "game/common.h"

// A car's damage snapshot (carstate keeps a pool of them; CarBody holds the live one and a saved copy).
struct CarColors {
    u8 c[164][4];  // packed dents: one byte per axis (SaveDamageState)
};

struct CarFlags {
    u8 f[18];  // part states (joints[0..16].state)
};

// CarBody's damage snapshot. Holds damage values, packed dents, joint states and the broken parts value for saving
// and restoring the car. Restores run, but only rivals (off) save one, so it keeps CarStateReset's values.
struct CarState {
    // Dent goals a restore gives back, a byte per axis, -20 to +20 in; stays 0x80, as only rivals (off) save them.
    CarColors col;   // offset 0x0
    // Damage a restore gives back: stays 0, since only the rivals' (off) vehicle blocks would save or fade it.
    f32 damage;      // offset 0x290
    // Floor on damage when the car's colors fade toward neutral (only rivals, off, fade). Restores give back the
    // reset 0.
    f32 min_damage;  // offset 0x294
    // Damage state a restore gives back: stays 0, as only the rivals' (off) vehicle blocks would save it.
    s32 damage_state;        // offset 0x298
    // Broken part bits restored separately from the individual joint flags: the reset 0, as only rivals (off) save.
    s32 broken_parts;        // offset 0x29C
    // Save and restore use the first 17 bytes for joint states (restores give back the reset 0: only rivals, off,
    // save). The fade, which never runs, clears all 18.
    CarFlags flags;  // offset 0x2A0
};

typedef char CarStateSize[sizeof(CarState) == 0x2B4 ? 1 : -1];

struct CarStateBlock;

void InitializeCarStateBlocks(const s32* ids, int n);
void FreeCarStates(void);
CarStateBlock* FindVehicleBlockById(s32 id);
f32 GetCarStateTime(CarStateBlock* state);
void FadeCarStateColors(CarStateBlock* state, f32 dt);
void CopyCarStateBlock(const CarStateBlock* block, CarState* out);
void StoreCarState(CarStateBlock* state, const CarState* in);
void CarStateReset(CarState* s);

#endif
