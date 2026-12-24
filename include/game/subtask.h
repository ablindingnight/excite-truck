#ifndef GAME_SUBTASK_H
#define GAME_SUBTASK_H
// subtask.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class CSubTaskMgr;

CSubTaskMgr* CreateSubTaskManager(int type);
void SetCarRival(int, int);  // empty in the shipped game

#endif
