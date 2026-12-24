#ifndef GAME_STRMFILE_H
#define GAME_STRMFILE_H
// strmfile.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitStreamFile(void);
void StrmEnd(void);
int LoadStreamFile(const char* name);
void GetStreamFileOffsetAndSize(int idx, s32* start, s32* size);
s32 ReadStreamSector(s32 sector, void* buf, s32 len);
int IsStreamReadDone(int id);
void CloseStreamFile(int file);
}

#endif
