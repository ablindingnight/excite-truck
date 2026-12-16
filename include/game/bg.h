// Background task registration and updates.
#ifndef GAME_BG_H
#define GAME_BG_H

#include "types.h"

#ifdef __cplusplus
class BgObject;

#else
typedef struct BgObject BgObject;
#endif

typedef void (*BgFunc)(void);
#ifdef __cplusplus
extern "C" {
#endif
void BgBegin(void);
void RegisterBackgroundTask(BgFunc fn, const char* name);
void RegisterBgTaskObject(BgObject* obj, const char* name);
void RemoveBackgroundFunction(BgFunc fn);
void RemoveBgObject(BgObject* obj);
void CheckForUnfreedHooks(void);
void UpdateBackgroundTasksNow(void);
void UpdateBackgroundTasksIfDue(void);
#ifdef __cplusplus
}
#endif

#endif
