#ifndef GAME_SKID_H
#define GAME_SKID_H
// Finland's tyre tracks (skid.cpp). efxman.cpp runs compaction before the wheel callback, drawing separately.
#include "game/common.h"

void InitSkidMarks(void);
void ShutdownSkidMarks(void);
// On a new world serial, drop the points and reset each wheel's append clock.
void ResetSkidMarks(void);
// Once per effects update with nonzero world frame time, independent of view count.
void CompactActiveSkidStrips(void);
void DrawSkidMarks(void);

#endif
