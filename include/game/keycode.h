#ifndef GAME_KEYCODE_H
#define GAME_KEYCODE_H

// Key codes in the game's key queue (QueueKey/ReadKey): ASCII for printable keys and Enter/Escape/
// Backspace; other keys are the Windows virtual-key code + 0x100 (the PC original's keyboard). The Wii
// pad is mapped onto them (joy.cpp: the d-pad sends the arrows; InitKeyMaps). The pad channel is ORed
// in at bits 12-15 (QueueJoyKey).
const unsigned int kKeyBackspace = 0x08;
const unsigned int kKeyTab = 0x09;  // focus the next widget (the previous one with shift held)
const int kKeyEnter = '\r';
const unsigned int kKeyEscape = 0x1B;
const unsigned int kKeyAlt = 0x112;       // VK_MENU
const unsigned int kKeyPause = 0x113;     // VK_PAUSE
const unsigned int kKeyPageUp = 0x121;    // VK_PRIOR
const unsigned int kKeyPageDown = 0x122;  // VK_NEXT
const unsigned int kKeyEnd = 0x123;
const unsigned int kKeyHome = 0x124;
const unsigned int kKeyLeft = 0x125;
const unsigned int kKeyUp = 0x126;
const unsigned int kKeyRight = 0x127;
const unsigned int kKeyDown = 0x128;
const unsigned int kKeyDelete = 0x12E;
const unsigned int kKeyF1 = 0x170;
const unsigned int kKeyF2 = 0x171;
const unsigned int kKeyF3 = 0x172;
const unsigned int kKeyF4 = 0x173;
const unsigned int kKeyF5 = 0x174;
const unsigned int kKeyF6 = 0x175;
const unsigned int kKeyF7 = 0x176;
const unsigned int kKeyF11 = 0x17A;  // screenshot (keybd.cpp)
const unsigned int kKeyF12 = 0x17B;   // screenshot, other format

#endif
