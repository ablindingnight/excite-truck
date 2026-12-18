#ifndef GAME_KEYCODE_H
#define GAME_KEYCODE_H

// Key codes in the game's key queue (QueueKey/ReadKey): ASCII for printable keys and Enter/Escape/
// Backspace; other keys are the Windows virtual-key code + 0x100 (the PC original's keyboard). The Wii
// pad is mapped onto them (joy.cpp: the d-pad sends the arrows; InitKeyMaps). The pad channel is ORed
// in at bits 12-15 (QueueJoyKey).
const unsigned short kKeyBackspace = 0x08;
const unsigned short kKeyTab = 0x09;  // focus the next widget (the previous one with shift held)
const unsigned short kKeyEnter = 0x0D;
const unsigned short kKeyEscape = 0x1B;
const unsigned short kKeyAlt = 0x112;       // VK_MENU
const unsigned short kKeyPause = 0x113;     // VK_PAUSE
const unsigned short kKeyPageUp = 0x121;    // VK_PRIOR
const unsigned short kKeyPageDown = 0x122;  // VK_NEXT
const unsigned short kKeyEnd = 0x123;
const unsigned short kKeyHome = 0x124;
const unsigned short kKeyLeft = 0x125;
const unsigned short kKeyUp = 0x126;
const unsigned short kKeyRight = 0x127;
const unsigned short kKeyDown = 0x128;
const unsigned short kKeyDelete = 0x12E;
const unsigned short kKeyF1 = 0x170;
const unsigned short kKeyF2 = 0x171;
const unsigned short kKeyF3 = 0x172;
const unsigned short kKeyF4 = 0x173;
const unsigned short kKeyF5 = 0x174;
const unsigned short kKeyF6 = 0x175;
const unsigned short kKeyF7 = 0x176;
const unsigned short kKeyF11 = 0x17A;  // screenshot (keybd.cpp)
const unsigned short kKeyF12 = 0x17B;   // screenshot, other format

#endif
