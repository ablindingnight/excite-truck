#ifndef GAME_ACHIEVE_H
#define GAME_ACHIEVE_H
// achieve.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void AchievementsClearSession(void);

void AchievementsAdd(int category, s32 value);
int AchievementsGetLevel(int category, s32 value);
s32 AchievementsGetModelStat(int category, const char* model);
s32 AchievementsGetForSlot(int category, int slot);
s32 AchievementsGetLevelCount(int category);
s32 AchievementsGetLevelThreshold(int category, int level);
s32 AchievementsGet(int category);

struct AchQuery;

void AchievementsAddModelStat(int category, const char* model, s32 value);
void AchievementsClearRace(void);
void AchievementsCommitRace(void);
const char* AchievementsGetCategoryName(int category);
const char* AchievementsGetLevelModel(int category, int level);
void AchievementsInit(void);
void AchievementsQuery(AchQuery* q);
void AchievementsShutdown(void);

#endif
