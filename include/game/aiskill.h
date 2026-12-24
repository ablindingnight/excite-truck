#ifndef GAME_AISKILL_H
#define GAME_AISKILL_H
// AI skill (aiskill.cpp): its functions, as it defines them.
#include "game/common.h"

struct SkillEntry;

extern "C" {
void PrintConsoleMessage(const char* fmt, ...);
void ClearAiSkillActive(void);
SkillEntry* GetSkillEntry(int i);
f32 GetAiQualifyValue(int car);
void SetAISpeedFactor(int car, f32 speed_factor);
void ParseAIStrength(s32* lvl, f32* frac, s32 strength);
f32 GetAiRaceSkill(int car);
}

#endif
