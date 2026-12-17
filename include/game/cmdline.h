#ifndef GAME_CMDLINE_H
#define GAME_CMDLINE_H
// cmdline.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void ParseOptions(const char* cmdline);
BOOL OptDirectToTrack(void);
BOOL OptModelTest(void);
BOOL OptPaTest(void);
BOOL OptNoSound(void);
BOOL OptGxTest(void);
BOOL OptProfile(void);
BOOL OptCarImage(void);
BOOL OptCarIcon(void);
BOOL OptWidescreen(void);
BOOL OptE3Demo(void);

#endif
