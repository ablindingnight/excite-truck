#ifndef GAME_RESULTSCREEN_H
#define GAME_RESULTSCREEN_H

#include "game/artplayer.h"

namespace {

// State shared by the challenge results screens (ringchal RingResults, crushmaster CrushResults, zone ZoneHud). Names are unconfirmed.
struct ResultsScreen {
    s32 state;               // offset 0x0
    f32 start;               // offset 0x4
    u8 b8;                   // offset 0x8
    u8 b9;                   // offset 0x9
    u8 padA[2];
    ArtAnimManager* layout;  // offset 0xC
    u8 noBonus;              // offset 0x10
    u8 pad11[3];

    // Accessor name unproven. The key handler reads the state through it once and directly afterwards,
    // which is why retail loads the field twice (this used to be forced with a volatile field).
    int Active(void) const { return state != 0; }
};

}  // namespace

#endif
