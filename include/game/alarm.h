#ifndef GAME_ALARM_H
#define GAME_ALARM_H
// Race physics sets up, checks, clears and frees an alarm queue that always stays empty.
#include "game/common.h"

void InitializeAlarmEvents(void);
void FreeAlarmEvents(void);
void ClearAlarmEvents(void);
void ProcessAlarmEvents(void);

#endif
