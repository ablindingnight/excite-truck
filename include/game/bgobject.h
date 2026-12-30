#ifndef GAME_BGOBJECT_H
#define GAME_BGOBJECT_H
#include "game/bg.h"

#include "game/common.h"

// RegisterBgTaskObject adds an object to the background list. RemoveBgObject takes it off.
// Update runs on each background pass, either on demand or after more than 16 ms.
class BgObject {
public:
    // Leaves removal from the background list to the derived destructors.
    virtual ~BgObject(void) {}
    virtual void Update(void) = 0;  // 0xC
};

  // add
                    // remove

#endif
