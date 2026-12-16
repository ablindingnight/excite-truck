#ifndef GAME_CMDLINE_H
#define GAME_CMDLINE_H
// cmdline.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

BOOL OptDirectToTrack(void);
BOOL OptE3Demo(void);
BOOL OptPaTest(void);
BOOL OptProfile(void);

BOOL OptCarIcon(void);
BOOL OptCarImage(void);
BOOL OptGxTest(void);
BOOL OptModelTest(void);
BOOL OptNoSound(void);
BOOL OptWidescreen(void);
void ParseOptions(const char* cmdline);

#endif
