#ifndef GAME_ALARM_H
#define GAME_ALARM_H
// Alarm events (alarm.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void InitializeAlarmEvents(void);
void FreeAlarmEvents(void);
void ClearAlarmEvents(void);
void ProcessAlarmEvents(void);
}

#endif
