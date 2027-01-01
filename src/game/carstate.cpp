// Sets up truck damage snapshots for race resets and replays. Each snapshot starts with no damage
// or broken parts and room for 164 dent points. Each point records how far the bodywork should move.
// Race setup prepares a snapshot for each vehicle in the race list. Truck setup finds the matching
// snapshot by vehicle number but stops using it because rival tracking stays off. Each truck starts
// with a fresh snapshot of its own and a copy for replay. A reset restores the truck's own snapshot
// during play or the copy during replay. Damage taken during play never goes back into the race list.
// Unused: rival tracking would keep damage in that list after a race. A partial repair would also
// require a different end-of-race setting, an eligible computer truck and damage above a randomly
// chosen threshold.
// Talks to: fwd1ea4b4, carbody, cardmg, carrival.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carstate.h"
#include "macros.h"
#include "game/mathutil.h"



struct CarStateBlock {
    // Vehicle id the block belongs to.
    s32 id;          // offset 0x0
    // Reset at allocation. Rivals stay off, so cars discard this block and never restore or save its colours or damage.
    CarState state;  // offset 0x4
};


#define ROUND(x) ((x) < 0.0f ? (x) - 0.5f : (x) + 0.5f)

CarStateBlock* gCarStateBlocks;
s32 gCarStateBlockCount;

// Clears the whole 0x2B4 byte state, then sets bytes 0 to 2 of all 164 colour entries to 0x80.
void ResetCarStateStruct(CarState* s) {
    memset(s, 0, sizeof(CarState));
    s->damage_state = 0;
    s->damage = 0.0f;
    s->min_damage = 0.0f;
    for (int i = 0; i < 164; i++) {
        s->col.c[i][0] = 0x80;
        s->col.c[i][1] = 0x80;
        s->col.c[i][2] = 0x80;
    }
}

// Resets the state in every car block while preserving the vehicle IDs.
void ResetAllCarStates(void) {
    for (int i = 0; i < gCarStateBlockCount; i++) {
        ResetCarStateStruct(&gCarStateBlocks[i].state);
    }
}

// Allocates one block per vehicle id in ids and resets them all.
void InitializeCarStateBlocks(const s32* ids, int n) {
    gCarStateBlockCount = n;
    gCarStateBlocks = new ("cs_block") CarStateBlock[n];
    for (int i = 0; i < gCarStateBlockCount; i++) {
        CarStateBlock* state = &gCarStateBlocks[i];
        memset(state, 0, sizeof(CarStateBlock));
        state->id = ids[i];
    }
    ResetAllCarStates();
}

// Deletes the car state block array and clears its pointer without resetting the block count.
void FreeCarStates(void) {
    delete[] gCarStateBlocks;
    gCarStateBlocks = 0;
}

// The block with that vehicle id, or 0 (with a debug message) when there is none.
CarStateBlock* FindVehicleBlockById(s32 id) {
    for (int i = 0; i < gCarStateBlockCount; i++) {
        if (id == gCarStateBlocks[i].id) {
            return &gCarStateBlocks[i];
        }
    }
    DebugPrint("carstate: can't find vehicle #%d", id);
    return 0;
}

// Unused with rivals off. The post-race fade would test damage against both a random delay and a smaller offset.
f32 GetCarStateTime(CarStateBlock* state) { return state->state.damage; }

// Interpolates one colour byte from from to to, rounded and clamped to 0 to 255.
u8 LerpColorByte(u32 from, u32 to, f32 t) {
    int channel = ROUND(Lerp(from, to, t));
    channel = MAX(channel, 0);
    return MIN(channel, 255);
}

// Unused: a repair would subtract the requested damage amount down to the truck's minimum damage.
// Divide the remaining damage by the larger of the old damage and 0.001. Keep that fraction of each
// dent's displacement from neutral. Round each result and limit it to the range 0 through 255.
// Neutral is 128 on each axis and zero in the fourth byte. Clear the damage stage and all 18 bytes
// of joint states. Restoring a truck reads the first 17. Keep the separate record of broken parts.
void FadeCarStateColors(CarStateBlock* state, f32 dt) {
    CarState* s;
    int i;
    s = &state->state;
    f32 damage = state->state.damage;
    f32 left = MaxF(state->state.min_damage, damage - dt);
    f32 total = MaxF(damage, 0.001f);
    f32 t = 1.0f - left / total;
    s->damage = left;
    s->damage_state = 0;
    for (i = 0; i < 164; i++) {
        u8* c = s->col.c[i];
        c[0] = LerpColorByte(c[0], 0x80, t);
        c[1] = LerpColorByte(c[1], 0x80, t);
        c[2] = LerpColorByte(c[2], 0x80, t);
        c[3] = LerpColorByte(c[3], 0, t);
    }
    for (i = 0; i < 18; i++) {
        s->flags.f[i] = 0;
    }
}

// Unused: rivals are off, so no car keeps a block. Copies the colours, damage, minimum damage, damage state, broken
// parts and flags out of the block.
void CopyCarStateBlock(const CarStateBlock* block, CarState* out) {
    out->col = block->state.col;
    out->damage = block->state.damage;
    out->min_damage = block->state.min_damage;
    out->damage_state = block->state.damage_state;
    out->broken_parts = block->state.broken_parts;
    out->flags = block->state.flags;
}

// Unused: rivals are off, so no car keeps a block. Stores the same fields into the block.
void StoreCarState(CarStateBlock* state, const CarState* in) {
    state->state.col = in->col;
    state->state.damage = in->damage;
    state->state.min_damage = in->min_damage;
    state->state.damage_state = in->damage_state;
    state->state.broken_parts = in->broken_parts;
    state->state.flags = in->flags;
}

// With no saved rival block, clears the damage state and sets all 164 colors to RGB (128, 128, 128).
void CarStateReset(CarState* s) { ResetCarStateStruct(s); }
