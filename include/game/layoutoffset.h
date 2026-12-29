#ifndef GAME_LAYOUTOFFSET_H
#define GAME_LAYOUTOFFSET_H
// Scoped RAII helper pushing a 2D offset onto the screen-layout origin (used by ovlayout and replay).
#include "game/common.h"

// Pushes an offset onto the layout origin for the lifetime of the object.
struct LayoutOffset {
    LayoutOffset(f32 dx, f32 dy);
    ~LayoutOffset(void);
    f32 ox;  // Saves gOverlayOffsetX before adding dx. Replay restores X before either title call.
    f32 oy;  // Saves gOverlayOffsetY before adding dy. Replay passes zero for dy and still restores the saved Y.
};

#endif
