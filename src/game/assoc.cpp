// Unused: the game would match a throwable ball to a truck so the player could launch the ball with boost.
// The game creates no such balls and never enables the debug control. Even with that control enabled, the
// game would skip the input while physics was frozen, the Tutorial lesson list was open or the truck was impaired.
// Once the ball was ready, the game would first have to see the boost button up. Pressing boost
// after that would launch the ball from the truck.
// Physics setup resets the number of matches to zero. Shutdown leaves the empty list alone.
// Talks to: physics, ball, playcar.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/assoc.h"

struct AssocEntry {
    // Unused: the ball would store its truck number here.
    s32 a;        // offset 0x0
    // Unused: the ball and the truck would both give zero as a second number to match.
    s32 b;        // offset 0x4
    // Unused: the matching ball would receive the player's boost button state.
    void* value;  // offset 0x8
};

static AssocEntry gAssocEntries[16];
s32 gAssocEntryCount;
s32 lbl_8055E8DC;  // written, never read

// Starts each physics session with an empty list without erasing the old contents. Also clears an unread number.
void ResetAssocEntries(void) {
    gAssocEntryCount = 0;
    lbl_8055E8DC = 0;
}

// Runs but does nothing: physics setup resets the count next time.
void ShutdownAssocTable(void) {}

// Unused: would return the first ball matching the truck number and the second number, or no ball if none match.
void* FindAssocEntry(s32 a, s32 b) {
    for (int i = 0; i < gAssocEntryCount; i++) {
        if (a == gAssocEntries[i].a && b == gAssocEntries[i].b) {
            return gAssocEntries[i].value;
        }
    }
    return 0;
}

// Unused: would add a ball at the end without checking the limit of 16 matches.
void AddAssocEntry(void* value, s32 a, s32 b) {
    gAssocEntries[gAssocEntryCount].b = b;
    gAssocEntries[gAssocEntryCount].a = a;
    gAssocEntries[gAssocEntryCount].value = value;
    gAssocEntryCount++;
}

// Unused: removing a ball would erase all its matches. Filling each gap with the last match could change the order.
void RemoveAssocValue(void* value) {
    int i = 0;
    while (i < gAssocEntryCount) {
        if (gAssocEntries[i].value == value) {
            gAssocEntries[i] = gAssocEntries[--gAssocEntryCount];
        } else {
            i++;
        }
    }
}
