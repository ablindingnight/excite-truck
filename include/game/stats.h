#ifndef GAME_STATS_H
#define GAME_STATS_H

struct HighScore;
// stats.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include "game/vehchoice.h"

const char*StatsGetLabel(u32 type);

#ifdef __cplusplus
extern "C++" HighScore* StatsGetHighScore(int identity, s32 event, s32 key, int index);
#endif

#ifdef __cplusplus
extern "C++" int StatsAddHighScore(int identity, s32 event, s32 key, const char* player, s32 score, s32 grade, f32 time);
#endif

#ifdef __cplusplus
extern "C++" s32 StatsGetHighScoreCount(int identity, s32 event, s32 key);
#endif

#ifdef __cplusplus
extern "C++" int StatsGetHighScoreRank(int identity, s32 event, s32 key, s32 score, f32 time);
#endif


#ifdef __cplusplus
u32 StatsGetTypeFromIndex(u32 index);
#endif

#ifdef __cplusplus
char* StatsFormatValue(u32 type, u32 value, char* buf, int size);
#endif

#ifdef __cplusplus
u32 StatsGetValue(int identity, u32 type, s32 event, int slot, u32 def);
#endif

#ifdef __cplusplus
void StatsInit(void);
#endif

#ifdef __cplusplus
void StatsShutdown(void);
#endif


#ifdef __cplusplus
VehicleChoice StatsUnpackChoice(u32 packed);
#endif

#endif
