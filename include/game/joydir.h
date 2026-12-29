#ifndef GAME_JOYDIR_H
#define GAME_JOYDIR_H

// D-pad direction bits. ProcessJoyPadInput can add stick directions to its local copy only with
// stickDirs set. Neither the game nor the menu key map enables it.
enum JoyDir {
    kJoyUp = 0x1,
    kJoyRight = 0x2,
    kJoyDown = 0x4,
    kJoyLeft = 0x8
};

#endif
