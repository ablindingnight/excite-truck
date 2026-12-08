#ifndef GAME_ROLL_STRINGS_H
#define GAME_ROLL_STRINGS_H

// The colour label's key, shared by garage and mroll. Weak strings come out in reverse definition order, so this follows
// statbar.h.
struct RollStrings {  /* Helper name unproven */
    static const char* ColorKey(void) { return "UICar:COLOR%d"; }
};

#endif
