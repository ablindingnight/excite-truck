#ifndef GAME_KEYCODE_H
#define GAME_KEYCODE_H

// Key codes in the game's key queue (QueueKey/ReadKey): ASCII for printable keys and Enter/Escape/
// Backspace; other keys are the Windows virtual-key code + 0x100 (the PC original's keyboard). The Wii
// pad is mapped onto them (joy.cpp: the d-pad sends the arrows; InitKeyMaps). The pad channel is ORed
// in at bits 12-15 (QueueJoyKey).
enum KeyCode {
    kKeyBackspace = 0x08,
    kKeyTab = 0x09,  // focus the next widget (the previous one with shift held)
    kKeyEnter = 0x0D,
    kKeyEscape = 0x1B,
    kKeyAlt = 0x112,       // VK_MENU
    kKeyPause = 0x113,     // VK_PAUSE
    kKeyPageUp = 0x121,    // VK_PRIOR
    kKeyPageDown = 0x122,  // VK_NEXT
    kKeyEnd = 0x123,
    kKeyHome = 0x124,
    kKeyLeft = 0x125,
    kKeyUp = 0x126,
    kKeyRight = 0x127,
    kKeyDown = 0x128,
    kKeyDelete = 0x12E,
    kKeyF1 = 0x170,
    kKeyF2 = 0x171,
    kKeyF3 = 0x172,
    kKeyF4 = 0x173,
    kKeyF5 = 0x174,
    kKeyF6 = 0x175,
    kKeyF7 = 0x176,
    kKeyF11 = 0x17A,  // screenshot (keybd.cpp)
    kKeyF12 = 0x17B   // screenshot, other format
};

#endif
