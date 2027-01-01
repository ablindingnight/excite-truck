#ifndef GAME_EVENTQ_H
#define GAME_EVENTQ_H
// Menu windows check this empty mouse queue separately from keys and controller input.
#include "game/common.h"

// Unused: an event here would supply the pointer position and action to windows, the layout editor or terrain tools.
struct CursorState {
    // Unused: the terrain dashboard never opens. Windows would read 0/1 as primary press/release, 2/3 as secondary
    // press/release, 6/7 as scroll up/down and 8 as movement.
    s32 op;  // offset 0x0
    // Unused: windows would scale the horizontal position from screen pixels to a width of 640.
    s32 x;   // offset 0x4
    // Unused: windows would scale the vertical position from screen pixels to a height of 480.
    s32 y;   // offset 0x8
    // Unused: the low bit would allow dragging a selected item in the layout editor. With a brush
    // over terrain, the same bit would allow a primary press to start painting or a stroke to continue.
    // When not painting, the next bit would hide the brush preview.
    u32 flags;  // offset 0xC
    // Unused: a copy would include this last word. No reader uses the word separately.
    s32 w10;    // offset 0x10
};

void ResetEventQueue(void);
int PollQueuedEvent(CursorState* out);
void GetMouseState(s32* mouse_x, s32* mouse_y, s32* buttons);

#endif
