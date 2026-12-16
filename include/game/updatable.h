#ifndef GAME_UPDATABLE_H
#define GAME_UPDATABLE_H
// An object updated every frame (updlist.cpp keeps the list): constructing one registers it, the destructor
// unregisters it. Slot names unproven.
#include "game/common.h"

class Updatable;
extern "C" void RegisterUpdatable(Updatable* updatable);  // register (updlist.cpp)
extern "C" void DecrementUpdatableCount(Updatable* updatable);  // unregister (updlist.cpp)

class Updatable {
public:
    Updatable(void) { RegisterUpdatable(this); }
    virtual ~Updatable(void) { DecrementUpdatableCount(this); }
    virtual void Init(void) = 0;
    virtual void Reset(void) = 0;
    virtual void Update(void) = 0;
    virtual void End(void) = 0;
};

#endif
