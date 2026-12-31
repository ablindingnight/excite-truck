#ifndef GAME_ACHIEVE_H
#define GAME_ACHIEVE_H
// achieve.cpp's functions that other files call, as it defines them; AchievementsCommitSession and AchSetScoreLimiter
// are declared in pathcareer.h.
#include "game/common.h"

struct AchQuery;

void AchievementsInit(void);
void AchievementsAdd(int category, s32 value);
s32 AchievementsGet(int category);
s32 AchievementsGetForSlot(int category, int slot);
const char* AchievementsGetCategoryName(int category);
int AchievementsGetLevel(int category, s32 value);
s32 AchievementsGetLevelThreshold(int category, int level);
s32 AchievementsGetLevelCount(int category);
const char* AchievementsGetLevelModel(int category, int level);
void AchievementsQuery(AchQuery* q);
void AchievementsCommitRace(void);
void AchievementsClearRace(void);
s32 AchievementsGetModelStat(int category, const char* model);
void AchievementsAddModelStat(int category, const char* model, s32 value);
void AchievementsClearSession(void);
void AchievementsShutdown(void);

#endif
