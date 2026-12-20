// Per-vehicle state blocks (0x802795E8-0x80279CE4): a 164-entry colour table that fades back to
// neutral, a timer and a flag block, looked up by vehicle id. Names are guesses apart from the
// allocation tag and message.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carstate.h"
#include "macros.h"
#include "game/mathutil.h"



struct CarStateBlock {
    s32 id;          // offset 0x0
    CarState state;  // offset 0x4
};


#define ROUND(x) ((x) < 0.0f ? (x) - 0.5f : (x) + 0.5f)

CarStateBlock* gCarStateBlocks;
s32 gCarStateBlockCount;

extern "C" {

void ResetCarStateStruct(CarState* s) {
    memset(s, 0, 0x2B4);
    s->damage_state = 0;
    s->damage = 0.0f;
    s->min_damage = 0.0f;
    for (int i = 0; i < 164; i++) {
        s->col.c[i][0] = 0x80;
        s->col.c[i][1] = 0x80;
        s->col.c[i][2] = 0x80;
    }
}

void ResetAllCarStates(void) {
    for (int i = 0; i < gCarStateBlockCount; i++) {
        ResetCarStateStruct(&gCarStateBlocks[i].state);
    }
}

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

void FreeCarStates(void) {
    delete[] gCarStateBlocks;
    gCarStateBlocks = 0;
}

CarStateBlock* FindVehicleBlockById(s32 id) {
    for (int i = 0; i < gCarStateBlockCount; i++) {
        if (id == gCarStateBlocks[i].id) {
            return &gCarStateBlocks[i];
        }
    }
    DebugPrint("carstate: can't find vehicle #%d", id);
    return 0;
}

f32 GetCarStateTime(CarStateBlock* state) { return state->state.damage; }

u8 LerpColorByte(u32 from, u32 to, f32 t) {
    int channel = ROUND(Lerp(from, to, t));
    channel = MAX(channel, 0);
    return MIN(channel, 255);
}

void FadeCarStateColors(CarStateBlock* state, f32 dt) {
    u8* dent_bytes;
    CarState* s;
    int i;
    s = &state->state;
    f32 damage = state->state.damage;
    f32 left = MaxF(state->state.min_damage, damage - dt);
    f32 total = MaxF(damage, 0.001f);
    f32 t = 1.0f - left / total;
    s->damage = left;
    s->damage_state = 0;
    for (i = 0, dent_bytes = s->col.c[0]; i < 164; i++, dent_bytes += 4) {
        dent_bytes[0] = LerpColorByte(dent_bytes[0], 0x80, t);
        dent_bytes[1] = LerpColorByte(dent_bytes[1], 0x80, t);
        dent_bytes[2] = LerpColorByte(dent_bytes[2], 0x80, t);
        dent_bytes[3] = LerpColorByte(dent_bytes[3], 0, t);
    }
    for (i = 0; i < 18; i++) {
        s->flags.f[i] = 0;
    }
}

void CopyCarStateBlock(const CarStateBlock* block, CarState* out) {
    out->col = block->state.col;
    out->damage = block->state.damage;
    out->min_damage = block->state.min_damage;
    out->damage_state = block->state.damage_state;
    out->broken_parts = block->state.broken_parts;
    out->flags = block->state.flags;
}

void StoreCarState(CarStateBlock* state, const CarState* in) {
    state->state.col = in->col;
    state->state.damage = in->damage;
    state->state.min_damage = in->min_damage;
    state->state.damage_state = in->damage_state;
    state->state.broken_parts = in->broken_parts;
    state->state.flags = in->flags;
}

void CarStateReset(CarState* s) { ResetCarStateStruct(s); }

}  // extern "C"
