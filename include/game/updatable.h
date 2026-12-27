#ifndef GAME_UPDATABLE_H
#define GAME_UPDATABLE_H
// An object updated every frame (updlist.cpp keeps the list): constructing one registers it, the destructor
// unregisters it.
#include "game/updlist.h"
#include "game/common.h"

  // register (updlist.cpp)
void DecrementUpdatableCount(Updatable* updatable);  // unregister (updlist.cpp)

// Update list base. Construction appends the object. Destruction only decrements the count,
// and DeleteAllUpdatables works in reverse order.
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
