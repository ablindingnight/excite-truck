#ifndef GAME_JOYDIR_H
#define GAME_JOYDIR_H

// Direction bits for the d-pad. With no direction held, ProcessJoyPadInput can derive local arrow bits from
// stick movement past halfway without changing JoyStatus::dir.
enum JoyDir {
    kJoyUp = 0x1,
    kJoyRight = 0x2,
    kJoyDown = 0x4,
    kJoyLeft = 0x8
};

#endif
