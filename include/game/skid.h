#ifndef GAME_SKID_H
#define GAME_SKID_H
// skid.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitSkidMarks(void);
void ShutdownSkidMarks(void);
void ResetSkidMarks(void);
void CompactActiveSkidStrips(void);
void DrawSkidMarks(void);
}

#endif
