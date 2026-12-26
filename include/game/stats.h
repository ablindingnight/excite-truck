#ifndef GAME_STATS_H
#define GAME_STATS_H
// Declares per-profile stat lookups, formatting, high-score table queries/updates, and VehicleChoice unpacking.
// Implemented by stats.cpp; used by awards, betarace, eventpath, frname, loading, mstats, and recscreen.

struct HighScore;
// stats.cpp's functions that other files call, as it defines them.
#include "game/common.h"
#include "game/vehchoice.h"

const char* StatsGetLabel(u32 type);
char* StatsFormatValue(u32 type, u32 value, char* buf, int size);
u32 StatsGetTypeFromIndex(u32 index);
void StatsInit(void);
void StatsShutdown(void);
u32 StatsGetValue(int identity, u32 type, s32 event, int difficulty, u32 def);
extern "C++" s32 StatsGetHighScoreCount(int identity, s32 event, s32 difficulty);
extern "C++" HighScore* StatsGetHighScore(int identity, s32 event, s32 difficulty, int index);
extern "C++" int StatsAddHighScore(int identity, s32 event, s32 difficulty, const char* player, s32 score, s32 grade,
                                   f32 time);
extern "C++" int StatsGetHighScoreRank(int identity, s32 event, s32 difficulty, s32 score, f32 time);
VehicleChoice StatsUnpackChoice(u32 packed);

#endif
