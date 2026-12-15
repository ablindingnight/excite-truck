#ifndef GAME_TRACKOBJ_H
#define GAME_TRACKOBJ_H

#include "game/common.h"

class CollShape;

extern "C" ValMatrix* AddSolObj(CollShape* shape, const ValMatrix* placement_frame, s32 event);

#endif
