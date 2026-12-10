#ifndef GAME_JOYDIR_H
#define GAME_JOYDIR_H

// JoyStatus::dir bits (joy.h): the d-pad, or the stick past half way (ProcessJoyPadInput).
enum JoyDir {
    kJoyUp = 0x1,
    kJoyRight = 0x2,
    kJoyDown = 0x4,
    kJoyLeft = 0x8
};

#endif
